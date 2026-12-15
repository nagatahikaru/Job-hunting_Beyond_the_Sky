#include "stdafx.h"
#include "Aircraft.h"
#include <algorithm>
#include "../MathUtil.h"
#include "FlightModel.h"
#include "../PauseFlag.h"
#include "../../Weather/Cloud/CloudField.h"
#include "../../Weather/Wind/WindField.h"
#include "../../Effect/ParticleSystem.h"
#include "../../SoundManager/SoundManager.h"
#include "../../UI/DamageNumbers/DamageNumbers.h"
#include "WeaponSystem/Missile/Missile.h"
#include "ShipFleet.h"
#include "../../Debug/FrameProfiler.h"

std::vector<Aircraft*> Aircraft::s_all;
std::vector<DownedRecord> Aircraft::s_downed;

namespace {
    const float PITCH_SPEED = 60.0f;     // 度/秒
    const float ROLL_SPEED = 90.0f;
    const float YAW_SPEED = 30.0f;
    const float SPEED_MIN = 0.0f, SPEED_MAX = 640.0f, THROTTLE_ACCEL = 40.0f;   // m/s。最高 640 m/s ≒ 2300 km/h（マッハ 1.9）。機体を本物の大きさにしたとき、前の値（3200）の 0.2 倍にした
    const float THROTTLE_CHANGE_RATE = 0.5f;   // A/B を押している間、スロットル（0～1）が 1 秒に動く量
    const float AIR_DRAG_K = 0.35f;            // 目標より速いとき、1 秒に、速度差のこの割合だけ落ちる（空気抵抗）
    const float GRAVITY_ACCEL = 120.0f;        // 機首が真下のとき、1 秒に増える速度（上向きなら、同じだけ減る）
    const float SHARP_TURN_PITCH_MUL = 1.8f;   // 急旋回中の、機首の上げ下げの速さの倍率
    const float SHARP_TURN_ROLL_MUL = 1.3f;    // 急旋回中の、ロールの速さの倍率
    const float SHARP_TURN_BLEED = 100.0f;     // 急旋回中、ピッチをいっぱいに入れたとき、1 秒に落ちる速度
    const float SINK_TO_SPEED = 0.2f;          // 滑空で沈んだ分が、速度に変わる割合
    const float HIT_FEEDBACK_MIN = 1.0f;       // これ以上の傷を、当たったとして数える（HUD の方向の矢印・赤い縁）

    // 速さと曲がりやすさ（作業表 No.45）：遅いほど機首が速く回り（小さく曲がれる）、速いほど回りにくい（大回りになる）。
    // 敵の後ろにつくときは減速、逃げるときは加速、という使い分けができるように、差をはっきりさせる。
    // 巡航（約 416 m/s）でほぼ前と同じ（1.06 倍）。失速に近い遅さでは、FlightModel の ControlFactor で、また鈍くなる
    const float TURN_SLOW_SPEED = 300.0f;      // これより遅いと、いちばんよく曲がる（約 1080 km/h）
    const float TURN_FAST_SPEED = 640.0f;      // 最高速度で、いちばん曲がりにくい
    const float TURN_SLOW_MUL = 1.25f;         // 遅いときの、機首の上げ下げの速さの倍率
    const float TURN_FAST_MUL = 0.70f;         // 最高速度のときの倍率

    // 速さから、機首の上げ下げの速さの倍率を求める（遅い 1.25 倍 → 速い 0.7 倍）
    float SpeedTurnMul(float speed)
    {
        float t = (speed - TURN_SLOW_SPEED) / (TURN_FAST_SPEED - TURN_SLOW_SPEED);
        t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
        return TURN_SLOW_MUL + (TURN_FAST_MUL - TURN_SLOW_MUL) * t;
    }

