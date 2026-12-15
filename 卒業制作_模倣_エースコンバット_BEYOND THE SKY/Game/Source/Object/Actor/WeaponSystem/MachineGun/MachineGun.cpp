// MachineGun.cpp
#include "stdafx.h"
#include "MachineGun.h"
#include "../../Aircraft.h"
#include "../../../../Effect/ParticleSystem.h"
#include "../../../../SoundManager/SoundManager.h"

namespace {
    // 距離は m（機体は全長 19 m）
    const float MUZZLE_OFFSET = 10.0f;      // 機首の、少し前から出す（機首は中心から 約 9.5 m）
    const float GUN_INTERVAL = 0.05f;       // 発射間隔（毎秒 20 発）
    const float GUN_RANGE = 800.0f;         // 届く距離（本物の機関砲は 1 km 前後）
    const float GUN_HIT_RADIUS = 5.0f;      // 弾の線から、この距離以内の機体に当たる（胴体の太さくらい）
    // 船（全長 526 m・幅 56 m。ModelProfile.cpp の ship.tkm の倍率）：船体の真ん中を通る前後の線に、弾の線がこの距離まで近づけば当たり
    const float SHIP_HULL_HALF = 240.0f;     // 船体の線の、中心から舳先・船尾までの長さ（端の丸みの分、少し短く）
    const float SHIP_HULL_RADIUS = 32.0f;    // 船体の太さ（幅の半分より少し大きく。艦橋に撃ち込んでも当たるように）
    const float SHIP_HULL_Y = 18.0f;         // 船体の線の、水面からの高さ
    const float SHIP_SPARK = 0.3f;           // 船に当たったときの火花の大きさ（機体より大きく）
    const float GUN_DAMAGE = 2.0f;          // 1 発の威力（耐久 100。当て続けて約 3 秒で撃墜）
    const float GUN_SPREAD = 0.012f;        // 弾のばらつき（ラジアン）
    const float GUN_WING_OFFSET = 1.0f;     // 銃口の、機体の中心からの左右のずれ
    const float TRACER_SPEED = 1000.0f;     // 曳光弾の光の速さ（見た目だけ。本物の弾は 1000 m/s くらい）
    const int   GUN_SOUND_EVERY = 4;        // 何発ごとに音を鳴らすか（se_gun.wav に入っている発数）
    const float GUN_SOUND_RANGE = 1500.0f;  // この距離より遠い機関砲の音は鳴らさない（カメラから。300 m までは小さくしない）

    // 曳光弾の光の粒（細長く光って、すぐ消える）
    ParticleDesc TracerDesc()
    {
        ParticleDesc d;  d.glow = true;
        d.lifeMin = d.lifeMax = 0.35f;
        d.speedMin = d.speedMax = TRACER_SPEED;
        d.spread = 0.0f;
        d.radiusStart = 0.6f;  d.radiusEnd = 0.4f;
        d.colorStart = Vector4(5.0f, 3.5f, 1.2f, 1.0f);  d.colorEnd = Vector4(2.0f, 0.8f, 0.2f, 0.0f);
        return d;
    }

    // 銃口の光（マズルフラッシュ。作業表 No.14）：撃つたびに、銃口が一瞬明るく光る
    ParticleDesc MuzzleFlashDesc()
    {
        ParticleDesc d;  d.glow = true;
        d.lifeMin = 0.04f;  d.lifeMax = 0.07f;
        d.speedMin = d.speedMax = 0.0f;
        d.spread = 0.0f;
        d.radiusStart = 1.4f;  d.radiusEnd = 0.4f;
        d.colorStart = Vector4(6.0f, 4.5f, 1.8f, 1.0f);  d.colorEnd = Vector4(3.0f, 1.2f, 0.3f, 0.0f);
        return d;
    }

    float RandSigned() { return (static_cast<float>(rand()) / RAND_MAX) * 2.0f - 1.0f; }

