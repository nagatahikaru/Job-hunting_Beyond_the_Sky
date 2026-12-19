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
#include "ShipHull.h"
#include "../Wreck/Wreck.h"
#include "../CombatHold.h"
#include "../Terrain/GroundField.h"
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

    const float WAKE_RATE = 12.0f;           // 航跡の粒を、1 秒に出す数（多いと FPS が落ちる）
    const float SHIP_DAMAGE_MUL = 0.5f;      // 船は硬い（傷を 0.5 倍に。威力 50 のミサイルなら 25 で、4 発で沈む）
    const float SAM_RANGE = 7000.0f;         // 対空ミサイルを撃つ距離
    const float SAM_MIN_ALT = 80.0f;         // これより低い機体は狙わない（海面すれすれは、レーダーに映りにくい）
    const float SAM_RETRY = 1.0f;            // 相手がいなかったとき、次に探すまで


    // 滑走路の走りと離陸
    const char* const GEAR_MODEL = "Assets/modelData/fighter_gear.tkm";   // 原点は機体の中心
    const float GEAR_HEIGHT = 1.95f;         // 車輪の底から、機体の中心まで（m）
    const float GROUND_ACCEL = 13.0f;        // RT で全開のときの加速（m/s2。約 7 秒で浮ける速さになる）
    const float GROUND_BRAKE = 11.0f;        // LT のブレーキ
    const float GROUND_DRAG = 1.2f;          // 何もしないときに落ちる速さ（m/s2）
    const float GROUND_IDLE_THROTTLE = 0.66f;   // これより上のスロットルで加速する（離しているときの 0.65 では走り出さない）
    const float GROUND_STEER_DEG = 9.0f;     // 舵をいっぱいに切ったとき、1 秒に曲がる角度
    const float GROUND_YAW_MAX = 7.0f;       // 滑走路からそれてよい角度（度）
    const float GROUND_CENTERING = 1.2f;     // 舵を離したとき、まっすぐへ戻る速さ
    const float GROUND_SIDE_MAX = 20.0f;     // 真ん中からこれより横へは出ない（滑走路は ±30 m）
    const float ROTATE_SPEED = 88.0f;        // 機首を上げると浮く速さ（m/s。約 320 km/h）
    const float ROTATE_PULL = 0.3f;          // スティックをこれより手前に引いたら、機首を上げる
    const float NOSE_UP_SPEED = 11.0f;       // 地上で機首が上がる速さ（度/秒）
    const float NOSE_LIFT_DEG = 8.0f;        // 機首がここまで上がったら浮く
    const float AUTO_ROTATE_DIST = 560.0f;   // 滑走路の残りがこれより短いと、自動で加速して機首を上げる
    const float LIFT_FREE_SPEED = 310.0f;    // ここまで速くなったら、ふつうの飛行に戻す
    const float LIFT_TIME_MAX = 25.0f;       // 遅いままでも、この秒でふつうの飛行に戻す
    const float LIFT_CONTROL_MIN = 0.65f;    // 浮いた直後の、舵の効きの下限
    const float SAFE_FLOOR = 2.0f;           // 守られている間と浮いた直後は、地面からこの高さ（機体の中心）より下へ行かせない（車輪が地面に付く高さ）
    const float SAFE_LEVEL_HEIGHT = 40.0f;   // 地面からこの高さより低い所で機首が下を向いていたら、水平へ戻す
    const float SAFE_LEVEL_SPEED = 45.0f;    // 機首を戻す速さ（度/秒）
    const float GEAR_FOLD_DELAY = 1.0f;      // 浮いてから、車輪をしまい始めるまで
    const float GEAR_FOLD_TIME = 1.6f;       // しまい終わるまで
    const float GEAR_FOLD_UP = 1.5f;         // しまうとき、胴体の中へ上げる高さ

    // 落ち方（Wreck）の選び方
    const float MISSILE_DAMAGE = 30.0f;      // 最後の傷がこれより大きければ、ミサイルで落ちた
    const float BLAST_CHANCE_MISSILE = 0.55f, WING_CHANCE_MISSILE = 0.25f;   // 残りは、燃えてから爆発
    const float BLAST_CHANCE_GUN = 0.15f, WING_CHANCE_GUN = 0.55f;

    float Rand01() { return static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX); }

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
    if (IsDead() || m_protected) return;          // 落ちたあとの弾は、戦果を書き換えない。守られている間は傷つかない
    if (m_isShip) d *= SHIP_DAMAGE_MUL;           // 船は硬い
    d *= m_upDamage;                              // 装甲の改造（作業表 No.48）
    m_hp -= d;
    m_lastDamage = d;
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
    if (m_hasGear) m_gearModel.Init(GEAR_MODEL, nullptr, 0, enModelUpAxisY, /*影を落とす*/true, /*影を受ける*/false);
    m_aero.Init();                  // 空気の流れのエフェクト
    UpdateAxes();
    s_all.push_back(this);
    return true;
}

