// Missile.cpp
#include "stdafx.h"
#include "Missile.h"
#include <vector>
#include "../../ShipHull.h"
#include "../../../MathUtil.h"
#include "../../../PauseFlag.h"
#include "../../../../Weather/Wind/WindField.h"
#include "../../../../Weather/Cloud/CloudField.h"
#include "../../../../Effect/ParticleSystem.h"
#include "../../../../SoundManager/SoundManager.h"
#include "../../../../Debug/FrameProfiler.h"

namespace {
    const char* const MODEL_PATH = "Assets/modelData/Missile.tkm";
    const float LEAD_TIME_MAX = 8.0f;      // 目標の行き先を、最大何秒先まで読むか
    const float CLOUD_THRESHOLD = 0.05f;   // 雲の濃さがこれを超えたら、雲の中とみなす
    const float CLOUD_TURN_MUL = 0.5f;     // 雲の中では、追尾の強さがこの倍率になる（本家と同じく、雲で当たりにくくなる）

    // 船の回避（作業表 No.42）：遠くから撃たれて、回避の時間が十分あれば、よけられる。近くから撃たれると、間に合わずに当たる
    const float EVADE_CHECK_DIST = 1500.0f;  // 船までこの距離に来たときに、よけられたかを決める
    const float EVADE_TIME_NEEDED = 7.0f;    // そのとき船が、この秒数以上回避していれば、よけられる（速さ 1200 m/s なら、約 9.9 km より遠くから撃つと、よけられる）

    const int   SPLASH_COUNT = 24;           // 海に落ちたときの水しぶきの粒の数

    // 海に落ちたときの水しぶき：白い粒が上に跳ねて、落ちながら消える
    ParticleDesc SplashDesc()
    {
        ParticleDesc d = ParticlePreset::MissileSmoke();   // 白い煙の見本から始める
        d.lifeMin = 1.5f;  d.lifeMax = 2.5f;
        d.speedMin = 15.0f;  d.speedMax = 35.0f;
        d.direction = Vector3(0.0f, 1.0f, 0.0f);
        d.spread = 0.35f;                                  // 上へ、少し広がって
        d.posJitter = 4.0f;
        d.radiusStart = 3.0f;  d.radiusEnd = 12.0f;
        d.colorStart = Vector4(0.95f, 0.97f, 1.0f, 0.8f);
        d.colorEnd = Vector4(0.9f, 0.94f, 1.0f, 0.0f);
        d.drag = 1.2f;  d.buoyancy = -20.0f;  d.windFactor = 0.0f;   // 跳ねたあと、落ちてくる
        return d;
    }

    // 点 p と、線分 a→b の、いちばん近い距離
    float DistanceToSegment(const Vector3& p, const Vector3& a, const Vector3& b)
    {
        const Vector3 ab = b - a;
        const float len2 = ab.Dot(ab);
        float t = (len2 > 0.0f) ? (p - a).Dot(ab) / len2 : 0.0f;
        t = util::ClampFloat(t, 0.0f, 1.0f);
        return (p - (a + ab * t)).Length();
    }
}

Missile* Missile::Launch(const Vector3& pos, const Vector3& dir, Team team, Aircraft* target, const Aircraft* shooter, const MissileSpec& spec)
{
    // 待機中のミサイルを探す。無ければ、新しく作る
    Missile* m = nullptr;
    QueryGOs<Missile>("missile", [&](Missile* c) {
        if (m == nullptr && !c->m_inUse) m = c;
        return true;
    });
    if (m == nullptr) m = NewGO<Missile>(0, "missile");
    m->Setup(pos, dir, team, target, shooter, spec);
    return m;
}

void Missile::Prewarm(int count)
{
    // 待機中のミサイルを、count 個になるまで作っておく（撃った瞬間の、モデルの読み込みを避けるため）
    int standby = 0;
    QueryGOs<Missile>("missile", [&](Missile* c) {
        if (!c->m_inUse) standby++;
        return true;
    });
    for (; standby < count; standby++) NewGO<Missile>(0, "missile");
}

bool Missile::Start()
{
    Init();
    return true;
}