    float ClampF(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

    // 弾の線（muzzle から dir の向きに range まで）と、船体の線（center を通り、fwd の向きに前後 half）の、いちばん近い距離。
    // along に、弾の線のどこで近いか（銃口からの距離）を返す
    float DistanceToHull(const Vector3& muzzle, const Vector3& dir, float range,
        const Vector3& center, const Vector3& fwd, float half, float& along)
    {
        const Vector3 r = muzzle - center;
        const float b = dir.Dot(fwd), c = dir.Dot(r), f = fwd.Dot(r);
        const float denom = 1.0f - b * b;                       // 0 に近い = 2 本の線が平行
        float t = (denom > 1.0e-4f) ? ClampF((b * f - c) / denom, 0.0f, range) : 0.0f;
        float s = f + b * t;                                    // 船体の線の上の、いちばん近い点
        if (s < -half || s > half) {                            // 舳先・船尾より先：端の点で、もう一度、弾の線の近い所を探す
            s = ClampF(s, -half, half);
            t = ClampF(b * s - c, 0.0f, range);
        }
        along = t;
        return (muzzle + dir * t - (center + fwd * s)).Length();
    }
}

// 機関砲：押している間、一定の間隔で 1 発ずつ。弾は瞬間に届く（線に近い敵に当たる）
void MachineGun::Update(Aircraft& owner, bool trigger, float dt)
{
    m_cooldown -= dt;
    if (m_cooldown < 0.0f) m_cooldown = 0.0f;
    if (!trigger || m_ammo <= 0) m_shotCount = 0;   // 離した・弾切れ：次に撃つときは、1 発目から音を鳴らす
    if (!trigger || m_cooldown > 0.0f || m_ammo <= 0) return;
    m_ammo--;
    m_cooldown = GUN_INTERVAL;

    // 音：se_gun.wav は 4 発ぶん（0.2 秒）の音なので、4 発ごとに 1 回鳴らす。離せば、残り 0.2 秒以内に止まる。
    // 位置つきで鳴らすので、自機はそのままの大きさ、敵・味方の機関砲は近いときだけ小さく聞こえる
    if (m_shotCount % GUN_SOUND_EVERY == 0) {
        SoundManager::Get().PlaySE3D(snd::Id::SeGun, owner.GetPosition(), 1.0f, GUN_SOUND_RANGE);
    }
    m_shotCount++;

    // 弾の向き：機首の向きに、少しばらつきを足す
    Vector3 dir = owner.GetForward() + owner.GetRight() * (RandSigned() * GUN_SPREAD) + owner.GetUp() * (RandSigned() * GUN_SPREAD);
    dir.Normalize();
    m_left = !m_left;
    const Vector3 muzzle = owner.GetPosition() + owner.GetForward() * MUZZLE_OFFSET
        + owner.GetRight() * (m_left ? -GUN_WING_OFFSET : GUN_WING_OFFSET);

    // 曳光弾（見た目）
    if (ParticleSystem* ps = ParticleSystem::Get()) {
        ParticleDesc tracer = TracerDesc();
        tracer.direction = dir;   // 弾の向きに飛ばす
        ps->Emit(tracer, muzzle, 1, owner.GetForward() * owner.GetSpeed());   // 機体の速度を足す
        ps->Emit(MuzzleFlashDesc(), muzzle, 1, owner.GetForward() * owner.GetSpeed());   // 銃口の光（機体と一緒に動く）
    }

    // 当たり判定：弾の線に一番近い、敵陣営の機体。船は大きいので、中心の 1 点ではなく、船体の線で調べる
    Aircraft* hit = nullptr;
    Vector3 hitPos = Vector3::Zero;
    float hitAlong = GUN_RANGE;
    for (Aircraft* a : Aircraft::GetAll()) {
        if (a == &owner || a->GetTeam() == owner.GetTeam() || a->IsDead()) continue;
        if (a->IsShip()) {
            float along = 0.0f;
            const Vector3 hull = a->GetPosition() + Vector3(0.0f, SHIP_HULL_Y, 0.0f);
            if (DistanceToHull(muzzle, dir, GUN_RANGE, hull, a->GetForward(), SHIP_HULL_HALF, along) < SHIP_HULL_RADIUS && along < hitAlong) {
                hit = a; hitAlong = along; hitPos = muzzle + dir * along;
            }
            continue;
        }
        const Vector3 to = a->GetPosition() - muzzle;
        const float along = to.Dot(dir);                 // 銃口から、線に沿った距離
        if (along < 0.0f || along > hitAlong) continue;
        const float perp = (to - dir * along).Length();  // 線からのずれ
        if (perp < GUN_HIT_RADIUS) { hit = a; hitAlong = along; hitPos = a->GetPosition(); }
    }
    if (hit == nullptr) return;

    hit->TakeDamage(GUN_DAMAGE, &owner);   // 撃った機体を渡す（戦果の記録に使う）
    if (ParticleSystem* ps = ParticleSystem::Get()) {
        ps->Emit(ParticleSystem::ParticlePresetSparks(hit->IsShip() ? SHIP_SPARK : 0.08f), hitPos, 3);   // 小さな火花（当たった所に）
    }
    SoundManager::Get().PlaySE3D(snd::Id::SeHit, hitPos, 0.25f, 2000.0f);
}