void Aircraft::Update()
{
    ProfScope ps(prof::Id::Aircraft);   // 全機の合計の時間を測る（FPS の調査）
    if (pauseflag::IsPaused()) return;     // ポーズ中は動かさない（描画はそのまま）

    if (IsDead()) {                                          // 撃墜：残骸に替えて、消す（DeleteGO の後は 1 回も来ないので、1 機につき 1 回）
        BecomeWreck();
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

    UpdateGear(dt);
    if (m_ground == GroundMode::Scripted) {   // 演出で走っている間：場所はもう決まっている
        UpdateAxes();
        ApplyModel();
        return;
    }
    if (m_ground == GroundMode::Roll) {       // 滑走路を走っている：天候も武器も使わない
        FlightInput in;
        if (m_pilot) in = m_pilot->Decide(*this, dt);
        UpdateRoll(in, dt);
        m_aero.Update(*this, 0.0f, false, dt);
        ApplyModel();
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
    if (m_ground == GroundMode::None) m_weapon.Update(*this, in, dt);   // 離陸の途中は撃てない
    m_aero.Update(*this, m_lastPull, in.sharpTurn, dt);   // 空気の流れ（翼端の白い筋など）   // ミサイル・機関砲・種類と相手の切り替え・フレア

    ApplyModel();
}

void Aircraft::ApplyModel()
{
    // モデルの向きの補正を掛けた回転（補正の中身は ModelProfile.h の表）
    const Quaternion visualRot = m_profile->Compose(m_rot);

    m_model.SetPosition(m_position);
    m_model.SetRotation(visualRot);     // ← m_rot ではなく visualRot
    m_model.Update();
    if (m_hasGear && m_gearOut > 0.0f) {   // しまうときは、胴体の中へ縮めながら上げる
        m_gearModel.SetPosition(m_position + m_up * (GEAR_FOLD_UP * (1.0f - m_gearOut) * 0.4f));
        m_gearModel.SetRotation(m_rot);
        m_gearModel.SetScale(Vector3(1.0f, (std::max)(0.05f, m_gearOut), 1.0f));
        m_gearModel.Update();
    }
}

// 落ちた機体を、残骸に替える。敵・味方・自機・船の、どれも必ずここを通る
void Aircraft::BecomeWreck()
{
    DownedRecord rec;
    rec.team = m_team;
    rec.attacker = m_lastAttacker;
    rec.self = this;

    const Wreck::Look look = m_isShip ? Wreck::Look::Ship : (m_team == Team::Ally ? Wreck::Look::Ally : Wreck::Look::Enemy);
    WreckKind kind;
    if (m_isShip)         kind = WreckKind::Ship;
    else if (m_crashed)   kind = WreckKind::Crash;        // ぶつかった：その場で爆発
    else if (m_lastAttacker == nullptr) kind = WreckKind::Burn;   // 天候の傷み
    else {
        const bool missile = m_lastDamage >= MISSILE_DAMAGE;
        const float blast = missile ? BLAST_CHANCE_MISSILE : BLAST_CHANCE_GUN;
        const float wing = missile ? WING_CHANCE_MISSILE : WING_CHANCE_GUN;
        const float r = Rand01();
        kind = (r < blast) ? WreckKind::Blast : (r < blast + wing ? WreckKind::WingLost : WreckKind::Burn);
        // 最後の 1 機は、カメラで見せるので、すぐには爆発させない（落ちていく所 → 大爆発 の順に見せる）
        if (kind == WreckKind::Blast && m_team == Team::Enemy) {
            bool last = true;
            for (const Aircraft* a : s_all) if (a != this && a->m_team == Team::Enemy && !a->IsDead()) last = false;
            if (last) kind = WreckKind::WingLost;
        }
    }
    rec.wreck = Wreck::Spawn(look, kind, m_position, m_rot, m_forward * m_speed);
    s_downed.push_back(rec);
}

// ---- 地上の走りと離陸 ----

float Aircraft::RotateSpeed() { return ROTATE_SPEED; }

void Aircraft::SetScripted(const Vector3& pos, const Quaternion& rot, float speed)
{
    m_ground = GroundMode::Scripted;
    m_position = pos;
    m_rot = rot;
    m_speed = speed;
    m_throttle = 0.65f;
    m_gearOut = 1.0f;
    UpdateAxes();
}

void Aircraft::PlaceInAir(const Vector3& pos, const Quaternion& rot, float speed)
{
    m_ground = GroundMode::None;
    m_position = pos;
    m_rot = rot;
    m_speed = speed;
    m_throttle = (std::min)(1.0f, speed / (SPEED_MAX * m_speedScale));   // 今の速さを保つスロットル
    m_gearOut = 0.0f;
    UpdateAxes();
    ApplyModel();
}

void Aircraft::BeginTakeoffRoll(float centerX, float deckY, float endZ)
{
    m_ground = GroundMode::Roll;
    m_deckX = centerX;
    m_deckY = deckY;
    m_deckEndZ = endZ;
    m_nose = 0.0f;
    m_gearOut = 1.0f;
}

void Aircraft::UpdateRoll(const FlightInput& in, float dt)
{
    const float left = m_deckEndZ - m_position.z;        // 滑走路の残り
    const bool autoRun = left < AUTO_ROTATE_DIST;        // 残りが短い：自動で走らせて、浮かせる
    m_throttle = util::ClampFloat(m_throttle + in.throttle * THROTTLE_CHANGE_RATE * 2.0f * dt, 0.0f, 1.0f);

    // 速さ：RT で加速、LT でブレーキ、どちらも無ければ少しずつ遅くなる
    const float push = autoRun ? 1.0f : util::ClampFloat((m_throttle - GROUND_IDLE_THROTTLE) / (1.0f - GROUND_IDLE_THROTTLE), 0.0f, 1.0f);
    if (push > 0.0f)             m_speed += GROUND_ACCEL * push * dt;
    else if (m_throttle < 0.5f)  m_speed -= GROUND_BRAKE * dt;
    else                         m_speed -= GROUND_DRAG * dt;
    m_speed = (std::max)(0.0f, m_speed);

    // 向き：スティックの左右と RB・LB で少し曲がる。離すと、滑走路の向きへ戻る
    float yawDeg = atan2f(m_forward.x, m_forward.z) * 180.0f / 3.14159265f;
    const float steer = util::ClampFloat(in.roll + in.yaw, -1.0f, 1.0f);
    const float grip = util::ClampFloat(m_speed / 15.0f, 0.0f, 1.0f);   // 止まっている間は曲がらない
    yawDeg += steer * GROUND_STEER_DEG * grip * dt;
    if (fabsf(steer) < 0.1f) yawDeg -= yawDeg * (std::min)(1.0f, GROUND_CENTERING * grip * dt);
    yawDeg = util::ClampFloat(yawDeg, -GROUND_YAW_MAX, GROUND_YAW_MAX);

    // 機首：浮ける速さになってから引くと上がる。戻すと下りる
    const bool pull = autoRun || in.pitch < -ROTATE_PULL;
    if (m_speed >= ROTATE_SPEED && pull) m_nose += NOSE_UP_SPEED * dt;
    else                                 m_nose = (std::max)(0.0f, m_nose - NOSE_UP_SPEED * dt);

    Quaternion pitch, yaw;
    pitch.SetRotationDeg(Vector3::AxisX, -m_nose);
    yaw.SetRotationDeg(Vector3::AxisY, yawDeg);
    m_rot = pitch;
    m_rot.Multiply(yaw);
    NormalizeQuat(m_rot);
    UpdateAxes();

    Vector3 flat(m_forward.x, 0.0f, m_forward.z);
    flat.Normalize();
    m_position += flat * (m_speed * dt);
    m_position.x = util::ClampFloat(m_position.x, m_deckX - GROUND_SIDE_MAX, m_deckX + GROUND_SIDE_MAX);
    m_position.y = m_deckY + GEAR_HEIGHT;

    if (m_nose >= NOSE_LIFT_DEG) {   // 浮いた
        m_ground = GroundMode::LiftOff;
        m_liftTime = 0.0f;
        m_throttle = 1.0f;
    }
}

void Aircraft::UpdateGear(float dt)
{
    if (!m_hasGear || IsOnGround()) return;
    if (m_ground == GroundMode::LiftOff && m_liftTime < GEAR_FOLD_DELAY) return;
    m_gearOut = (std::max)(0.0f, m_gearOut - dt / GEAR_FOLD_TIME);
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
    m_wake.Update(m_position - m_forward * shiphull::WAKE_BACK + Vector3(0.0f, 1.0f, 0.0f), dt);

    // 対空ミサイル：いちばん近い、低すぎない敵機を狙う
    if (combathold::IsHeld()) return;   // 自機が離陸するまでは、撃たない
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
    Missile::Launch(m_position + Vector3(0.0f, shiphull::LAUNCH_HEIGHT, 0.0f), dir, m_team, best, this, weapons::Spec(WeaponType::Standard).missile);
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

void Aircraft::ApplyInput(const FlightInput& input, float dt)
{
    FlightInput in = input;
    if (m_pitchDownLocked) in.pitch = (std::min)(in.pitch, 0.0f);   // 離陸の間は、下（プラス）を受け付けない。上・左右はそのまま
    const float alt = m_position.y;   // 高いほど空気が薄い（推力・舵・失速の速さが変わる）
    float turnMul = m_weather.TurnMultiplier() * flightmodel::ControlFactor(m_speed, alt) * flightmodel::ControlMultiplier(alt) * m_upTurn;   // 着氷・失速・薄い空気で、旋回が鈍る
    // 浮いた直後は遅いので、そのままでは失速して落ちる。速くなるまで、失速・沈み・上昇で失う速さを弱める
    const bool lifting = (m_ground == GroundMode::LiftOff);
    const float fall = lifting ? util::ClampFloat((m_speed - ROTATE_SPEED) / (LIFT_FREE_SPEED - ROTATE_SPEED), 0.0f, 1.0f) * 0.5f : 1.0f;
    if (lifting) turnMul = (std::max)(turnMul, LIFT_CONTROL_MIN);
    UpdateAxes();

    // 小さな回転を3つ作って、順に掛ける（世界空間の軸で表した、機体の軸まわり）
    const float pitchBoost = in.sharpTurn ? SHARP_TURN_PITCH_MUL : 1.0f;   // 急旋回：速く曲がる（代わりに、下で速度が落ちる）
    const float rollBoost = in.sharpTurn ? SHARP_TURN_ROLL_MUL : 1.0f;
    const float speedTurn = SpeedTurnMul(m_speed);                          // 遅いほど小さく曲がれる（作業表 No.45）
    m_lastPull = fabsf(in.pitch) * turnMul * pitchBoost;   // 翼にかかる力の目安（空気の流れのエフェクトの濃さに使う）
    Quaternion pitch, roll, yaw;
    pitch.SetRotationDeg(m_right, (in.pitch * turnMul * pitchBoost * speedTurn + flightmodel::StallPitch(m_speed, alt) * (lifting ? 0.0f : 1.0f)) * PITCH_SPEED * dt);   // 失速中は、機首が勝手に下がる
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
    m_speed -= m_forward.y * GRAVITY_ACCEL * fall * dt;
    m_speed += flightmodel::SinkRate(m_speed, alt) * fall * SINK_TO_SPEED * dt;
    if (in.sharpTurn) m_speed -= SHARP_TURN_BLEED * fabsf(in.pitch) * dt;   // 急旋回：強く引くほど、速度を失う
    m_speed = util::ClampFloat(m_speed, SPEED_MIN, SPEED_MAX);                // 速度の最低は 0。それ以上は保証しない

    // 前進（回転後の前方向で）
    UpdateAxes();
    m_position += m_forward * m_speed * dt;
    m_position.y -= flightmodel::SinkRate(m_speed, alt) * (lifting ? 0.0f : 1.0f) * dt;   // 遅いと、揚力が足りず、高度が落ちる（滑空）

    // 風で流される（向きは変わらず、位置だけずれる。機首を風上へ向けて補正する必要が出る）
    float wx, wy, wz;
    WindField::Get().VelocityAt(m_position.x, m_position.y, m_position.z, wx, wy, wz);
    m_position.x += wx * dt;
    m_position.y += wy * dt;
    m_position.z += wz * dt;

    if (lifting) {
        m_liftTime += dt;
        m_speed = (std::max)(m_speed, ROTATE_SPEED);
        if (m_speed >= LIFT_FREE_SPEED || m_liftTime > LIFT_TIME_MAX) m_ground = GroundMode::None;
    }
    // 守られている間（離陸・最後の撃破）は Crash が効かない。浮いた直後と合わせて、ここで地面の下へ行かせない
    //（前は浮いた直後だけだったので、それが終わったあとに下を入れると、地面を通り抜けた）
    if (lifting || m_protected) {
        const float floorY = GroundField::Get().HeightAt(m_position.x, m_position.z) + SAFE_FLOOR;
        if (m_position.y < floorY + SAFE_LEVEL_HEIGHT && m_forward.y < 0.0f) {
            const float downDeg = asinf((std::min)(1.0f, -m_forward.y)) * 180.0f / 3.14159265f;
            Quaternion up;
            up.SetRotationDeg(m_right, -(std::min)(downDeg, SAFE_LEVEL_SPEED * dt));   // マイナスで機首が上がる
            m_rot.Multiply(up);
            NormalizeQuat(m_rot);
            UpdateAxes();
        }
        m_position.y = (std::max)(m_position.y, floorY);
    }
}

void Aircraft::Render(RenderContext& rc)
{
    if (m_modelVisible) m_model.Draw(rc);   // 操縦席の視点の自機は描かない（SetModelVisible）
    if (m_modelVisible && m_hasGear && m_gearOut > 0.0f) m_gearModel.Draw(rc);
}