    // 船（作業表 No.42）：艦隊（ShipFleet）の単縦陣でジグザグに走り、近くの敵機へ対空ミサイルを撃つ
    const float CRUISE_SPEED = 9.0f;         // ふだんの速さ（m/s。約 18 ノット）
    const float FLANK_SPEED = 16.0f;         // 最大の速さ（m/s。約 31 ノット）。回避中と、遅れを取り戻すとき
    const float SLOW_SPEED = 4.0f;           // 持ち場より前に出すぎたときの速さ
    const float SHIP_ACCEL = 0.4f;           // 速さを変えられる量（m/s を 1 秒に。大きな船は、ゆっくり速くなる）
    const float SHIP_RUDDER_DEG = 1.2f;      // ふだんの舵で、1 秒に曲がる角度
    const float EVADE_TURN_DEG = 2.5f;       // 回避の舵（いっぱいに切ったとき）で、1 秒に曲がる角度
    const float EVADE_HOLD = 8.0f;           // 最後のミサイルの警告から、この秒数たったら回避を終えて陣形へ戻る
    const float SLOT_SPEED_GAIN = 0.02f;     // 持ち場との前後のずれ（m）から、速さを変える割合
    const float WAKE_BACK = 270.0f;          // 航跡を出す位置（船の中心から、後ろへ。全長 526 m の半分くらい）
    const float WAKE_RATE = 12.0f;           // 航跡の粒を、1 秒に出す数（多いと FPS が落ちる）
    const float SHIP_DAMAGE_MUL = 0.5f;      // 船は硬い（傷を 0.5 倍に。威力 50 のミサイルなら 25 で、4 発で沈む）
    const float SHIP_EXPLOSION = 14.0f;      // 沈むときの爆発の大きさ（船を全長 526 m にしたので、7.0 から 2 倍にした）
    const float SAM_RANGE = 7000.0f;         // 対空ミサイルを撃つ距離
    const float SAM_MIN_ALT = 80.0f;         // これより低い機体は狙わない（海面すれすれは、レーダーに映りにくい）
    const float SAM_RETRY = 1.0f;            // 相手がいなかったとき、次に探すまで
    const float SAM_LAUNCH_HEIGHT = 24.0f;   // 発射する高さ（甲板の上）

    // 誤差で歪まないように、クォータニオンを正規化する
    void NormalizeQuat(Quaternion& q)
    {
        float len = sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
        if (len > 0.00001f) { q.x /= len; q.y /= len; q.z /= len; q.w /= len; }
    }

    // 角度の差を、-π から π の間に収める（どちら回りが近いか）
    float WrapAngle(float a)
    {
        const float PI = 3.14159265f;
        while (a > PI) a -= PI * 2.0f;
        while (a < -PI) a += PI * 2.0f;
        return a;
    }

    // 船の航跡（白い波）：船尾から出て、海面に広がって消える
    ParticleDesc WakeDesc()
    {
        ParticleDesc d = ParticlePreset::MissileSmoke();   // 白い煙の見本から始める
        d.lifeMin = 5.0f;  d.lifeMax = 7.0f;
        d.speedMin = 0.0f; d.speedMax = 1.5f;
        d.direction = Vector3(0.0f, 0.0f, 0.0f);
        d.spread = 1.0f;
        d.posJitter = 6.0f;
        d.radiusStart = 8.0f;  d.radiusEnd = 26.0f;       // 船の幅（28 m）くらいまで広がる
        d.colorStart = Vector4(0.95f, 0.97f, 1.0f, 0.55f);
        d.colorEnd = Vector4(0.9f, 0.94f, 1.0f, 0.0f);
        d.drag = 1.0f;  d.buoyancy = 0.0f;  d.windFactor = 0.0f;   // 浮かばず、風も受けない（海面に残る）
        return d;
    }
}

Aircraft::~Aircraft()
{
    s_all.erase(std::remove(s_all.begin(), s_all.end(), this), s_all.end());
}

void Aircraft::TakeDamage(float d, const Aircraft* attacker)
{
    if (IsDead()) return;                         // 落ちたあとの弾は、戦果を書き換えない
    if (m_isShip) d *= SHIP_DAMAGE_MUL;           // 船は硬い
    d *= m_upDamage;                              // 装甲の改造（作業表 No.48）
    m_hp -= d;
    DamageNumbers::Report(*this, d, attacker);   // damage number on HUD
    if (attacker != nullptr) m_lastAttacker = attacker;
    if (d >= HIT_FEEDBACK_MIN) {   // 雲の傷み（少しずつ）では、演出を出さない
        m_hitCount++;
        m_hasHitFrom = (attacker != nullptr && Exists(attacker));
        if (m_hasHitFrom) m_lastHitFrom = attacker->GetPosition();
    }
}

std::vector<DownedRecord> Aircraft::TakeDowned()
{
    std::vector<DownedRecord> out;
    out.swap(s_downed);   // 中身を渡して、こちらは空にする
    return out;
}

void Aircraft::Setup(const char* tkmPath, Team team, const Vector3& pos,
    std::unique_ptr<IPilot> pilot)
{
    m_tkmPath = tkmPath;
    m_team = team;
    m_position = pos;
    m_pilot = std::move(pilot);
}

