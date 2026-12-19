// PlayerCamera.cpp
#include "stdafx.h"
#include "PlayerCamera.h"
#include "../Actor/Aircraft.h"
#include "../PauseFlag.h"
#include "../../Effect/ParticleSystem.h"

namespace {
    // 距離は m。機体は全長 19 m（中心から尾翼の端まで 約 9.5 m）、高さ 約 4 m。
    // カメラは「機体から見たずれ」だけをなめらかに追わせる（位置そのものを追わせると、速さ ÷ 追従速度 ぶん、
    // 例えば 500 m/s なら 80 m 以上も後ろに取り残され、機体が小さく見えていた）
    const float CAM_BACK = 26.0f, CAM_UP = 3.5f, CAM_FOLLOW = 6.0f;   // 後ろからの視点（カメラの位置、高さ、向きの追従速度）
    const float CAM_SPEED_BACK = 0.01f;  // 速いほど少し後ろへ（1 m/s あたり。最高 640 m/s で +6.4 m）。速さを感じられるように
    const float CAM_LOOK_AHEAD = 5.0f;   // 機体の中心より、これだけ前を見る
    const float CAM_LOOK_UP = 3.0f;      // 見る場所を、機体の上にこれだけ上げる。機体が画面の下に寄り、照準（画面の中央）が機体に隠れない
    const float CAM_SHAKE = 0.1f;        // 揺れの最大の大きさ（m）
    const float HIT_SHAKE = 0.8f;        // 当たったときの揺れの大きさ（m。作業表 No.10）
    const float HIT_SHAKE_TIME = 0.35f;  // 当たったときに揺らす秒

    // 速さを感じさせる（作業表 No.46。試遊で「加速感がない」と言われたため）
    const float FOV_FAST_SPEED_MIN = 420.0f;   // これより速いと、画角を広げはじめる（巡航 約 416 m/s）
    const float FOV_FAST_SPEED_MAX = 640.0f;   // 最高速度で、いちばん広い
    const float FOV_SPEED_ADD_DEG = 9.0f;      // 速さで広げる量（度）
    const float FOV_BOOST_ADD_DEG = 4.0f;      // RT で全開にしている間、さらに広げる量（度）
    const float FOV_FOLLOW = 3.0f;             // 画角を変える速さ（なめらかに）
    const float BOOST_BACK = 3.0f;             // 全開の間、カメラをこれだけ後ろへ（m）
    const float STREAK_SPEED_MIN = 430.0f;     // これより速いと、風の筋を流す
    const float STREAK_RATE = 90.0f;           // 最高速度のときの、1 秒あたりの筋の粒の数
    const float STREAK_AHEAD_MIN = 25.0f;      // 筋の粒を置く、カメラの前の距離（m）
    const float STREAK_AHEAD_MAX = 80.0f;
    const float STREAK_SIDE_MIN = 5.0f;        // 視線から横へのずれ（m。真ん中は機体と照準なので空ける）
    const float STREAK_SIDE_MAX = 22.0f;