void Missile::Init()
{
    m_model.Init(MODEL_PATH, nullptr, 0, enModelUpAxisY, /*影を落とす*/false, /*影を受ける*/false);
    m_profile = ModelProfiles::Get().Find(MODEL_PATH);   // 補正の表から取得
    m_model.SetScale({ m_profile->scale, m_profile->scale, m_profile->scale });   // 本物の大きさ（全長 3.7 m）にする
    // 尾の出し方（見本の設定に、出す量を決める）
    m_smokeTrail.desc = ParticlePreset::MissileSmoke();
    m_smokeTrail.rate = 120.0f;     // 毎秒 120 粒
    m_flame.desc = ParticlePreset::MissileFlame();
    m_flame.rate = 60.0f;
}

void Missile::Setup(const Vector3& pos, const Vector3& dir, Team team, Aircraft* target, const Aircraft* shooter, const MissileSpec& spec)
{
    m_spec = spec;                  // この 1 発の性能（武器の種類で変わる）
    m_pos = pos;
    m_dir = dir;
    m_dir.Normalize();
    m_team = team;
    m_target = target;
    m_shooter = shooter;
    m_life = 0.0f;
    m_evadeChecked = false;         // 船によけられたかは、まだ決めていない
    m_inUse = true;
    m_smokeTrail.Reset();           // 前に飛んだ場所から、尾を引かないように
    m_flame.Reset();
    SoundManager::Get().PlaySE3D(snd::Id::SeMissileLaunch, m_pos);   // 発射音
}

void Missile::Recycle()
{
    m_inUse = false;                // 消さずに待機へ戻す（次の Launch で使い回す）
    m_target = nullptr;
    m_shooter = nullptr;
    m_life = 0.0f;
}