bool Aircraft::Start()
{
    m_model.Init(m_tkmPath.c_str(), nullptr, 0,
        enModelUpAxisY, /*影を落とす*/true, /*影を受ける*/false);
    m_profile = ModelProfiles::Get().Find(m_tkmPath);   // 補正の表から、このモデルの分を取得
    m_model.SetScale({ m_profile->scale, m_profile->scale, m_profile->scale });   // 本物の大きさ（全長 19 m）にする（倍率は ModelProfile.cpp の表）
    m_rot = m_initialRot;   // 出撃するときの向き（SetInitialRotation で決める）
    m_damageSmoke.desc = ParticlePreset::DamageSmoke();
    m_damageSmoke.rate = 25.0f;     // 毎秒 25 粒
    if (m_isShip) {                 // 船：船尾の航跡（白い波）
        m_wake.desc = WakeDesc();
        m_wake.rate = WAKE_RATE;
        m_speed = CRUISE_SPEED;
    }
    m_aero.Init();                  // 空気の流れのエフェクト
    UpdateAxes();
    s_all.push_back(this);
    return true;
}

void Aircraft::Update()
{
    ProfScope ps(prof::Id::Aircraft);   // 全機の合計の時間を測る（FPS の調査）
    if (pauseflag::IsPaused()) return;     // ポーズ中は動かさない（描画はそのまま）

    if (IsDead()) {                                          // 撃墜：爆発させて、消す
        DownedRecord rec;                                    // 撃墜の記録を積む（DeleteGO の後は 1 回も来ないので、1 機につき 1 件）
        rec.team = m_team;
        rec.attacker = m_lastAttacker;
        s_downed.push_back(rec);
        if (ParticleSystem* ps = ParticleSystem::Get()) ps->Explosion(m_position, m_isShip ? SHIP_EXPLOSION : 1.8f);
        SoundManager::Get().PlaySE3D(snd::Id::SeExplosion, m_position, 1.0f, 12000.0f);   // 爆発音
        DeleteGO(this);
        return;
    }

    const float dt = g_gameTime->GetFrameDeltaTime();

    // 耐久が半分を切ったら、黒煙を引く（出し方は m_damageSmoke の設定）
    if (m_hp < 50.0f) m_damageSmoke.Update(m_position - m_forward * 8.0f, dt);
    else              m_damageSmoke.Reset();

    if (m_isShip) {   // 船：天候・エンジン・操縦は使わない
        UpdateShip(dt);
        m_model.SetPosition(m_position);
        m_model.SetRotation(m_profile->Compose(m_rot));
        m_model.Update();
        return;
    }

    // 天候：いま居る場所の雲の濃さから、着氷と揺れを更新
    m_weather.Update(dt, CloudField::Get().DensityAt(m_position), m_position.y);
    m_engine.Update(dt, m_position.y, m_speed);   // 高い所で遅いと、エンジンが止まる（フレームアウト）
    // 高い雲（氷の粒）の中に長く居ると、機体が少しずつ傷む（撃った機体はいないので nullptr）
    if (const float hailDps = m_weather.HighCloudDamagePerSecond()) TakeDamage(hailDps * dt, nullptr);
    if (IsDead()) return;   // 傷みで落ちたら、次のフレームで爆発させる（上の IsDead の処理）

    FlightInput in;
    if (m_pilot) {
        in = m_pilot->Decide(*this, dt);  // ★ここだけが、自機と AI の違い
    }
    ApplyInput(in, dt);
    m_weapon.Update(*this, in, dt);
    m_aero.Update(*this, m_lastPull, in.sharpTurn, dt);   // 空気の流れ（翼端の白い筋など）   // ミサイル・機関砲・種類と相手の切り替え・フレア

    // モデルの向きの補正を掛けた回転（補正の中身は ModelProfile.h の表）
    const Quaternion visualRot = m_profile->Compose(m_rot);

    m_model.SetPosition(m_position);
    m_model.SetRotation(visualRot);     // ← m_rot ではなく visualRot
    m_model.Update();
}