    float Clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }
    float Rand01() { return static_cast<float>(rand()) / RAND_MAX; }

    // 風の筋の粒（空中に止まっていて、機体がその横を高速で通り過ぎる＝後ろへ流れて見える）
    ParticleDesc StreakDesc()
    {
        ParticleDesc d;
        d.glow = false;
        d.lifeMin = 0.35f; d.lifeMax = 0.5f;
        d.speedMin = d.speedMax = 0.0f;
        d.spread = 0.0f;
        d.radiusStart = 0.14f; d.radiusEnd = 0.08f;
        d.colorStart = Vector4(1.0f, 1.0f, 1.0f, 0.35f); d.colorEnd = Vector4(1.0f, 1.0f, 1.0f, 0.0f);
        return d;
    }
    const float VIEW_NEAR = 0.5f, VIEW_FAR = 100000.0f;      // 描画する距離の範囲（m）
    const float COCKPIT_NEAR = 0.1f;                          // 操縦席の視点は、機首のすぐ前から描く

    // 操縦席の視点：目の位置。自機のモデルは描かない（Aircraft::SetModelVisible）。
    // 目は機首の少し前のまま（自分のミサイル・機関砲の弾が、後ろから前へ飛んでいくように見える）
    // 機体は長さ 19 m（中心から機首まで約 9.6 m）。機首より前・操縦席くらいの高さに置く
    const float COCKPIT_FORWARD = 10.0f;
    const float COCKPIT_UP = 1.2f;

    // 操縦席の中のモデル（計器盤・ひさし・キャノピーの枠・計器の画面）。
    // モデルは「目が原点・前が +Z・上が +Y・単位 m」で、約 2 m 先に置いた板と棒でできている。
    // 縦の画角 60 度・16:9 のとき、計器盤の上の端が画面の下から 約 6% に来る（HUD の下の段＝HP・レーダー・武器より下）
    const char* COCKPIT_MODEL = "Assets/modelData/cockpit.tkm";
    const float COCKPIT_MODEL_FOV_DEG = 60.0f;   // モデルを作ったときの縦の画角（度）。画角が広がっても、画面の同じ場所に見えるように直す
    const float COCKPIT_MODEL_DOWN = 0.0f;       // モデルを目より下げる量（m）。0.05 で、計器盤が画面の高さの 約 2% 下がる（- で上がる）
    const float COCKPIT_MODEL_SPREAD = 1.0f;     // 画面の中心から外へ広げる倍率。1 より大きいと、計器盤は下へ・枠は外へ寄る

    // 見回し（右スティック）
    const float LOOK_YAW_MAX = 3.14159265f;          // 左右は真後ろ（180 度）まで
    const float LOOK_PITCH_MAX = 70.0f * 3.14159265f / 180.0f;   // 上下は 70 度まで
    const float LOOK_FOLLOW = 8.0f;                  // スティックに追いつく速さ（離すと、この速さで前に戻る）
    const float LOOK_DEAD_ZONE = 0.15f;
}

bool PlayerCamera::Start()
{
    g_camera3D->SetNear(VIEW_NEAR);   // 遠くまで映すので、手前は少し削って深度の精度を守る（カメラは機体の 1000 後ろなので、機体は削れない）
    g_camera3D->SetFar(VIEW_FAR);     // 遠くは霧で自然に消える（手前と奥の比を 10 万倍までに抑えて、深度の精度を守る）
    m_baseFov = g_camera3D->GetViewAngle();
    m_fov = m_baseFov;
    m_cockpit.Init(COCKPIT_MODEL, nullptr, 0, enModelUpAxisY, /*影を落とす*/false, /*影を受ける*/false);
    return true;
}

PlayerCamera::~PlayerCamera()
{
    if (m_baseFov > 0.0f) g_camera3D->SetViewAngle(m_baseFov);
    if (m_target && Aircraft::Exists(m_target)) m_target->SetModelVisible(true);   // 隠したままにしない
}

void PlayerCamera::SetTarget(Aircraft* target)
{
    if (m_target && m_target != target && Aircraft::Exists(m_target)) m_target->SetModelVisible(true);   // 前の機体は、見えるように戻す
    m_target = target;
}

void PlayerCamera::SetPaused(bool paused)
{
    if (m_paused == paused) return;
    m_paused = paused;
    m_initialized = false;
    m_cockpitPlaced = false;                       // 操縦席のモデルは描かない
    m_fov = m_baseFov;
    g_camera3D->SetViewAngle(m_baseFov);
    g_camera3D->SetNear((!paused && m_view == View::Cockpit) ? COCKPIT_NEAR : VIEW_NEAR);
    if (paused && m_target && Aircraft::Exists(m_target)) m_target->SetModelVisible(true);   // 外から映すので、自機を見せる
}

void PlayerCamera::Render(RenderContext& rc)
{
    if (m_view == View::Cockpit && m_cockpitPlaced) m_cockpit.Draw(rc);   // 後ろからの視点では描かない
}

void PlayerCamera::UpdateCockpit(const Vector3& eye)
{
    // 画角が広がると、同じモデルでも画面の中心へ寄って見える（計器盤が HUD に重なる）。
    // 目を中心に横と縦だけ広げると、画面での位置が変わらない（奥行きはそのまま）
    const float spread = tanf(m_fov * 0.5f) / tanf(COCKPIT_MODEL_FOV_DEG * 0.5f * 3.14159265f / 180.0f) * COCKPIT_MODEL_SPREAD;
    m_cockpit.SetPosition(eye - m_target->GetUp() * COCKPIT_MODEL_DOWN);
    m_cockpit.SetRotation(m_target->GetRotation());   // 機体の向き（見回しても、操縦席は機体に付いたまま）
    m_cockpit.SetScale({ spread, spread, 1.0f });
    m_cockpit.Update();
    m_cockpitPlaced = true;
}

