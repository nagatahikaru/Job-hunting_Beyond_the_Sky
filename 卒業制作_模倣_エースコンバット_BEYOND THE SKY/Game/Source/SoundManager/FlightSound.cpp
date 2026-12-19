#include "stdafx.h"
#include "FlightSound.h"
#include <cmath>
#include <algorithm>
#include "SoundManager.h"
#include "../Object/Actor/Aircraft.h"
#include "../Object/Actor/FlightModel.h"
#include "../Object/Actor/EngineFlameout.h"
#include "../Object/Actor/WeaponSystem/Missile/Missile.h"
#include "../Object/Terrain/GroundField.h"

namespace {
	// ---- BGM の切り替え ----
	const float COMBAT_RANGE = 15000.0f;     // この距離に敵がいたら、戦闘曲にする
	const float CALM_RANGE = 20000.0f;       // この距離に敵がいない状態が続いたら、静かな曲に戻す
	const float CALM_DELAY = 10.0f;          // 静かな曲に戻すまで待つ秒（すぐ戻ると、曲が行ったり来たりする）
	const float BGM_FADE = 2.0f;             // 曲を入れ替えるフェードの秒

	// ---- 風の音 ----
	const float AIRFLOW_TURN = 60.0f;        // この速さ（度/秒）で機首の向きが変わると、空気の流れの音がいちばん大きい
	const float AIRFLOW_GAIN = 0.6f;         // 空気の流れで足す風の強さ
	const float AIRFLOW_SPEED_MIN = 240.0f; // これより遅いと、空気の流れの音は出ない（翼端の筋と同じ考え方）
	const float AIRFLOW_SPEED_FULL = 560.0f;
	const float CLOUD_WIND = 0.35f;          // 雲の中で足す風の強さ（雲の濃さ 1 のとき）
	const float THIN_AIR_QUIET = 0.6f;       // 空気が薄いほど、風の音を小さくする割合（空気の濃さが 0 なら 6 割減らす。15000 m で約 4 割減）

	// ---- 海の音 ----
	const float SEA_HEIGHT = 1500.0f;        // 海面からこの高さより下で、波の音が聞こえはじめる
	const float SEA_VOLUME = 0.45f;          // 海面すれすれのときの、波の音の大きさ

	// ---- エンジン・失速 ----
	const float ENGINE_SPEED_MIN = 160.0f;   // この速さ（m/s）でエンジン音がいちばん低い
	const float ENGINE_SPEED_MAX = 640.0f;   // 最高速度でいちばん高い
	const float STALL_BEEP = 0.9f;           // 失速の警告音の間隔（秒）
	const float STALL_PITCH = 0.7f;          // 失速の警告音は、ミサイル警報（1.0）より低くする
	const float LOCKED_BEEP = 0.3f;          // 敵にロックされているときの警告音の間隔（秒。速く鳴らして、ミサイル警報と聞き分ける）
	const float LOCKED_PITCH = 1.5f;         // ロックの警告音は、ミサイル警報（1.0）より高くする
	const float LOCKED_VOLUME = 0.6f;

	float Clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

	// 前のフレームから続けて覚えておくこと
	struct State {
		FlightSound::Phase phase = FlightSound::Phase::Calm;
		float   calmTime = 0.0f;        // 近くに敵がいない状態が続いている秒
		float   stallBeep = 0.0f;       // 次の失速の警告音までの秒
		float   lockedBeep = 0.0f;      // 次のロックの警告音までの秒
		Vector3 prevForward = Vector3::Zero;
		bool    hasPrev = false;
	};
	State& S() { static State s; return s; }

	snd::Id BgmOf(FlightSound::Phase p)
	{
		switch (p) {
		case FlightSound::Phase::Combat: return snd::Id::BgmBattle;
		case FlightSound::Phase::Crisis: return snd::Id::BgmCrisis;
		default:                         return snd::Id::BgmSortie;   // 巡回中（GameLoop の表の、戦闘の画面の曲と同じ）
		}
	}

	// 敵が近いか・狙われているか・こちらが狙っているか
	void FindThreat(const Aircraft& p, bool& nearCombat, bool& nearCalm)
	{
		nearCombat = false;
		nearCalm = false;
		for (const Aircraft* a : Aircraft::GetAll()) {
			if (a == &p || a->IsDead() || a->GetTeam() == p.GetTeam()) continue;
			const float d = (a->GetPosition() - p.GetPosition()).Length();
			if (d < COMBAT_RANGE) nearCombat = true;
			if (d < CALM_RANGE) nearCalm = true;
		}
		if (p.GetWeapon().GetLockCount() > 0) nearCombat = nearCalm = true;
		QueryGOs<Missile>("missile", [&](Missile* m) {
			if (m->GetTarget() == &p) nearCombat = nearCalm = true;
			return true;
		});
	}
}

void FlightSound::Begin()
{
	S() = State();
	SoundManager::Get().PlayBgm(BgmOf(Phase::Calm));   // 出撃直後は、まだ敵が遠い（巡回中）
}