void Missile::Update()
{
    ProfScope ps(prof::Id::Missile);   // 全部のミサイルの合計の時間を測る（FPS の調査）
    if (!m_inUse) return;                  // 待機中のミサイルは、動かさない
    if (pauseflag::IsPaused()) return;     // ポーズ中は動かさない

    const float dt = g_gameTime->GetFrameDeltaTime();

    // ---- 寿命 ----
    m_life += dt;
    if (m_life > m_spec.lifetime) { Recycle(); return; }

    // ---- 船を狙っているとき：船に知らせて（回避が始まる）、近づいたところで、よけられたかを 1 回だけ決める ----
    if (m_target != nullptr && Aircraft::Exists(m_target) && !m_target->IsDead() && m_target->IsShip()) {
        m_target->WarnMissile(m_pos);
        const Vector3 shipPos = m_target->GetPosition();
        Vector3 toShip = shipPos - m_pos;
        if (!m_evadeChecked && toShip.Length() < EVADE_CHECK_DIST) {
            m_evadeChecked = true;
            if (m_target->EvadeElapsed() >= EVADE_TIME_NEEDED) {
                // 回避が間に合った：ロックが外れて、船の横（船尾の側）の海へそれる
                toShip.y = 0.0f;
                toShip.Normalize();
                Vector3 side(toShip.z, 0.0f, -toShip.x);                  // 飛んでくる向きに直角な、水平の向き
                if (side.Dot(m_target->GetForward()) > 0.0f) side = side * -1.0f;   // 船尾の側へ
                Vector3 miss = shipPos + side * shiphull::EVADE_OFFSET;
                miss.y = 0.0f;
                m_dir = miss - m_pos;
                m_dir.Normalize();
                m_target = nullptr;   // 以後はまっすぐ飛んで、海に落ちる
            }
        }
    }

    // ---- 誘導：進行方向を、少しずつ目標のほうへ寄せる ----
    if (m_target != nullptr && Aircraft::Exists(m_target) && !m_target->IsDead()) {
        // 先読み（リード追尾）：目標がいまの向き・速さで飛び続けたら、ミサイルが着くころにいる場所を狙う
        const Vector3 toTarget = m_target->GetPosition() - m_pos;
        const float dist = toTarget.Length();
        const float leadTime = util::ClampFloat(dist / m_spec.speed, 0.0f, LEAD_TIME_MAX);
        const Vector3 aim = m_target->GetPosition() + m_target->GetForward() * (m_target->GetSpeed() * leadTime);
        Vector3 desired = aim - m_pos;
        desired.Normalize();

        Vector3 los = toTarget;   // ミサイルから見た目標の向き
        los.Normalize();
        if (m_dir.Dot(los) < cosf(m_spec.seekerLimitDeg * 3.14159265f / 180.0f)) {
            m_target = nullptr;   // 目標が横・後ろへ大きく外れた：追い越した・振り切られた。以後はまっすぐ飛ぶ
        }
        else {
            // 1 秒に曲がれる角度に上限をつけて、向きを desired へ近づける（雲の中は追尾が鈍る）
            const bool inCloud = CloudField::Get().DensityAt(m_pos) > CLOUD_THRESHOLD;
            const float maxStep = m_spec.maxTurnRate * (inCloud ? CLOUD_TURN_MUL : 1.0f) * dt;
            const float angle = acosf(util::ClampFloat(m_dir.Dot(desired), -1.0f, 1.0f));
            if (angle <= maxStep) m_dir = desired;
            else                  m_dir = m_dir + (desired - m_dir) * (maxStep / angle);   // 曲がれる角度の割合だけ近づける
            m_dir.Normalize();
        }
    }
    else {
        m_target = nullptr;     // 目標が消えた。以後は直進
    }

    // ---- 移動 ----
    const Vector3 prevPos = m_pos;      // 命中判定で使う（1 フレームの移動が長いので、線で調べる）
    m_pos += m_dir * m_spec.speed * dt;

    // 風で流される（向きは変えない。誘導が毎フレーム補正するので、風が強いと少しふくらんで曲がる）
    float wx, wy, wz;
    WindField::Get().VelocityAt(m_pos.x, m_pos.y, m_pos.z, wx, wy, wz);
    m_pos.x += wx * dt;
    m_pos.y += wy * dt;
    m_pos.z += wz * dt;

    // 尾：前の位置から今の位置までの間を、煙と炎で埋める
    m_smokeTrail.Update(m_pos, dt);
    m_flame.Update(m_pos, dt);

    // ---- 命中判定：敵陣営の機体との距離 ----
    // 船は大きいので、中心の 1 点ではなく、船体の線で調べる（機関砲と同じ。中心だけだと、船体に深く入ってから爆発する）
    Vector3 step = m_pos - prevPos;
    const float stepLen = step.Length();
    if (stepLen > 0.0f) step.Normalize();
    for (Aircraft* a : Aircraft::GetAll()) {
        if (a->GetTeam() == m_team || a->IsDead()) continue;
        float along = 0.0f;
        const bool hit = a->IsShip()
            ? shiphull::DistanceTo(prevPos, step, stepLen, a->GetPosition(), a->GetForward(), along) < shiphull::HULL_RADIUS
            : DistanceToSegment(a->GetPosition(), prevPos, m_pos) < m_spec.hitRadius;
        if (hit) {
            if (a->IsShip()) m_pos = prevPos + step * along;   // 爆発は、船体に触れた所で
            a->TakeDamage(m_spec.damage, m_shooter);
            if (ParticleSystem* ps = ParticleSystem::Get()) ps->Explosion(m_pos, 1.0f);   // 命中の爆発
            SoundManager::Get().PlaySE3D(snd::Id::SeHit, m_pos);                          // 命中音
            Recycle();
            return;
        }
    }

    // ---- 海に落ちた（船によけられた・まっすぐ飛んで海面へ）：水しぶきを上げて、待機に戻す ----
    // 命中判定のあとに調べる（船を狙って海面すれすれに来たミサイルは、先に当たりを調べる）
    if (m_pos.y < 0.0f) {
        if (ParticleSystem* ps = ParticleSystem::Get()) ps->Emit(SplashDesc(), Vector3(m_pos.x, 2.0f, m_pos.z), SPLASH_COUNT);
        Recycle();
        return;
    }

    // ---- 見た目の向き：進行方向から、ヨーとピッチを求める ----
    float yaw = atan2f(m_dir.x, m_dir.z);
    float pitch = -asinf(util::ClampFloat(m_dir.y, -1.0f, 1.0f));
    Quaternion qy, qp;
    qy.SetRotation(Vector3::AxisY, yaw);
    qp.SetRotation(Vector3::AxisX, pitch);
    // 先にピッチ（機首の上げ下げ）、そのあとヨー（左右の向き）をかける（作業表 No.32）。
    // エンジンの a.Multiply(b) は「a のあとに b をかける」なので、ピッチ → ヨーの順にする。
    // 前は逆（ヨーのあとピッチ）で、ピッチがいつも世界の X 軸まわりにかかり、真北以外へ飛ぶと、ミサイルが傾いて進む向きとずれていた
    Quaternion flight = qp;
    flight.Multiply(qy);

    m_model.SetPosition(m_pos);
    m_model.SetRotation(m_profile->Compose(flight));   // 進行方向の回転に、モデル補正を掛ける
    m_model.Update();
}

void Missile::Render(RenderContext& rc)
{
    if (m_inUse) m_model.Draw(rc);
}
