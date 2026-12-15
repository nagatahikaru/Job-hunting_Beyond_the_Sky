// PlayerPilot.cpp
#include "stdafx.h"
#include "PlayerPilot.h"
#include "../../Aircraft.h"
#include "../../../MathUtil.h"
#include "../../WeaponSystem/Missile/Missile.h"
#include "../../../../SoundManager/SoundManager.h"
#include "../../../../Visual/VisualManager.h"

namespace {
    const float WARN_RANGE = 6000.0f;       // ミサイルがこの距離まで近づいたら、警報
    const float WARN_INTERVAL = 0.9f;       // 警報音と点滅の間隔（秒）
    const float WARN_CLEAR_TIME = 0.5f;     // 脅威が消えてから、警報をやめるまでの時間（秒）

    // 自分を狙っているミサイルが、近くにあるか
    bool IncomingMissile(const Aircraft& self)
    {
        bool found = false;
        QueryGOs<Missile>("missile", [&](Missile* m) {
            if (m->GetTarget() != &self) return true;
            if ((self.GetPosition() - m->GetPosition()).Length() < WARN_RANGE) found = true;
            return true;
        });
        return found;
    }

    // 通常の操縦。ミサイルが近づいたら Warning へ
    class FlyingState : public PlayerState
    {
    public:
        FlightInput Update(PlayerPilot& pilot, const Aircraft& self, float dt) override
        {
            (void)dt;
            if (IncomingMissile(self)) pilot.RequestState(PlayerStateId::Warning);
            return pilot.ReadPad();
        }
    };

    // 警報：音と画面の点滅を、外のマネージャーに頼む。脅威が消えたら Flying へ
    class WarningState : public PlayerState
    {
    public:
        void Enter(PlayerPilot& pilot) override { (void)pilot; m_beep = 0.0f; m_clear = 0.0f; }
        FlightInput Update(PlayerPilot& pilot, const Aircraft& self, float dt) override
        {
            m_beep -= dt;
            if (m_beep <= 0.0f) {
                m_beep = WARN_INTERVAL;
                SoundManager::Get().PlaySE(snd::Id::SeWarning);                                   // 警報音
                if (VisualManager* v = VisualManager::Find()) v->Flash(Vector3(1.0f, 0.15f, 0.1f), 0.35f, 0.5f);   // 赤い点滅
            }
            if (IncomingMissile(self)) {
                m_clear = 0.0f;
            }
            else {
                m_clear += dt;
                if (m_clear > WARN_CLEAR_TIME) pilot.RequestState(PlayerStateId::Flying);
            }
            return pilot.ReadPad();
        }
    private:
        float m_beep = 0.0f;
        float m_clear = 0.0f;
    };

    // 状態の名前から、状態のクラスを作る（新しい状態は、ここに 1 行足す）
    // 水平に戻す（LB と RB を同時に押している間）の調整値
    const float LEVEL_ROLL_GAIN = 1.0f / 0.6f;   // 傾き（ラジアン）→ ロール入力。約 35 度以上傾いていれば、いっぱいに回す
    const float LEVEL_PITCH_GAIN = 3.0f;         // 機首の上下（前方向の y）→ ピッチ入力
    const float LEVEL_PITCH_MIN = 0.5f;          // 真上・真下を向いていても、機首を水平線へ戻すための最低の効き

    // 翼を水平に、機首を水平線へ戻す入力を作る（ヨー・スロットル・武器は、プレイヤーの入力のまま）
    FlightInput LevelInput(const Aircraft& self, FlightInput in)
    {
        const Vector3 right = self.GetRight();
        const Vector3 up = self.GetUp();
        const Vector3 fwd = self.GetForward();

        // 傾き：0 = 水平、+ = 右翼が上（左に傾いている）、±π = 背面。+ のロール入力で右翼が下がる
        const float bank = atan2f(right.y, up.y);
        in.roll = util::ClampFloat(bank * LEVEL_ROLL_GAIN, -1.0f, 1.0f);

        // 機首：背面のうちはロールだけ（引くと地面へ向かうため）。上向きなら、+ のピッチ入力で機首が下がる
        const float pitchWeight = (up.y >= 0.0f) ? fmaxf(up.y, LEVEL_PITCH_MIN) : 0.0f;
        in.pitch = util::ClampFloat(fwd.y * LEVEL_PITCH_GAIN, -1.0f, 1.0f) * pitchWeight;
        return in;
    }

