#include "stdafx.h"
#include "Tutorial.h"
#include <algorithm>
#include <cmath>
#include <memory>
#include "../Object/Actor/Aircraft.h"
#include "../Object/Actor/Pilot/EnemyPilot/AIPilot.h"
#include "../SoundManager/SoundManager.h"
#include "../Object/Actor/WeaponSystem/Missile/Missile.h"
#include "../UI/Lang.h"

namespace {
	const char* const PLANE_PATH = "Assets/modelData/fighter_enemy.tkm";   // 練習相手は敵の塗り分け

	const float START_DELAY = 5.0f;     // 戦闘が始まってから、案内を出すまで（MISSION START が消えるのを待つ）
	const float HOLD_TIME = 1.2f;       // 「押し続ける」操作は、合わせてこれだけ押したら、できたことにする
	const float STICK_MIN = 0.5f;       // スティックをこれ以上倒したら、倒したことにする
	const float GOOD_TIME = 1.2f;       // 「GOOD!」を出してから、次の操作に進むまで
	const int   GUN_SHOTS = 20;         // 機関砲は、これだけ撃ったらできたことにする
	const int   VIEW_SWITCHES = 2;      // 視点は、切り替えて、戻したらできたことにする

	const float DRONE_DISTANCE = 2500.0f;   // 的は、自機の前のこの距離に出す
	const float DRONE_LOST = 12000.0f;      // 的がこれより離れたら、もう一度前に出し直す
	const float DRONE_THROTTLE = 0.5f;      // 的のスロットル（ゆっくり飛ぶ）
	const float EVADE_DISTANCE = 3000.0f;   // よける練習のミサイルは、自機の後ろのこの距離から撃つ（約 4 秒で追いつく）
	const float EVADE_HIT_DIST = 200.0f;    // 最後に見たときこれより近くて消えたら、当たったとみなす
	const float EVADE_RETRY = 2.5f;         // 当たったら、この秒数のあとに、もう一度撃つ
	const float TRAINEE_DISTANCE = 2000.0f; // 練習相手は、自機の前のこの距離に、同じ向きで出す（始めから後ろにつける）
	const float TRAINEE_SPEED = 220.0f;     // 練習相手の速さ（m/s。約 790 km/h。自機がふつうに飛ぶより遅く、すぐ追いつける）
	const float TRAINEE_LEASH = 3500.0f;    // 自機がこれより離れたら、練習相手は自機のほうへ戻ってくる（見失わないように）
	const float TRAINEE_TURN_GAIN = 0.8f;   // 戻ってくるときの旋回の鋭さ（ゆっくり）
	const float WEAVE_PERIOD = 12.0f;       // 左右にゆっくり蛇行する周期（秒。まっすぐだけだと練習にならないので）
	const float WEAVE_YAW = 0.4f;           // 蛇行のヨーの強さ
	const float TRAINEE_MIN_ALT = 1500.0f;  // これより低くなったら、機首を上げる
	const float MIN_SPAWN_ALT = 3000.0f;    // 的・練習相手を出す、いちばん低い高さ

	/// <summary>操作ができたかの調べ方。</summary>
	enum class Check
	{
		HoldPitch, HoldRoll, HoldYaw, HoldAccel, HoldBrake, HoldHighG, HoldLevel, HoldLook,
		ViewSwitch, Radar, Gun, SwitchMissile, Flare, Evade, Drone, Fight,
	};

	/// <summary>1 つの操作の練習（名前・案内・調べ方）。文字は英語（UI のフォントは日本語も出せるが、案内は英語で統一している。日本語の説明は操作説明・ミッション選択に付けた）。
	/// 案内は、コントローラーのとき（pad）と、キーボードのとき（key）の 2 つ。キーは k2EngineLow/HID/GamePad.cpp の表と同じ。</summary>
	// title / titleJa は見出し（英語 / 日本語）。pad / key は英語の指示（パッド / キーボード）、padJa / keyJa は日本語の指示（作業表 No.23）
	struct StepDef { const wchar_t* title; const wchar_t* titleJa; const wchar_t* pad; const wchar_t* key; const wchar_t* padJa; const wchar_t* keyJa; Check check; };