void PlayerCamera::UpdateSpeedFeel(const Vector3& camPos, const Vector3& lookDir, float dt)
{
    const float speed = m_target->GetSpeed();
    const float fast = Clamp01((speed - FOV_FAST_SPEED_MIN) / (FOV_FAST_SPEED_MAX - FOV_FAST_SPEED_MIN));
    const float boost = Clamp01((m_target->GetThrottle() - 0.85f) / 0.15f);   // RT で全開（100%）にしているか

    // 画角：速いほど・全開ほど広げる（まわりが後ろへ流れて見え、速さを感じる）。
    // 操縦席の視点は広げない（広げると、操縦席のモデルを引き伸ばすことになり、画面の端がゆがむ）
    const bool cockpit = (m_view == View::Cockpit);
    const float want = cockpit ? m_baseFov : m_baseFov + (FOV_SPEED_ADD_DEG * fast + FOV_BOOST_ADD_DEG * boost) * 3.14159265f / 180.0f;
    if (cockpit) m_fov = want;   // 切り替えた瞬間から、いつもの画角
    else         m_fov += (want - m_fov) * (1.0f - expf(-FOV_FOLLOW * dt));
    g_camera3D->SetViewAngle(m_fov);

    // 風の筋：カメラの前の空中に、白い小さな粒を置いていく（速いほど多い）
    const float streak = Clamp01((speed - STREAK_SPEED_MIN) / (FOV_FAST_SPEED_MAX - STREAK_SPEED_MIN));
    ParticleSystem* ps = ParticleSystem::Get();
    if (ps == nullptr || streak <= 0.0f) { m_streakAcc = 0.0f; return; }
    m_streakAcc += STREAK_RATE * streak * dt;
    const Vector3 right = m_target->GetRight(), up = m_target->GetUp();
    const ParticleDesc desc = StreakDesc();
    while (m_streakAcc >= 1.0f) {
        m_streakAcc -= 1.0f;
        const float ahead = STREAK_AHEAD_MIN + (STREAK_AHEAD_MAX - STREAK_AHEAD_MIN) * Rand01();
        const float ang = Rand01() * 6.2831853f;
        const float side = STREAK_SIDE_MIN + (STREAK_SIDE_MAX - STREAK_SIDE_MIN) * Rand01();
        const Vector3 at = camPos + lookDir * ahead + right * (cosf(ang) * side) + up * (sinf(ang) * side);
        ps->Emit(desc, at, 1);
    }
}

void PlayerCamera::UpdateViewSwitch()
{
    // 右スティックを押して、離したときに切り替える。押している間に左も押し込んだら、フレアなので切り替えない
    const bool rs = g_pad[0]->IsPress(enButtonRB3);
    if (rs) {
        if (!m_rsHeld) { m_rsHeld = true; m_rsCombo = false; }
        if (g_pad[0]->IsPress(enButtonLB3)) m_rsCombo = true;
    }
    else if (m_rsHeld) {
        m_rsHeld = false;
        if (!m_rsCombo) {
            m_view = (m_view == View::Chase) ? View::Cockpit : View::Chase;
            g_camera3D->SetNear(m_view == View::Cockpit ? COCKPIT_NEAR : VIEW_NEAR);
            m_initialized = false;   // 後ろからに戻るとき、カメラを一気に正しい位置へ
        }
    }
}

void PlayerCamera::UpdateLook(float dt)
{
    // 操縦席の視点は、見回さない（操縦席は前から見た形だけのモデルなので、横・後ろを向くと作り物だと分かってしまう）
    if (m_view == View::Cockpit) { m_lookYaw = 0.0f; m_lookPitch = 0.0f; return; }
    auto dz = [](float v) { return fabsf(v) < LOOK_DEAD_ZONE ? 0.0f : v; };
    const float wantYaw = dz(g_pad[0]->GetRStickXF()) * LOOK_YAW_MAX;
    const float wantPitch = dz(g_pad[0]->GetRStickYF()) * LOOK_PITCH_MAX;
    const float t = 1.0f - expf(-LOOK_FOLLOW * dt);
    m_lookYaw += (wantYaw - m_lookYaw) * t;
    m_lookPitch += (wantPitch - m_lookPitch) * t;
}