FlightSound::Phase FlightSound::CurrentPhase()
{
	return S().phase;
}

void FlightSound::Update(const Aircraft* player, float wind01, float rain01, float dt)
{
	SoundManager& sm = SoundManager::Get();
	State& s = S();
	if (player == nullptr || !Aircraft::Exists(player) || player->IsDead()) {
		sm.SetEngine(false, 0.0f);
		s.hasPrev = false;
		return;   // 撃墜後の BGM は、リザルトが入れ替える
	}
	const Aircraft& p = *player;
	const Vector3 pos = p.GetPosition();
	const float speed = p.GetSpeed();
	const EngineFlameout& engine = p.GetEngine();

	// 1) BGM：巡回中（静か）→ 戦闘 → エンジン停止（不穏）
	bool nearCombat, nearCalm;
	FindThreat(p, nearCombat, nearCalm);
	s.calmTime = nearCalm ? 0.0f : s.calmTime + dt;
	Phase next = s.phase;
	if (engine.IsFlamedOut())                  next = Phase::Crisis;
	else if (nearCombat)                       next = Phase::Combat;
	else if (s.phase == Phase::Crisis)         next = nearCalm ? Phase::Combat : Phase::Calm;   // 再始動したら、元の場面へ
	else if (s.calmTime > CALM_DELAY)          next = Phase::Calm;
	if (next != s.phase) {
		s.phase = next;
		sm.PlayBgm(BgmOf(next), BGM_FADE);
	}

	// 2) 風の音：天候の風 ＋ 空気の流れ（強く曲がるほど）＋ 雲の中。薄い空気では小さく
	const Vector3 fwd = p.GetForward();
	float turnRate = 0.0f;   // 機首の向きが変わる速さ（度/秒）
	if (s.hasPrev && dt > 0.0f) {
		const float c = (std::max)(-1.0f, (std::min)(1.0f, s.prevForward.Dot(fwd)));
		turnRate = std::acos(c) * (180.0f / 3.14159265f) / dt;
	}
	s.prevForward = fwd;
	s.hasPrev = true;
	const float speedFactor = Clamp01((speed - AIRFLOW_SPEED_MIN) / (AIRFLOW_SPEED_FULL - AIRFLOW_SPEED_MIN));
	const float airflow = AIRFLOW_GAIN * Clamp01(turnRate / AIRFLOW_TURN) * speedFactor;
	const float cloud = CLOUD_WIND * p.GetWeather().density;
	const float thin = 1.0f - THIN_AIR_QUIET * (1.0f - flightmodel::ThinAir(pos.y));   // ThinAir は濃さ（低い所 1、高いほど小さい）。薄いほど音を運ぶ空気も少ない
	const float wind = Clamp01((wind01 + airflow + cloud) * thin);

	// 3) 海の音：海の上を低く飛ぶほど大きい（雨のループ音を、波のざわめきとして使う）
	float sea = 0.0f;
	if (GroundField::Get().HeightAt(pos.x, pos.z) <= 0.0f) {
		sea = SEA_VOLUME * Clamp01(1.0f - pos.y / SEA_HEIGHT);
	}
	sm.SetWeather(wind, (std::max)(rain01, sea));   // Game が渡した天候の値を、上書きする

	// 4) エンジン：フレームアウト中は止まる。速さで高さが変わる
	const float speed01 = (speed - ENGINE_SPEED_MIN) / (ENGINE_SPEED_MAX - ENGINE_SPEED_MIN);
	const float boost = Clamp01((p.GetThrottle() - 0.85f) / 0.15f);   // RT で全開にしている間（作業表 No.46）
	sm.SetEngine(!engine.IsFlamedOut(), speed01, boost);

	// 5) 失速の警告音：STALL の間、低い音をくり返す
	if (!p.IsTakingOff() && flightmodel::IsStalling(speed, pos.y)) {   // 滑走路と、浮いた直後は鳴らさない
		s.stallBeep -= dt;
		if (s.stallBeep <= 0.0f) {
			sm.PlaySE(snd::Id::SeWarning, 0.8f, STALL_PITCH);
			s.stallBeep = STALL_BEEP;
		}
	}
	else {
		s.stallBeep = 0.0f;   // 次に失速したら、すぐ鳴る
	}

	// 6) ロックの警告音：敵にロックされている間、高い音を速くくり返す（ミサイルが飛んできたら、PlayerPilot のミサイル警報に任せる）
	bool incoming = false;
	QueryGOs<Missile>("missile", [&](Missile* m) {
		if (m->GetTarget() == &p) incoming = true;
		return true;
	});
	if (!incoming && WeaponSystem::FindLockThreat(p) == WeaponSystem::LockThreat::Locked) {
		s.lockedBeep -= dt;
		if (s.lockedBeep <= 0.0f) {
			sm.PlaySE(snd::Id::SeWarning, LOCKED_VOLUME, LOCKED_PITCH);
			s.lockedBeep = LOCKED_BEEP;
		}
	}
	else {
		s.lockedBeep = 0.0f;   // 次にロックされたら、すぐ鳴る
	}
}