	// 練習の順番：飛ぶ → 見る → 撃つ → よける → 的に当てる → 練習相手と戦う
	const StepDef STEPS[] = {
		{ L"PITCH", L"機首の上げ下げ",            L"L STICK UP / DOWN : raise or lower the nose",                   L"W / S : raise or lower the nose", L"左スティック上下：機首を上げ下げする", L"W / S：機首を上げ下げする", Check::HoldPitch },
		{ L"ROLL", L"機体を傾ける",             L"L STICK LEFT / RIGHT : bank the wings",                         L"A / D : bank the wings", L"左スティック左右：機体を傾ける", L"A / D：機体を傾ける", Check::HoldRoll },
		{ L"YAW", L"機首を左右に",              L"LB or RB (HOLD) : turn the nose left / right",                  L"B or 7 (HOLD) : turn the nose left / right", L"LB か RB（長押し）：機首を左右に向ける", L"B か 7（長押し）：機首を左右に向ける", Check::HoldYaw },
		{ L"ACCELERATE", L"加速",       L"RT (HOLD) : speed up",                                          L"8 (HOLD) : speed up", L"RT（長押し）：加速する", L"8（長押し）：加速する", Check::HoldAccel },
		{ L"BRAKE", L"減速",            L"LT (HOLD) : slow down",                                         L"N (HOLD) : slow down", L"LT（長押し）：減速する", L"N（長押し）：減速する", Check::HoldBrake },
		{ L"HIGH-G TURN", L"急旋回",      L"RT + LT + L STICK (HOLD) : sharp turn (you lose speed)",        L"8 + N + W/A/S/D (HOLD) : sharp turn (you lose speed)", L"RT + LT + 左スティック（長押し）：急旋回（速度が落ちる）", L"8 + N + W/A/S/D（長押し）：急旋回（速度が落ちる）", Check::HoldHighG },
		{ L"LEVEL OFF", L"水平に戻す",        L"LB + RB (HOLD) : wings return to level",                        L"B + 7 (HOLD) : wings return to level", L"LB + RB（長押し）：翼を水平に戻す", L"B + 7（長押し）：翼を水平に戻す", Check::HoldLevel },
		{ L"LOOK AROUND", L"まわりを見る",      L"R STICK : look around (release to look forward)",               L"ARROW KEYS : look around (release to look forward)", L"右スティック：まわりを見る（離すと前を向く）", L"矢印キー：まわりを見る（離すと前を向く）", Check::HoldLook },
		{ L"CHANGE VIEW", L"視点を変える",      L"R STICK PUSH : cockpit view, then push again to return",        L"9 : cockpit view, then press again to return", L"右スティック押し込み：操縦席の視点へ。もう一度押すと戻る", L"9：操縦席の視点へ。もう一度押すと戻る", Check::ViewSwitch },
		{ L"RADAR RANGE", L"レーダーの範囲",      L"VIEW : switch the radar range (bottom left)",                   L"SPACE : switch the radar range (bottom left)", L"VIEW：レーダーの範囲を切り替える（左下）", L"SPACE：レーダーの範囲を切り替える（左下）", Check::Radar },
		{ L"GUN", L"機関砲",              L"A (HOLD) : fire the gun",                                       L"J (HOLD) : fire the gun", L"A（長押し）：機関砲を撃つ", L"J（長押し）：機関砲を撃つ", Check::Gun },
		{ L"SWITCH MISSILE", L"ミサイルの切り替え",   L"X : change the missile type (bottom right)",                    L"L : change the missile type (bottom right)", L"X：ミサイルの種類を変える（右下）", L"L：ミサイルの種類を変える（右下）", Check::SwitchMissile },
		{ L"FLARE", L"フレア",            L"L STICK PUSH + R STICK PUSH : drop flares to fool missiles",   L"M + 9 : drop flares to fool missiles", L"左スティック押し込み + 右スティック押し込み：フレアでミサイルをそらす", L"M + 9：フレアでミサイルをそらす", Check::Flare },
		{ L"EVADE THE MISSILE", L"ミサイルをよける", L"Missile from behind! When it is close: RT+LT+L STICK, or flare", L"Missile from behind! When it is close: 8+N+W/A/S/D, or M+9", L"後ろからミサイル！ 近づいたら RT+LT+左スティック、またはフレア", L"後ろからミサイル！ 近づいたら 8+N+W/A/S/D、または M+9", Check::Evade },
		{ L"MISSILE", L"ミサイル",          L"Point at the DRONE ahead. When the box turns red, B : fire",   L"Point at the DRONE ahead. When the box turns red, K : fire", L"前の的に機首を向ける。枠が赤くなったら B：発射", L"前の的に機首を向ける。枠が赤くなったら K：発射", Check::Drone },
		{ L"FINAL : DOGFIGHT", L"仕上げ：空中戦", L"Get behind the slow TRAINEE ahead and shoot it down",           L"Get behind the slow TRAINEE ahead and shoot it down", L"前をゆっくり飛ぶ練習相手の後ろにつき、撃ち落とす", L"前をゆっくり飛ぶ練習相手の後ろにつき、撃ち落とす", Check::Fight },
	};