void Aircraft::UpdateShip(float dt)
{
    // ---- 目標の針路と速さを決める ----
    fleet::Update(this, dt);   // 先頭なら、艦隊の針路（ジグザグ）と通った跡を更新する
    const float yaw = atan2f(m_forward.x, m_forward.z);   // いまの針路（0 = +Z）
    float wantYaw = yaw;
    float wantSpeed = CRUISE_SPEED;
    float rudder = SHIP_RUDDER_DEG;
    if (m_evadeTime >= 0.0f) {
        // 回避中：ミサイルと反対側へ、舵をいっぱいに切って、最大の速さで逃げる（陣形は崩す）
        m_evadeTime += dt;
        m_sinceWarn += dt;
        const float awayX = m_position.x - m_threatPos.x, awayZ = m_position.z - m_threatPos.z;
        wantYaw = atan2f(awayX, awayZ);
        wantSpeed = FLANK_SPEED;
        rudder = EVADE_TURN_DEG;
        if (m_sinceWarn > EVADE_HOLD) m_evadeTime = -1.0f;   // しばらく警告が無い：回避を終えて、陣形へ戻る
    }
    else if (fleet::IsLeader(this)) {
        wantYaw = fleet::LeaderYaw();   // 先頭：ジグザグの針路へ、ふだんの速さで
    }
    else {
        // 後続：先頭の跡の上の持ち場を追いかける。遅れていれば速く、前に出すぎたら遅く
        float slotX, slotZ, aimX, aimZ;
        if (fleet::SlotPoint(this, slotX, slotZ, aimX, aimZ)) {
            wantYaw = atan2f(aimX - m_position.x, aimZ - m_position.z);
            const float behind = (slotX - m_position.x) * m_forward.x + (slotZ - m_position.z) * m_forward.z;   // プラス = 持ち場より後ろ
            wantSpeed = CRUISE_SPEED + behind * SLOT_SPEED_GAIN * CRUISE_SPEED;
            wantSpeed = (std::max)(SLOW_SPEED, (std::min)(FLANK_SPEED, wantSpeed));
        }
    }

    // ---- 舵と速さ：大きな船らしく、上限をつけて少しずつ変える ----
    const float maxStep = rudder * 3.14159265f / 180.0f * dt;
    const float diff = WrapAngle(wantYaw - yaw);
    const float newYaw = yaw + (std::max)(-maxStep, (std::min)(maxStep, diff));
    m_rot.SetRotation(Vector3::AxisY, newYaw);   // 船は傾けない（針路だけ）
    NormalizeQuat(m_rot);
    const float dv = wantSpeed - m_speed;
    m_speed += (std::max)(-SHIP_ACCEL * dt, (std::min)(SHIP_ACCEL * dt, dv));
    UpdateAxes();
    m_position += m_forward * m_speed * dt;
    m_position.y = 0.0f;

    // 航跡（白い波）：船尾から出す
    m_wake.Update(m_position - m_forward * WAKE_BACK + Vector3(0.0f, 1.0f, 0.0f), dt);

    // 対空ミサイル：いちばん近い、低すぎない敵機を狙う
    m_samTimer -= dt;
    if (m_samTimer > 0.0f) return;
    Aircraft* best = nullptr;
    float bestDist = SAM_RANGE;
    for (Aircraft* a : s_all) {
        if (a == this || a->m_team == m_team || a->IsDead() || a->m_isShip) continue;
        if (a->m_position.y < SAM_MIN_ALT) continue;
        const float d = (a->m_position - m_position).Length();
        if (d < bestDist) { bestDist = d; best = a; }
    }
    if (best == nullptr) { m_samTimer = SAM_RETRY; return; }
    m_samTimer = m_samInterval;
    // 真上寄りに撃ち出す（誘導で相手のほうへ曲がっていく）
    Vector3 dir = best->m_position - m_position;
    dir.Normalize();
    dir += Vector3::AxisY;
    dir.Normalize();
    Missile::Launch(m_position + Vector3(0.0f, SAM_LAUNCH_HEIGHT, 0.0f), dir, m_team, best, this, weapons::Spec(WeaponType::Standard).missile);
}

void Aircraft::WarnMissile(const Vector3& missilePos)
{
    if (!m_isShip || IsDead()) return;
    if (m_evadeTime < 0.0f) m_evadeTime = 0.0f;   // 回避を始める（もう回避中なら、続ける）
    m_sinceWarn = 0.0f;
    m_threatPos = missilePos;
}

void Aircraft::UpdateAxes()
{
    m_right = Vector3::AxisX; m_rot.Apply(m_right);
    m_up = Vector3::AxisY; m_rot.Apply(m_up);
    m_forward = Vector3::AxisZ; m_rot.Apply(m_forward);
}