void PlayerCamera::Update()
{
    if (m_paused || pauseflag::IsPaused()) return;     // 演出の間と、ポーズ中は止める
    if (!m_target || !Aircraft::Exists(m_target)) { m_target = nullptr; m_cockpitPlaced = false; return; }

    const float dt = g_gameTime->GetFrameDeltaTime();
    UpdateViewSwitch();
    UpdateLook(dt);
    m_target->SetModelVisible(m_view != View::Cockpit);   // 操縦席の視点では、自機のモデルを描かない

    const Vector3 pos = m_target->GetPosition();
    const Vector3 fwd = m_target->GetForward();
    const Vector3 up = m_target->GetUp();
    const Vector3 right = m_target->GetRight();

    // 見る向き：機首の向きを、見回した分だけ回す（左右は機体の上を軸に、上下は右を軸に）
    Vector3 lookDir = fwd * (cosf(m_lookYaw) * cosf(m_lookPitch))
                    + right * (sinf(m_lookYaw) * cosf(m_lookPitch))
                    + up * sinf(m_lookPitch);
    lookDir.Normalize();

    // 雲の中・着氷中は、カメラを揺らして、パッドを振動させる（揺れは追従位置に溜めない）
    Vector3 shake = Vector3::Zero;
    const float vib = m_target->GetWeather().vibration;
    if (vib > 0.01f) {
        auto r = []() { return (static_cast<float>(rand()) / RAND_MAX) * 2.0f - 1.0f; };
        shake = Vector3(r(), r(), r()) * (vib * CAM_SHAKE);
        g_pad[0]->SetVibration(0.1f, vib * 0.6f);
    }

    // 当たったとき：少しの間だけ強く揺らして、パッドも震わせる
    const int hits = m_target->GetHitCount();
    if (m_hitsSeen && hits > m_lastHits) {
        m_hitShake = HIT_SHAKE_TIME;
        g_pad[0]->SetVibration(0.25f, 0.8f);
    }
    m_lastHits = hits;
    m_hitsSeen = true;
    if (m_hitShake > 0.0f) {
        m_hitShake -= dt;
        auto r = []() { return (static_cast<float>(rand()) / RAND_MAX) * 2.0f - 1.0f; };
        shake += Vector3(r(), r(), r()) * (HIT_SHAKE * (m_hitShake > 0.0f ? m_hitShake / HIT_SHAKE_TIME : 0.0f));
    }

    if (m_view == View::Cockpit) {
        // 操縦席：機体にぴったり付いて動く（遅れなし）。揺れは小さめ
        const Vector3 eye = pos + fwd * COCKPIT_FORWARD + up * COCKPIT_UP;
        m_cameraPos = eye;
        g_camera3D->SetPosition(eye + shake * 0.3f);
        g_camera3D->SetTarget(eye + lookDir * 1000.0f);
    }
    else {
        // 後ろから：見る向きの反対側の、少し上にカメラを置く。
        // 機体からの「ずれ」だけを少し遅れて追わせる（旋回すると、カメラが少し外へふくらむ）。位置は毎フレーム機体に付いていく
        const float back = CAM_BACK + m_target->GetSpeed() * CAM_SPEED_BACK
            + BOOST_BACK * Clamp01((m_target->GetThrottle() - 0.85f) / 0.15f);   // 全開の間は、少し後ろへ（置いていかれる感じ）
        const Vector3 wantOffset = lookDir * -back + up * CAM_UP;
        if (!m_initialized) { m_cameraPos = wantOffset; m_initialized = true; }   // m_cameraPos は、機体からのずれ
        const float t = 1.0f - expf(-CAM_FOLLOW * dt);
        m_cameraPos += (wantOffset - m_cameraPos) * t;
        g_camera3D->SetPosition(pos + m_cameraPos + shake);
        g_camera3D->SetTarget(pos + lookDir * CAM_LOOK_AHEAD + up * CAM_LOOK_UP);
    }
    g_camera3D->SetUp(up);
    UpdateSpeedFeel(g_camera3D->GetPosition(), lookDir, dt);
    if (m_view == View::Cockpit) UpdateCockpit(m_cameraPos);   // 画角が決まってから置く（m_cameraPos は目の位置）
    else m_cockpitPlaced = false;
    g_camera3D->Update();
}