	const float PAD_CHECK_INTERVAL = 1.0f;   // コントローラーがつながっているかを調べる間隔（秒。つながっていないパッドを調べるのは遅いので、毎フレームはしない）

	/// <summary>コントローラーが 1 つでもつながっているか（GamePad と同じく、0〜3 番を調べる）。</summary>
	bool IsAnyPadConnected()
	{
		for (DWORD i = 0; i < XUSER_MAX_COUNT; i++) {
			XINPUT_STATE s;
			if (XInputGetState(i, &s) == ERROR_SUCCESS) return true;
		}
		return false;
	}
	const int STEP_COUNT = static_cast<int>(sizeof(STEPS) / sizeof(STEPS[0]));

	float Abs(float v) { return v < 0.0f ? -v : v; }
	float Clamp(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

	/// <summary>ミサイルの練習の的：翼を水平にして、まっすぐ・ゆっくり飛ぶだけ。</summary>
	class DronePilot : public IPilot
	{
	public:
		FlightInput Decide(const Aircraft& self, float dt) override
		{
			(void)dt;
			FlightInput in;
			in.roll = AIPilot::LevelRoll(self);                            // 翼を水平に
			in.pitch = Clamp(self.GetForward().y * 3.0f, -1.0f, 1.0f);     // 機首を水平に（+ で機首が下がる）
			in.throttle = Clamp((DRONE_THROTTLE - self.GetThrottle()) * 8.0f, -1.0f, 1.0f);
			return in;
		}
	};

	/// <summary>
	/// 実戦の練習相手：遅い速さで、翼を水平にしたまま、左右にゆっくり蛇行するだけ（撃たない・よけない）。
	/// 自機が離れすぎたら、ゆっくり自機のほうへ戻ってくる（ふつうの AI は速く動き回って、すぐ視界から消えるため使わない）。
	/// </summary>
	class TraineePilot : public IPilot
	{
	public:
		explicit TraineePilot(const Aircraft* player) : m_player(player), m_steer(AIParams::Trainee()) {}

		FlightInput Decide(const Aircraft& self, float dt) override
		{
			m_time += dt;
			FlightInput in;
			Vector3 toPlayer = Vector3::Zero;
			bool farAway = false;
			if (Aircraft::Exists(m_player) && !m_player->IsDead()) {
				toPlayer = m_player->GetPosition() - self.GetPosition();
				toPlayer.y = 0.0f;   // 高さは変えず、水平に向きだけ変える
				farAway = toPlayer.Length() > TRAINEE_LEASH;
			}
			if (farAway) {
				toPlayer.Normalize();
				m_steer.SteerToward(self, toPlayer, in, TRAINEE_TURN_GAIN, false);   // 傾けて引いて、ゆっくり戻る
			}
			else {
				in.roll = AIPilot::LevelRoll(self);                                       // 翼を水平に
				in.pitch = Clamp(self.GetForward().y * 3.0f, -1.0f, 1.0f);                // 機首を水平に
				in.yaw = std::sin(m_time * 6.2831853f / WEAVE_PERIOD) * WEAVE_YAW;        // 左右にゆっくり蛇行
			}
			if (self.GetPosition().y < TRAINEE_MIN_ALT) in.pitch = -0.5f;                // 低すぎたら機首を上げる（- で上げ）
			in.throttle = Clamp((TRAINEE_SPEED - self.GetSpeed()) * 0.02f, -1.0f, 1.0f);   // いつも同じ遅さ
			return in;
		}

	private:
		const Aircraft* m_player;   // 比べるだけ（消えていたら使わない）
		AIPilot m_steer;            // 戻るときの曲がり方（SteerToward）だけ借りる
		float m_time = 0.0f;
	};

	/// <summary>自機の前（水平）に、機体を出す。faceBack = true なら、自機のほうを向けて出す。</summary>
	Aircraft* SpawnAhead(const Aircraft& player, float distance, std::unique_ptr<IPilot> pilot, bool faceBack)
	{
		Vector3 flat = player.GetForward();
		flat.y = 0.0f;
		if (flat.Length() < 0.01f) flat = Vector3::AxisZ;
		flat.Normalize();
		Vector3 pos = player.GetPosition() + flat * distance;
		pos.y = (std::max)(player.GetPosition().y, MIN_SPAWN_ALT);
		float heading = std::atan2(flat.x, flat.z);
		if (faceBack) heading += 3.14159265f;
		Quaternion rot;
		rot.SetRotation(Vector3::AxisY, heading);

		Aircraft* a = NewGO<Aircraft>(0, "enemy");
		a->Setup(PLANE_PATH, Team::Enemy, pos, std::move(pilot));
		a->SetInitialRotation(rot);
		return a;
	}
}

void Tutorial::Init()
{
	m_ui.SetProfileId(prof::Id::UiTutorial);   // 描画の時間と描いた数を測る（FPS の調査）
	m_ui.SetTextOnTop(true);   // 四角・画像を先に描き、文字は最後に 1 回でまとめて描く（まとめ描きを減らして軽くする）
	const float H = static_cast<float>(FRAME_BUFFER_H);
	const float y = -H * 0.255f;   // 照準の下、速さの表示の上
	const Vector4 gold(1.0f, 0.85f, 0.35f, 1.0f);
	const Vector4 white(1.0f, 1.0f, 1.0f, 1.0f);

	m_panel = m_ui.AddRect(0.0f, y, 1050.0f, 150.0f, Vector4(0.0f, 0.0f, 0.0f, 0.55f));   // 左下のレーダーに重ならない幅
	m_counter = m_ui.AddText(L"", 0.0f, y + 52.0f, 0.6f, Vector4(0.7f, 0.85f, 1.0f, 1.0f));
	m_title = m_ui.AddText(L"", 0.0f, y + 18.0f, 1.0f, gold);
	m_text = m_ui.AddText(L"", 0.0f, y - 20.0f, 0.75f, white);
	m_barBack = m_ui.AddRect(0.0f, y - 55.0f, 600.0f, 10.0f, Vector4(0.2f, 0.25f, 0.35f, 0.9f));
	m_barFill = m_ui.AddRect(-300.0f, y - 55.0f, 0.0f, 10.0f, Vector4(0.55f, 1.0f, 0.65f, 1.0f));
	// GOOD! と HIT! は照準の上に出す（前は枠のすぐ上で、照準の下に映る機体に重なっていた。作業表 No.34）
	m_good = m_ui.AddText(lang::T(L"GOOD!", L"完了"), 0.0f, H * 0.165f, 1.6f, Vector4(0.55f, 1.0f, 0.65f, 1.0f));
	m_retry = m_ui.AddText(lang::T(L"HIT!  TRY AGAIN", L"被弾！ もう一度"), 0.0f, H * 0.165f, 1.3f, Vector4(1.0f, 0.4f, 0.3f, 1.0f));
	for (ui::UIText* t : { m_counter, m_title, m_text, m_good, m_retry }) t->SetShadow(true, 1.5f, Vector4(0.0f, 0.0f, 0.0f, 0.8f));
	for (ui::UIText* t : { m_title, m_text }) t->maxWidth = 1000.0f;   // 枠（幅 1050）からはみ出す長い案内は、小さくして描く（作業表 No.28）
	m_wait = START_DELAY;
	m_keyboard = !IsAnyPadConnected();
	m_padCheck = PAD_CHECK_INTERVAL;
}

bool Tutorial::IsFinished() const
{
	// 練習相手が、一度でも出てきたか。NewGO した機体は、次のフレームの Start で一覧に入るので、
	// 「最後の操作に入った」だけで勝ちを許すと、練習相手が出る前に「敵がいない＝勝ち」になってしまう
	return m_traineeSeen;
}

void Tutorial::Update(Aircraft* player, float dt)
{
	if (player == nullptr || !Aircraft::Exists(player) || player->IsDead()) return;

	// コントローラーを抜き差ししたら、案内をキーボード用 / コントローラー用に切り替える
	m_padCheck -= dt;
	if (m_padCheck <= 0.0f) {
		m_padCheck = PAD_CHECK_INTERVAL;
		const bool keyboard = !IsAnyPadConnected();
		if (keyboard != m_keyboard) { m_keyboard = keyboard; RefreshText(); }
	}

	// 戦闘の始めは、MISSION START が消えるのを待つ
	if (m_step < 0) {
		m_wait -= dt;
		if (m_wait <= 0.0f) Enter(0, *player);
		return;
	}

	// 「GOOD!」を出している間：少し待ってから、次の操作へ
	if (m_doneTimer > 0.0f) {
		m_doneTimer -= dt;
		if (m_doneTimer <= 0.0f && m_step + 1 < STEP_COUNT) Enter(m_step + 1, *player);
		return;
	}

	m_progress = Progress(m_step, *player, dt);
	if (m_progress >= 1.0f && STEPS[m_step].check != Check::Fight) {
		m_progress = 1.0f;
		m_doneTimer = GOOD_TIME;
		SoundManager::Get().PlaySE(snd::Id::SeDecide);   // できた音
	}
}

void Tutorial::Enter(int step, Aircraft& player)
{
	m_step = step;
	m_hold = 0.0f;
	m_count = 0;
	m_progress = 0.0f;
	m_doneTimer = 0.0f;
	m_baseGun = player.GetWeapon().GetGunAmmo();
	m_baseFlares = player.GetWeapon().GetFlares();
	m_baseWeapon = static_cast<int>(player.GetWeapon().GetType());
	m_prevRs = g_pad[0]->IsPress(enButtonRB3);
	m_practice = nullptr;
	m_retryTimer = 0.0f;
	if (STEPS[step].check == Check::Evade) LaunchPractice(player);
	if (STEPS[step].check == Check::Drone) SpawnDrone(player);
	if (STEPS[step].check == Check::Fight) {
		player.RefillWeapons();   // それまでの練習で使った弾・ミサイルを戻してから戦う
		SpawnTrainee(player);
	}
	RefreshText();
}

float Tutorial::Progress(int step, Aircraft& player, float dt)
{
	auto hold = [&](bool pressed) {                // 押している間だけ、時間を足す
		if (pressed) m_hold += dt;
		return m_hold / HOLD_TIME;
	};
	const bool lb = g_pad[0]->IsPress(enButtonLB1), rb = g_pad[0]->IsPress(enButtonRB1);
	const bool lt = g_pad[0]->IsPress(enButtonLB2), rt = g_pad[0]->IsPress(enButtonRB2);
	const float lx = g_pad[0]->GetLStickXF(), ly = g_pad[0]->GetLStickYF();
	const float rx = g_pad[0]->GetRStickXF(), ry = g_pad[0]->GetRStickYF();

	switch (STEPS[step].check) {
	case Check::HoldPitch:  return hold(Abs(ly) > STICK_MIN);
	case Check::HoldRoll:   return hold(Abs(lx) > STICK_MIN);
	case Check::HoldYaw:    return hold(lb != rb);                               // 片方だけ（両方は「水平に戻す」）
	case Check::HoldAccel:  return hold(rt && !lt);
	case Check::HoldBrake:  return hold(lt && !rt);
	case Check::HoldHighG:  return hold(rt && lt && (Abs(lx) > STICK_MIN || Abs(ly) > STICK_MIN));
	case Check::HoldLevel:  return hold(lb && rb);
	case Check::HoldLook:   return hold(Abs(rx) > STICK_MIN || Abs(ry) > STICK_MIN);
	case Check::ViewSwitch: {
		// 視点は、右スティックを押し込んで「離したとき」に切り替わる（PlayerCamera と同じ）。左も押していたらフレアなので数えない
		const bool rs = g_pad[0]->IsPress(enButtonRB3);
		if (m_prevRs && !rs && !g_pad[0]->IsPress(enButtonLB3)) m_count++;
		m_prevRs = rs;
		return static_cast<float>(m_count) / VIEW_SWITCHES;
	}
	case Check::Radar:
		if (g_pad[0]->IsTrigger(enButtonSelect)) m_count++;
		return static_cast<float>(m_count);
	case Check::Gun:
		return static_cast<float>(m_baseGun - player.GetWeapon().GetGunAmmo()) / GUN_SHOTS;
	case Check::SwitchMissile:
		return (static_cast<int>(player.GetWeapon().GetType()) != m_baseWeapon) ? 1.0f : 0.0f;
	case Check::Flare:
		return (player.GetWeapon().GetFlares() < m_baseFlares) ? 1.0f : 0.0f;
	case Check::Evade: {
		// 当たったあとの待ち：少ししてから、もう一度撃つ
		if (m_retryTimer > 0.0f) {
			m_retryTimer -= dt;
			if (m_retryTimer <= 0.0f) LaunchPractice(player);
			return 0.0f;
		}
		if (m_practice == nullptr) return 0.0f;
		if (m_practice->IsFlying() && m_practice->GetTarget() == &player) {   // まだ追ってくる
			m_practiceDist = (m_practice->GetPosition() - player.GetPosition()).Length();
			return 0.0f;
		}
		const bool hit = !m_practice->IsFlying() && m_practiceDist < EVADE_HIT_DIST;   // すぐそばで消えた = 当たった
		m_practice = nullptr;
		if (hit) { m_retryTimer = EVADE_RETRY; return 0.0f; }
		return 1.0f;   // フレアでそらした・振り切った（まっすぐ飛んでいった）
	}
	case Check::Drone: {
		if (m_drone == nullptr || !Aircraft::Exists(m_drone)) { m_drone = nullptr; return 1.0f; }   // 落とした（消えた）
		if (m_drone->IsDead()) return 1.0f;
		const float dist = (m_drone->GetPosition() - player.GetPosition()).Length();
		if (dist > DRONE_LOST) { DeleteGO(m_drone); m_drone = nullptr; SpawnDrone(player); }      // 見失ったら、前に出し直す
		return 1.0f - (m_drone ? m_drone->GetHP() / 100.0f : 0.0f) * 0.99f;                       // 当てるほど、棒が伸びる
	}
	case Check::Fight:
		if (Aircraft::Exists(m_trainee)) m_traineeSeen = true;   // 出てきた。ここからは、落とせば Game の判定で勝ちになる
		return 0.0f;
	}
	return 0.0f;
}

void Tutorial::LaunchPractice(Aircraft& player)
{
	// 自機の後ろ（水平）から、自機を狙って撃つ。威力は 0（当たっても傷まない。何度でもやり直せる）
	Vector3 flat = player.GetForward();
	flat.y = 0.0f;
	if (flat.Length() < 0.01f) flat = Vector3::AxisZ;
	flat.Normalize();
	const Vector3 from = player.GetPosition() - flat * EVADE_DISTANCE;
	Vector3 dir = player.GetPosition() - from;
	dir.Normalize();
	MissileSpec spec = weapons::Spec(WeaponType::Standard).missile;   // 敵が撃つのと同じ、ふつうのミサイル
	spec.damage = 0.0f;
	m_practice = Missile::Launch(from, dir, Team::Enemy, &player, nullptr, spec);
	m_practiceDist = EVADE_DISTANCE;
}

void Tutorial::SpawnDrone(const Aircraft& player)
{
	m_drone = SpawnAhead(player, DRONE_DISTANCE, std::make_unique<DronePilot>(), false);   // 同じ向きに飛ぶ（後ろから狙える）
}

void Tutorial::SpawnTrainee(const Aircraft& player)
{
	m_trainee = SpawnAhead(player, TRAINEE_DISTANCE, std::make_unique<TraineePilot>(&player), false);   // 同じ向きに出す（始めから後ろについている）
}

void Tutorial::RefreshText()
{
	if (m_step < 0) return;
	wchar_t buf[64];
	swprintf_s(buf, lang::T(L"TRAINING  %d / %d", L"訓練  %d / %d"), m_step + 1, STEP_COUNT);
	m_counter->SetText(buf);
	m_title->SetText(lang::T(STEPS[m_step].title, STEPS[m_step].titleJa));
	const StepDef& s = STEPS[m_step];
	if (lang::IsJa()) m_text->SetText(m_keyboard ? s.keyJa : s.padJa);
	else              m_text->SetText(m_keyboard ? s.key : s.pad);
}

void Tutorial::Draw(bool visible, float dt)
{
	m_ui.Update(dt);
	const bool show = visible && m_step >= 0;
	for (ui::UIElement* e : { static_cast<ui::UIElement*>(m_panel), static_cast<ui::UIElement*>(m_counter), static_cast<ui::UIElement*>(m_title),
		static_cast<ui::UIElement*>(m_text), static_cast<ui::UIElement*>(m_barBack), static_cast<ui::UIElement*>(m_barFill) }) {
		e->visible = show;
	}
	m_good->visible = show && m_doneTimer > 0.0f;
	m_retry->visible = show && m_retryTimer > 0.0f;
	if (show) {
		const bool fight = STEPS[m_step].check == Check::Fight;
		m_barBack->visible = m_barFill->visible = !fight;   // 最後の戦いは、棒を出さない
		const float p = Clamp(m_progress, 0.0f, 1.0f);
		m_barFill->w = 600.0f * p;
		m_barFill->pos.x = -300.0f + 300.0f * p;
	}
	m_ui.Draw();
}