    // 急旋回（RT と LT を同時に押しながらスティック）の調整値
    const float SHARP_STICK_MIN = 0.2f;        // スティックをこれ以上倒したときだけ、向きを決める
    const float SHARP_ROLL_GAIN = 1.0f / 0.5f; // 傾きのずれ（ラジアン）→ ロール入力。約 30 度以上ずれていれば、いっぱいに回す
    const float SHARP_PUSH_DEG = 135.0f;       // 曲がりたい向きが、機体の真下側にこれより近ければ、背面にならずに押して曲がる
    const float PI = 3.14159265f;

    // スロットル（本家と同じく、トリガーを押している間だけ加速・減速し、離すと巡航に戻る）
    const float THROTTLE_CRUISE = 0.65f;   // 何も押していないときのスロットル
    const float THROTTLE_BOOST = 1.0f;     // RT を押している間
    const float THROTTLE_BRAKE = 0.2f;     // LT を押している間
    const float THROTTLE_GAIN = 8.0f;      // 目標のスロットルとの差 → スロットル入力（大きいほど、すぐ追いつく）

    // スティックを倒した向きへ、急旋回する入力を作る（RT と LT を同時に押している間）
    //   右 = 右へ、左 = 左へ、手前（引く）= 上へ、奥（押す）= 下へ。斜めなら、その間へ
    //   向きは「水平線から見た左右・上下」で決める（機体の傾きに引きずられない）。機体を自動で傾けて、引いて曲がる
    FlightInput SharpTurnInput(const Aircraft& self, FlightInput in)
    {
        const float sx = in.roll;    // スティックの左右（+ = 右）
        const float sy = in.pitch;   // スティックの上下（+ = 奥 = 機首下げ側）
        const float mag = sqrtf(sx * sx + sy * sy);
        if (mag < SHARP_STICK_MIN) return in;   // 倒していなければ、ふつうの入力のまま

        // 水平線から見た「右」（機体の右を水平にしたもの）。真上・真下を向いて決まらないときは、機体の右をそのまま使う
        Vector3 horizRight = self.GetRight();
        horizRight.y = 0.0f;
        if (horizRight.Length() < 0.1f) horizRight = self.GetRight();
        horizRight.Normalize();

        // 曲がりたい向き：右 × 左右 ＋ 空の上 × 上下（スティック手前 = 上）
        Vector3 want = horizRight * sx + Vector3::AxisY * (-sy);
        want.Normalize();

        // その向きが、機首を軸にして、機体の真上から右回りに何度の所にあるか。ここを 0 にするようにロールする
        float bank = atan2f(self.GetRight().Dot(want), self.GetUp().Dot(want));
        float pullSign = -1.0f;   // ピッチ入力は - で機首上げ（引く）
        if (fabsf(bank) > SHARP_PUSH_DEG * PI / 180.0f) {   // ほぼ真下へ曲がりたい：背面にならずに、押して曲がる
            bank -= (bank > 0.0f ? PI : -PI);
            pullSign = 1.0f;
        }
        in.roll = util::ClampFloat(bank * SHARP_ROLL_GAIN, -1.0f, 1.0f);   // + で右へロール

        // 傾きが合ってくるほど強く引く（合っていないのに引くと、違う方向へ曲がる）
        const float aligned = util::ClampFloat(cosf(bank), 0.0f, 1.0f);
        in.pitch = pullSign * (mag > 1.0f ? 1.0f : mag) * aligned;
        return in;
    }