void Aircraft::ApplyInput(const FlightInput& in, float dt)
{
    const float alt = m_position.y;   // 高いほど空気が薄い（推力・舵・失速の速さが変わる）
    const float turnMul = m_weather.TurnMultiplier() * flightmodel::ControlFactor(m_speed, alt) * flightmodel::ControlMultiplier(alt) * m_upTurn;   // 着氷・失速・薄い空気で、旋回が鈍る
    UpdateAxes();

    // 小さな回転を3つ作って、順に掛ける（世界空間の軸で表した、機体の軸まわり）
    const float pitchBoost = in.sharpTurn ? SHARP_TURN_PITCH_MUL : 1.0f;   // 急旋回：速く曲がる（代わりに、下で速度が落ちる）
    const float rollBoost = in.sharpTurn ? SHARP_TURN_ROLL_MUL : 1.0f;
    const float speedTurn = SpeedTurnMul(m_speed);                          // 遅いほど小さく曲がれる（作業表 No.45）
    m_lastPull = fabsf(in.pitch) * turnMul * pitchBoost;   // 翼にかかる力の目安（空気の流れのエフェクトの濃さに使う）
    Quaternion pitch, roll, yaw;
    pitch.SetRotationDeg(m_right, (in.pitch * turnMul * pitchBoost * speedTurn + flightmodel::StallPitch(m_speed, alt)) * PITCH_SPEED * dt);   // 失速中は、機首が勝手に下がる
    roll.SetRotationDeg(m_forward, in.roll * -ROLL_SPEED * turnMul * rollBoost * dt);
    yaw.SetRotationDeg(m_up, in.yaw * YAW_SPEED * turnMul * dt);
    m_rot.Multiply(pitch);     // ← 回転が意図と違う軸のときは、掛ける順を入れ替える
    m_rot.Multiply(roll);
    m_rot.Multiply(yaw);
    NormalizeQuat(m_rot);

    // スロットル：A/B で割合（0～1）を変える。速度は、その割合の速度へ、時間をかけて近づく
    if (!m_engine.IsFlamedOut()) {   // エンジンが止まっている間は、スロットルが動かない（かけ直した後は、止まる前の割合に戻る）
        m_throttle = util::ClampFloat(m_throttle + in.throttle * THROTTLE_CHANGE_RATE * dt, 0.0f, 1.0f);
    }
    const float engine = m_engine.Output();                                   // 止まっている間は 0、かけ直し中は 0 から 1 へ戻る
    const float maxSpeed = SPEED_MAX * m_speedScale * m_weather.SpeedMultiplier() * flightmodel::ThrustMultiplier(alt);           // 着氷・薄い空気で、最高速度が落ちる
    const float targetSpeed = maxSpeed * m_throttle * engine;                 // いまのスロットルで出せる速度
    if (m_speed < targetSpeed) {
        const float accel = THROTTLE_ACCEL * m_upAccel * flightmodel::AccelMultiplier(m_speed, alt) * flightmodel::ThrustMultiplier(alt);   // エンジンの改造で、加速が上がる   // 滑空中は、加速で立て直しやすく
        m_speed = (std::min)(targetSpeed, m_speed + accel * dt);
    }
    else {
        m_speed -= (m_speed - targetSpeed) * AIR_DRAG_K * dt;                 // 空気抵抗：速いほど強く効く。0% でもすぐには止まらず、滑空する
    }
    // 降下で速度を得て、上昇で失う（位置エネルギーと速度の入れ替わり）。滑空の沈みも、速度に変わる
    m_speed -= m_forward.y * GRAVITY_ACCEL * dt;
    m_speed += flightmodel::SinkRate(m_speed, alt) * SINK_TO_SPEED * dt;
    if (in.sharpTurn) m_speed -= SHARP_TURN_BLEED * fabsf(in.pitch) * dt;   // 急旋回：強く引くほど、速度を失う
    m_speed = util::ClampFloat(m_speed, SPEED_MIN, SPEED_MAX);                // 速度の最低は 0。それ以上は保証しない

    // 前進（回転後の前方向で）
    UpdateAxes();
    m_position += m_forward * m_speed * dt;
    m_position.y -= flightmodel::SinkRate(m_speed, alt) * dt;   // 遅いと、揚力が足りず、高度が落ちる（滑空）

    // 風で流される（向きは変わらず、位置だけずれる。機首を風上へ向けて補正する必要が出る）
    float wx, wy, wz;
    WindField::Get().VelocityAt(m_position.x, m_position.y, m_position.z, wx, wy, wz);
    m_position.x += wx * dt;
    m_position.y += wy * dt;
    m_position.z += wz * dt;
}

void Aircraft::Render(RenderContext& rc)
{
    if (m_modelVisible) m_model.Draw(rc);   // 操縦席の視点の自機は描かない（SetModelVisible）
}