    std::unique_ptr<PlayerState> MakeState(PlayerStateId id)
    {
        switch (id) {
        case PlayerStateId::Flying:  return std::unique_ptr<PlayerState>(new FlyingState());
        case PlayerStateId::Warning: return std::unique_ptr<PlayerState>(new WarningState());
        }
        return std::unique_ptr<PlayerState>(new FlyingState());
    }
}

PlayerPilot::PlayerPilot()
{
    m_fsm.Start(*this, PlayerStateId::Flying, &MakeState);
}

PlayerPilot::~PlayerPilot()
{
}

FlightInput PlayerPilot::ReadPad() const
{
    const float DEAD_ZONE = 0.1f;
    auto dz = [&](float v) { return fabsf(v) < DEAD_ZONE ? 0.0f : v; };

    // ボタンの配置は、本家エースコンバット 7 の初期設定（Xbox）に合わせている
    FlightInput in;
    in.pitch = dz(g_pad[0]->GetLStickYF());      // 左スティック上下：機首の上げ下げ（逆なら符号を反転）
    in.roll = dz(g_pad[0]->GetLStickXF());       // 左スティック左右：ロール
    if (g_pad[0]->IsPress(enButtonRB1)) in.yaw += 1.0f;   // RB / LB：ヨー
    if (g_pad[0]->IsPress(enButtonLB1)) in.yaw -= 1.0f;
    // RT（加速）と LT（減速）を同時に押して曲がると、急旋回（向きはスティック。Decide で作る）
    in.sharpTurn = g_pad[0]->IsPress(enButtonRB2) && g_pad[0]->IsPress(enButtonLB2);
    in.fire = g_pad[0]->IsTrigger(enButtonB);           // B：ミサイル
    in.gun = g_pad[0]->IsPress(enButtonA);              // A：機関砲（押している間）
    in.switchWeapon = g_pad[0]->IsTrigger(enButtonX);   // X：ミサイルの種類の切り替え（MSL → HMM → MLM → LRM）
    in.switchTarget = g_pad[0]->IsTrigger(enButtonY);   // Y：狙う相手の切り替え
    return in;
}

FlightInput PlayerPilot::Decide(const Aircraft& self, float dt)
{
    m_fsm.Tick(dt);
    FlightInput in = m_fsm.Current()->Update(*this, self, dt);

    // スロットル：RT を押している間は全開、LT は絞る、離すと巡航へ戻る。急旋回中（両方）は、そのまま
    const bool boost = g_pad[0]->IsPress(enButtonRB2);
    const bool brake = g_pad[0]->IsPress(enButtonLB2);
    if (!(boost && brake)) {
        const float target = boost ? THROTTLE_BOOST : (brake ? THROTTLE_BRAKE : THROTTLE_CRUISE);
        in.throttle = util::ClampFloat((target - self.GetThrottle()) * THROTTLE_GAIN, -1.0f, 1.0f);
    }

    // フレア：左右のスティックを両方押し込んだ瞬間（片方だけ押し込むのは、視点の切り替え。PlayerCamera が見る）
    const bool flareCombo = g_pad[0]->IsPress(enButtonLB3) && g_pad[0]->IsPress(enButtonRB3);
    in.flare = flareCombo && !m_flareComboPrev;
    m_flareComboPrev = flareCombo;

    // 水平に戻す：LB と RB を同時に押している間、スティックの代わりに自動で（ヨーは +1 と -1 で打ち消し合う）
    if (g_pad[0]->IsPress(enButtonLB1) && g_pad[0]->IsPress(enButtonRB1)) in = LevelInput(self, in);
    // 急旋回：RT と LT を同時に押している間、スティックを倒した向きへ曲がる
    else if (in.sharpTurn) in = SharpTurnInput(self, in);

    m_fsm.Apply(*this, &MakeState);       // 切り替えを頼まれていたら、次のフレームから新しい状態
    return in;
}