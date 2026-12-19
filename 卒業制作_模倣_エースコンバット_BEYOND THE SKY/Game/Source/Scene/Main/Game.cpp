#include "stdafx.h"
#include <chrono>
#include <random>
#include <cmath>
#include "Game.h"
#include "imgui.h"
#include "../../Object/Actor/Aircraft.h"
#include "../../Object/Actor/Pilot/MainPilot/PlayerPilot.h"
#include "../../Object/Camera/PlayerCamera.h"
#include "../../Object/Actor/Pilot/EnemyPilot/AIPilot.h"
#include "../../Object/Actor/Pilot/EnemyPilot/IdlePilot.h"
#include "../../Object/Actor/WeaponSystem/Missile/Missile.h"
#include "../../Object/Actor/ShipFleet.h"
#include "../../Object/Actor/ShipHull.h"
#include "../Result/Result.h"
#include "../../Weather/SkyModel.h"
#include "../../Weather/Cloud/CloudField.h"
#include "../../Weather/Wind/WindField.h"
#include "../../Weather/Storm/StormField.h"
#include "../../SoundManager/SoundManager.h"
#include "../../Object/ModelProfile.h"
#include "../../Visual/VisualManager.h"
#include "../../Debug/GameDebugUi.h"
#include "../../Object/PauseFlag.h"
#include "../../Object/Altitude.h"
#include "../../Object/Terrain/GroundField.h"
#include "PauseMenu.h"
#include "../GameLoop/GameLoop.h"
#include "../../Mission/MissionTable.h"
#include "../../UI/Minimap/Minimap.h"
#include "../../Object/GameSettings.h"
#include "../../Mission/ClearRecords.h"
#include "../../SoundManager/FlightSound.h"
#include "../../Debug/FrameProfiler.h"
#include "../../Mission/MissionArea.h"
#include "../../Object/CombatHold.h"
#include "../../Object/Camera/EventCamera.h"
#include "../../Object/Actor/Pilot/AutoPilot.h"
#include "../../Object/Wreck/Wreck.h"

namespace {
	// 作戦空域（ミッションの有効範囲）。地形の広さ（真ん中から端まで）を 100% として、その 80% を半径にする
	const float AREA_RATIO = 0.8f;
	const float SEA_HALF_SIZE = 20000.0f;      // 海だけのマップは、山と同じ広さ（20 km）を元にする
	const float AREA_SPAWN_MARGIN = 2500.0f;   // 出撃位置（原点）は、境目からこれだけ内側に入るように、円の真ん中を寄せる
	const float AREA_WARN_DISTANCE = 1500.0f;  // 境目までこれより近いと、警告
	const float AREA_OUT_TIME = 5.0f;          // 外に出てから、この秒のうちに戻らないと失敗
	const float AREA_WARN_COOLDOWN = 20.0f;    // 境目の警告の無線を、また言うまでの秒
	const float SHIP_AREA_MARGIN = 1000.0f;    // 船の艦隊は、境目からこれ以上内側に出す

	const float GLOBAL_STORM_CHANCE = 0.05f;   // 全域ストームが起きる確率（出撃 1 回あたり 5%）

	// 戦闘機のモデル（形は同じで、塗り分けだけ違う）。自機・味方は灰色の迷彩、敵は暗い迷彩に赤い印
	const char* const ALLY_PLANE_MODEL = "Assets/modelData/fighter_ally.tkm";
	const char* const ENEMY_PLANE_MODEL = "Assets/modelData/fighter_enemy.tkm";
}




namespace {
	const float BRIEFING_TIME = 0.5f;   // 機体が登録されるのを待つ時間（秒）
	const float END_WAIT_TIME = 3.0f;   // 負けてからリザルトへの待ち時間（秒。空域から出た・時間切れ）
	const float WIN_WAIT_TIME = 0.8f;   // 最後の撃破を見せ終わってから、リザルトへ

	// 最後の撃破と、自機が落ちるところの見せ方（秒）
	const float FINAL_BLAST_TIME = 4.6f;     // 落ちきらなければ、ここで空中で大爆発させる
	const float FINAL_MIN_TIME = 4.0f;       // すぐに終わっても、これだけは見せる
	const float FINAL_AFTER_TIME = 2.4f;     // 爆発・墜落のあと、見せておく時間
	const float FINAL_MAX_TIME = 13.0f;
	const float FALL_CUT_TIME = 4.0f;        // 自機の残骸を追ってから、地面の近くへカットを変えるまで
	const float FALL_AFTER_TIME = 2.6f;
	const float FALL_MAX_TIME = 10.0f;
	const float WRECK_SKIP_LOCK = 2.0f;      // A でとばせるようになるまで（機関砲の A と混ざらないように）

	bool SkipPressed(float flowTime) { return flowTime > WRECK_SKIP_LOCK && g_pad[0]->IsTrigger(enButtonA); }

	// 開始直後：機体は Start() で自分を登録するので、少し待ってから判定を始める
	class BriefingFlow : public GameFlowState
	{
	public:
		void Update(Game& game, float dt) override
		{
			(void)dt;
			if (game.FlowTime() >= BRIEFING_TIME) game.RequestFlow(GameFlowId::Playing);
		}
	};

	// 離陸：誘導路は自動、滑走路からはプレイヤー。少し上ったら暗転して、作戦の空へ移ってから戦闘へ
	class TakeoffFlow : public GameFlowState
	{
	public:
		void Update(Game& game, float dt) override
		{
			if (g_pad[0]->IsTrigger(enButtonStart)) { game.RequestPause(); return; }
			if (game.UpdateTakeoff(dt)) game.RequestFlow(GameFlowId::Playing);
		}
	};

	// 最後の敵が落ちた：カメラで見せてから、勝ちへ
	class FinalKillFlow : public GameFlowState
	{
	public:
		void Enter(Game& game) override { game.BeginFinalKill(); }
		void Update(Game& game, float dt) override
		{
			(void)dt;
			if (game.UpdateFinalKill()) game.RequestFlow(GameFlowId::Win);
		}
	};

	// 戦闘中：自機が落ちたら負け、敵が全部落ちたら、最後の撃破を見せて勝ち
	class PlayingFlow : public GameFlowState
	{
	public:
		void Update(Game& game, float dt) override
		{
			game.TickMissionTime(dt);
			game.UpdateMissionArea(dt);   // 作戦空域：境目の警告と、外に出たときの数え下げ   // 時間は、この状態の間だけ進む（ポーズ・勝敗の後は止まる）
			if (g_pad[0]->IsTrigger(enButtonStart)) { game.RequestPause(); return; }
			if (!game.IsPlayerAlive())          game.RequestFlow(GameFlowId::Lose);
			else if (!game.IsAnyEnemyAlive() && !game.TutorialBlocksWin())   game.RequestFlow(GameFlowId::FinalKill);   // チュートリアルは、練習相手を出してから
			else if (game.LeftArea())           game.RequestFlow(GameFlowId::Lose);  // 作戦空域から出て、5 秒のうちに戻らなかった
			else if (game.TimeUp())             game.RequestFlow(GameFlowId::Lose);  // 時間切れ（作業表 No.17）
		}
	};

	// ポーズ：旗を立てて動く物を止め、音を絞り、メニューを出す。戻るときに全部元に戻す
	class PausedFlow : public GameFlowState
	{
	public:
		void Enter(Game& game) override
		{
			pauseflag::Set(true);
			SoundManager::Get().SetPaused(true);                 // ポーズ用の音・選択音・決定音以外を消す
			SoundManager::Get().PlaySE(snd::Id::SePause);        // ポーズ用の音
			game.OpenPauseMenu();
		}
		void Update(Game& game, float dt) override
		{
			(void)dt;
			if (g_pad[0]->IsTrigger(enButtonStart) || game.PauseResumeRequested()) game.RequestResume();
			else if (game.PauseHomeRequested()) game.GoHome();
			else if (game.PauseRetryRequested()) game.Retry();
		}
		void Exit(Game& game) override
		{
			game.ClosePauseMenu();
			pauseflag::Set(false);
			SoundManager::Get().SetPaused(false);
			SoundManager::Get().PlaySE(snd::Id::SePause);
		}
	};

	// 勝ち：最後の撃破はもう見せたので、すぐリザルトへ（リザルトには EndScene が結果を渡す）
	class WinFlow : public GameFlowState
	{
	public:
		void Update(Game& game, float dt) override
		{
			(void)dt;
			if (game.FlowTime() >= WIN_WAIT_TIME) game.EndScene();
		}
	};

	// 負け：自機が落ちたなら、落ちていくところを見せてからリザルトへ。空域から出た・時間切れなら、少し待ってから
	class LoseFlow : public GameFlowState
	{
	public:
		void Update(Game& game, float dt) override
		{
			(void)dt;
			const bool done = game.IsPlayerAlive() ? game.FlowTime() >= END_WAIT_TIME : game.UpdatePlayerFall();
			if (done) game.EndScene();
		}
	};

	// 状態の名前から、状態のクラスを作る（新しい流れは、ここに 1 行足す）
	std::unique_ptr<GameFlowState> MakeFlowState(GameFlowId id)
	{
		switch (id) {
		case GameFlowId::Briefing: return std::unique_ptr<GameFlowState>(new BriefingFlow());
		case GameFlowId::Playing:  return std::unique_ptr<GameFlowState>(new PlayingFlow());
		case GameFlowId::Paused:   return std::unique_ptr<GameFlowState>(new PausedFlow());
		case GameFlowId::Takeoff:   return std::unique_ptr<GameFlowState>(new TakeoffFlow());
		case GameFlowId::FinalKill: return std::unique_ptr<GameFlowState>(new FinalKillFlow());
		case GameFlowId::Win:      return std::unique_ptr<GameFlowState>(new WinFlow());
		case GameFlowId::Lose:     return std::unique_ptr<GameFlowState>(new LoseFlow());
		}
		return std::unique_ptr<GameFlowState>(new BriefingFlow());
	}
}

namespace {
	// 読み込みの重さを調べる道具：スコープを抜けるまでの時間を、Visual Studio の出力ウィンドウに出す（[Load] で検索）
	class PhaseTimer
	{
	public:
		explicit PhaseTimer(const char* name) : m_name(name), m_start(std::chrono::steady_clock::now()) {}
		~PhaseTimer()
		{
			const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - m_start).count();
			char buf[128];
			sprintf_s(buf, "[Load] %-18s %8.1f ms\n", m_name, ms);
			OutputDebugStringA(buf);
		}
	private:
		const char* m_name;
		std::chrono::steady_clock::time_point m_start;
	};

	// ミッション表の強さ -> AI の設定
	// 戦う高さ（作業表 No.41）：市街地戦は、ビルの間で戦えるように低く。それ以外は、これまでどおり
	struct AltitudeProfile { float cruise; float spawnClearance; bool low; };
	const AltitudeProfile NORMAL_ALTITUDE = { altitude::CRUISE, 2500.0f, false };
	const AltitudeProfile CITY_ALTITUDE = { 2700.0f, 700.0f, true };   // 12/15：町を 2 倍（いちばん高い 約 1,970 m）にしたので、出撃を 1,800 m から上げた
	// 12/14：ビルを 1.5 倍（いちばん高い 約 985 m）にしたので、出撃を 1500 m から上げた（ビルの上 700 m 以上）。AI は低空の設定
	AltitudeProfile s_altitude = NORMAL_ALTITUDE;                        // いまの出撃の設定（ロードの始めに決める）

	AIParams ToAIParams(EnemyLevel level)
	{
		switch (level) {
		case EnemyLevel::Easy: return AIParams::Easy();
		case EnemyLevel::Hard: return AIParams::Hard();
		default:               return AIParams::Normal();
		}
	}

	// 敵の編隊を出す（敵の側に、横に並べて、少しずらす）
	// 出撃の高さ：巡航高度か、まわりのいちばん高い地面より SPAWN_CLEARANCE 上の、高いほう（山の中に埋まらないように）
	float SafeSpawnAltitude(float x, float z)
	{
		const float SPAWN_CHECK_RADIUS = 5000.0f;   // この半径の中の、いちばん高い地面を見る
		const float ground = GroundField::Get().MaxHeightAround(x, z, SPAWN_CHECK_RADIUS);
		return (std::max)(s_altitude.cruise, ground + s_altitude.spawnClearance);   // 市街地戦は低く（作業表 No.41）
	}

	void SpawnEnemies(const MissionContent& c, std::vector<IGameObject*>& made, int extraFighters = 0)
	{
		// 敵は、自機から離れた「持ち場」に出て、そのまわりを巡回しながら探している（すぐには出会わない）。
		// 自機は、レーダー（View ボタンで 40 km）で方向を見て、現場まで飛んでいく
		const float AREA_DISTANCE = missionarea::Active() ? (std::min)(15000.0f, missionarea::Radius() * 0.6f) : 15000.0f;   // 作戦空域が小さい（市街地）なら、近くに   // 自機から持ち場までの、前（+Z）への距離
		const float AREA_SIDE_RANGE = missionarea::Active() ? (std::min)(5000.0f, missionarea::Radius() * 0.3f) : 5000.0f;  // 持ち場の、左右へのずれ（出撃ごとにランダム）
		const float SPACING = 300.0f;           // 横の間隔
		const float STAGGER = 300.0f;           // 1 機おきの、前後のずれ
		static std::mt19937 rng{ std::random_device{}() };
		const float areaX = std::uniform_real_distribution<float>(-AREA_SIDE_RANGE, AREA_SIDE_RANGE)(rng);
		const int count = c.enemyCount + extraFighters;
		for (int i = 0; i < count; i++) {
			auto* enemy = NewGO<Aircraft>(0, "enemy");
			const float x = areaX + (i - (count - 1) * 0.5f) * SPACING;
			const float z = AREA_DISTANCE + (i % 2) * STAGGER;
			// 難易度 EASY なら、敵の動き・攻撃を制限し、速さを落とす（作業表 No.31。味方はそのまま）
			AIParams params = ToAIParams(c.enemyLevel);
			if (s_altitude.low) params = AIParams::LowAltitude(params);
			if (GameSettings::Get().difficulty == GameSettings::DIFFICULTY_EASY) params = AIParams::EasyMode(params);
			enemy->Setup(ENEMY_PLANE_MODEL, Team::Enemy,
				Vector3(x, SafeSpawnAltitude(x, z), z), std::make_unique<AIPilot>(params));
			enemy->SetSpeedScale(params.speedScale);
			// 巡回の向き（横向き）で出る。持ち場のまわりを回りながら、自機が来るのを探す
			Quaternion patrolHeading;
			patrolHeading.SetRotationDeg(Vector3::AxisY, 90.0f);
			enemy->SetInitialRotation(patrolHeading);
			made.push_back(enemy);
		}
	}
	// 敵の艦隊を出す（作業表 No.42）。自機の前方の、まわりが海の場所を探して、縦に並べる（単縦陣）。
	// 海が見つからなければ（内陸）、船の代わりに戦闘機を出す数を返す
	int SpawnShips(const MissionContent& c, std::vector<IGameObject*>& made)
	{
		if (c.shipCount <= 0) return 0;
		const float SHIP_SPACING = shiphull::SPACING;   // 船の間隔（前後。ShipFleet.cpp の SPACING と同じ）
		const float WATER_CHECK = 1700.0f;      // 列の端の船から、これだけ先まで、全部海（高さ 0）の場所に出す（船の間隔を広げた分、減らした。3 隻のときの合計は、前と同じ 約 3700 m）
		const float DISTANCES[] = { 12000.0f, 9000.0f, 7000.0f, 18000.0f, 25000.0f, 35000.0f };   // 12 km を先に試す。作戦空域に入らなければ、近いほうも試す   // 自機からの距離（近い順に探す）
		const float ANGLES[] = { 0.0f, 30.0f, -30.0f, 60.0f, -60.0f, 90.0f, -90.0f, 135.0f, -135.0f, 180.0f };   // 前から順に探す（度）
		const float span = SHIP_SPACING * static_cast<float>(c.shipCount - 1) * 0.5f + WATER_CHECK;
		for (float dist : DISTANCES) {
			for (float deg : ANGLES) {
				const float rad = deg * 3.14159265f / 180.0f;
				const float x = std::sin(rad) * dist, z = std::cos(rad) * dist;
				if (GroundField::Get().MaxHeightAround(x, z, span) > 0.0f) continue;
				if (missionarea::Margin(x, z) < span + SHIP_AREA_MARGIN) continue;   // 作戦空域の外（または境目に近すぎる）   // 陸が近い
				const float sat = (GameSettings::Get().difficulty == GameSettings::DIFFICULTY_EASY) ? 14.0f : 9.0f;   // 対空ミサイルの間隔（EASY はゆっくり）
				// 単縦陣：番号 0 が先頭（いちばん前、+Z の側）。その後ろへ一列に並べて、全部 +Z を向かせる
				std::vector<Aircraft*> ships;
				for (int i = 0; i < c.shipCount; i++) {
					auto* ship = NewGO<Aircraft>(0, "enemy");
					const float off = ((c.shipCount - 1) * 0.5f - i) * SHIP_SPACING;
					ship->Setup("Assets/modelData/ship.tkm", Team::Enemy, Vector3(x, 0.0f, z + off), std::make_unique<IdlePilot>());
					ship->SetSurfaceShip(sat + static_cast<float>(i));   // 少しずつずらして、同時に撃たない
					made.push_back(ship);
					ships.push_back(ship);
				}
				fleet::Reset(ships, x, z);   // 艦隊にする（先頭の後ろを一列でついていき、ジグザグに走る。ShipFleet.h）
				return 0;
			}
		}
		return c.shipCount;   // 海が無い：その数だけ、戦闘機を足す
	}

	// 味方の編隊を出す（自機の左右に、交互に）
	void SpawnAllies(const MissionContent& c, std::vector<IGameObject*>& made)
	{
		const float FIRST_OFFSET = 250.0f;    // 自機の横の、最初の位置
		const float SPACING = 250.0f;         // 外側へ、1 組ごとに足す間隔
		for (int i = 0; i < c.allyCount; i++) {
			auto* ally = NewGO<Aircraft>(0, "ally");
			const float side = (i % 2 == 0) ? 1.0f : -1.0f;
			const float x = side * (FIRST_OFFSET + (i / 2) * SPACING);
			ally->Setup(ALLY_PLANE_MODEL, Team::Ally,
				Vector3(x, SafeSpawnAltitude(x, 0.0f), 0.0f), std::make_unique<AIPilot>(s_altitude.low ? AIParams::LowAltitude(ToAIParams(c.allyLevel)) : ToAIParams(c.allyLevel)));
			made.push_back(ally);
		}
	}
}

// ---- ロード ----
// ロード画面（GameLoop の Loading）の間、Start が 1 フレームに 1 段ずつ、必要なものを作る。
// Start が true を返すまで Update / Render は呼ばれないので、Game 自身は動かない。
// 作った機体やカメラは、ポーズ旗を立てて止めておく（Start でモデルは読み込まれるが、動き出さない）。
// 全部の Start が終わり（IsLoaded）、BeginBattle が呼ばれたら、旗を戻して動き出す。
bool Game::Start()
{
	if (m_loadStep < LOAD_STEPS) {
		RunLoadStep(m_loadStep);
		m_loadStep++;
		return false;
	}
	if (!m_loaded) {
		if (!AllLoadedObjectsStarted()) return false;   // 作ったものの Start が終わるのを待つ
		m_loaded = true;
		OutputDebugStringA("[Load] all objects ready\n");
	}
	if (!m_go) return false;                            // ロード画面が終わるのを待つ
	OnBattleStart();
	return true;
}

float Game::LoadProgress() const
{
	if (m_loaded) return 1.0f;
	return 0.9f * static_cast<float>(m_loadStep) / static_cast<float>(LOAD_STEPS);   // 最後の 1 割は、Start の完了待ち
}

void Game::RunLoadStep(int step)
{
	static const char* const NAMES[LOAD_STEPS] = {
		"world", "visual+hud", "particles", "missiles", "terrain", "player", "enemies", "allies", "camera", "wrecks" };   // 地形は機体より先（出撃の高さを、地面に合わせて決めるため）
	PhaseTimer timer(NAMES[step]);

	Sortie sortie;
	if (GameLoop* loop = GameLoop::Find()) sortie = loop->GetSortie();
	const MissionContent& content = missions::Content(sortie);   // 出撃で確定した内容
	m_isTutorial = missions::IsTutorial(sortie.category);
	m_useTakeoff = !m_isTutorial && GameSettings::Get().takeoffScene;   // OFF なら、今までどおり作戦の空中から始める
	s_altitude = (sortie.terrain == TerrainType::City) ? CITY_ALTITUDE : NORMAL_ALTITUDE;   // 市街地戦は低く飛ぶ
	m_timeLimit = content.timeLimit;

	switch (step) {
	case 0:   // 世界：ポーズ旗で止めて、光・雲・嵐を用意
		GameSettings::Get().Load();   // 操作の案内を出すか（前回の設定）
		pauseflag::Set(true);
		SceneLight::GetInstance().SetDirection(Vector3(1.0f, -0.5f, 1.0f));
		SceneLight::GetInstance().SetColor(Vector3(1.0f, 1.0f, 1.0f));
		SceneLight::GetInstance().SetAmbientLight(Vector3(0.3f, 0.3f, 0.3f));
		SceneLight::GetInstance().SetSpecPow(100.0f);
		{
			const unsigned sortieSeed = std::random_device{}();   // 出撃ごとに変わる種（雲の配置が毎回変わる）
			CloudField::Get().Clear();
			CloudField::Get().EnableCells(sortieSeed);   // マップ全体に、マスごとに決まった雲を置く（近づいたマスだけ作る）
		}
		StormField::Get().Generate(777, 4, 12000.0f);   // 嵐の場所（seed が同じなら、毎回同じ配置）
		{
			// 嵐の上に雨雲を置く（雨が降っている場所に、雲がある）
			unsigned seed = 100;
			for (const StormCell& c : StormField::Get().GetCells()) {
				CloudField::Get().AddStormCloud(Vector3(c.center.x, altitude::STORM_CLOUD, c.center.z), c.radius * 0.6f, 14, seed++);
			}
		}
		break;
	case 1:   // 空・雲・雨・雷・光・霧（雲のデータを作ったあとに作る）と、計器
		m_visual = NewGO<VisualManager>(0, "visual");
		m_loadObjects.push_back(m_visual);
		m_visual->RollGlobalStorm(std::random_device{}(), GLOBAL_STORM_CHANCE);   // 5% で全域ストーム
		m_hud.Init();
		if (s_altitude.low) m_hud.SetGroundWarning(450.0f, 220.0f);   // 市街地戦は低く飛ぶので、地面の警告も低く
		if (m_isTutorial) {
			m_tutorial.Init();
			m_hud.SetObjective(L"OBJECTIVE: FOLLOW THE TRAINING", L"目標：訓練の案内に従う", L"TRY EACH CONTROL, THEN FIGHT", L"操作を 1 つずつ試してから、戦う");
		}
		m_minimap.Init();
		m_controlGuide.Init();
		m_altimeter.Init();
		m_missionTimer.Init();
		if (m_useTakeoff) m_takeoff.Init();
		if (!m_isTutorial) m_radio.Init(content.allyCount > 0);   // 無線（味方がいれば、僚機の声も）
		break;
	case 2:
		m_particles.Init();
		break;
	case 3:   // ミサイルのモデルを先に作る（撃った瞬間に重くならないように）
		Missile::Prewarm(6);
		break;
	case 5:   // 自機
		{
			Aircraft* player = NewGO<Aircraft>(0, "player");
			player->Setup(ALLY_PLANE_MODEL, Team::Ally,
				Vector3(0.0f, SafeSpawnAltitude(0.0f, 0.0f), 0.0f), std::make_unique<PlayerPilot>());
			if (m_useTakeoff) player->UseGear();   // 基地から離陸する（場所は、戦闘が始まるときに TakeoffDirector が決める）
			m_player = player;
			m_loadObjects.push_back(player);
		}
		break;
	case 6:   // 敵と味方は、ミッションの内容どおりに出す
		SpawnEnemies(content, m_loadObjects, SpawnShips(content, m_loadObjects));   // 船（海が無い地形では、代わりに戦闘機を足す）
		break;
	case 7:
		SpawnAllies(content, m_loadObjects);
		break;
	case 4:   // 地形（モデルが大きいので、1 段まるごと使う）
		m_terrain.Init(sortie.terrain);
		SetupMissionArea();   // 地形の広さから、作戦空域を決める（敵・船を出すより前に）
		if (m_useTakeoff) m_base.InitForBattle(sortie.base);   // 基地（作戦から 150 km 離れた、別の場所。抽選で海・山・街）
		break;
	case 8:   // カメラ
		m_camera = NewGO<PlayerCamera>(1, "playerCamera");   // 機体より後に更新する番号
		m_camera->SetTarget(m_player);
		m_loadObjects.push_back(m_camera);
		m_eventCamera = NewGO<EventCamera>(1, "eventCamera");   // これも、機体・残骸より後に更新する
		m_loadObjects.push_back(m_eventCamera);
		break;
	case 9:   // 落ちた機体の残骸を、全部の機体のぶん作っておく（落ちた瞬間に重くならないように）
		{
			const int planes = m_isTutorial ? 2 : content.enemyCount + content.shipCount;   // 海が無いと、船の代わりに戦闘機が出る。訓練は、的と練習相手
			Wreck::Prewarm(Wreck::Look::Enemy, planes);
			Wreck::Prewarm(Wreck::Look::Ally, content.allyCount + 1);
			Wreck::Prewarm(Wreck::Look::Ship, content.shipCount);
		}
		break;
	}
}

bool Game::AllLoadedObjectsStarted() const
{
	for (const IGameObject* o : m_loadObjects) {
		if (!o->IsStart()) return false;
	}
	return true;
}

// 戦闘が始まる：流れを始め、音を鳴らし、ポーズ旗を戻す（ここから機体・カメラ・天候が動く）
void Game::OnBattleStart()
{
	m_flow.Start(*this, m_useTakeoff ? GameFlowId::Takeoff : GameFlowId::Briefing, &MakeFlowState);
	m_record.Reset();             // 時間と撃墜を 0 から数える
	Aircraft::ClearDowned();      // 前の戦闘の撃墜の記録が残っていたら捨てる
	SoundManager::Get().ResetState();
	FlightSound::Begin();   // BGM: calm while patrolling, battle when enemies are near (FlightSound)
	pauseflag::Set(false);
	if (m_useTakeoff) {           // 基地から出撃する。離陸して作戦の空へ移るまで、だれも戦わない
		combathold::Set(true);
		const Vector3 airStart(0.0f, SafeSpawnAltitude(0.0f, 0.0f), 0.0f);   // 演出なしのときと同じ、作戦の出撃の場所
		m_takeoff.Begin(m_player, &m_base, m_camera, m_eventCamera, &m_radio, airStart, m_quickStart);
	}

	// 敵の数を数えておく（ポーズの「作戦の状況」で、倒した数を出すため）
	m_enemyPlaneTotal = m_enemyShipTotal = 0;
	for (const Aircraft* a : Aircraft::GetAll()) {
		if (a->GetTeam() != Team::Enemy) continue;
		if (a->IsShip()) m_enemyShipTotal++; else m_enemyPlaneTotal++;
	}
}

void Game::Update()
{
	UpdateFlow();
	if (m_isTutorial && m_flow.CurrentId() == GameFlowId::Playing) m_tutorial.Update(m_player, g_gameTime->GetFrameDeltaTime());   // 操作の練習を進める（戦闘中だけ）
	for (const DownedRecord& d : Aircraft::TakeDowned()) {
		if (d.self == m_player)            m_playerWreck = d.wreck;   // カメラで追う残骸
		else if (d.team == Team::Enemy)    m_enemyWreck = d.wreck;
		if (TutorialBlocksWin()) continue;   // チュートリアルの的は数えない
		m_record.OnDowned(d, m_player);
		if (d.team == Team::Enemy) {
			const bool byPlayer = d.attacker != nullptr && d.attacker == m_player;
			m_hud.OnEnemyDowned(byPlayer);     // 中央に DESTROYED と残りの数
			m_radio.OnEnemyDowned(byPlayer);   // 無線：撃墜確認・残り 1 機
		}
	}   // 前のフレームに落ちた機体を、戦果に数える
	{ ProfScope ps(prof::Id::Particles); if (!pauseflag::IsPaused()) m_particles.Update(g_gameTime->GetFrameDeltaTime()); }
	if (!m_leaving) { ProfScope ps(prof::Id::Sound); UpdateSound(); }   // 終わり始めたら（Cleanup で止めた）ループの音を、作り直さない
	// 影の範囲をプレイヤーに追従させる
	if (m_player && Aircraft::Exists(m_player)) {
		RenderingEngine::GetInstance().SetShadowFocus(m_player->GetPosition());
		RenderingEngine::GetInstance().SetShadowArea(80.0f);   // 影を写す範囲：機体（19 m）のまわり 80 m（前は大きな機体に合わせて 2000）
	}


	//CreateImGui();
	
	ProfScope psTerrain(prof::Id::Terrain);   // ここから関数の終わりまで（地形の更新と墜落の判定）の時間を測る
	m_terrain.Update();
	if (InBase()) m_base.Update();
	m_terrain.CrashAircraft();   // 地面・海に触れた機体は、爆発して墜落（自機ならミッション失敗）
	if (m_player && Aircraft::Exists(m_player) && m_player->IsCrashed()) m_playerCrashed = true;   // リザルトの背景（墜落現場）に使う
}

void Game::CreateImGui()
{
	if (VisualManager* vm = VisualManager::Find()) {
		debugui::DrawLighting(vm->Light(), sceneLight);
		vm->DrawDebugUi();
	}
	debugui::DrawPostEffects(bloomSettings, dofSettings);
	debugui::DrawModelProfiles();
	debugui::DrawSoundStatus();
	debugui::DrawWeapon(m_player);

	if (m_flow.CurrentId() == GameFlowId::Win || m_flow.CurrentId() == GameFlowId::Lose) {
		ImGui::Begin("Result");
		ImGui::Text(m_flow.CurrentId() == GameFlowId::Win ? "MISSION COMPLETE" : "MISSION FAILED");
		ImGui::End();
	}
}

void Game::Render(RenderContext& rc)
{
	//カメラを渡さなければ g_camera3Dが使われる
	if (m_visual) m_visual->DrawSky(rc);
	m_terrain.SetLandVisible(!InBase());   // 基地にいる間は、作戦の陸を隠す（海は同じものを使う）
	m_terrain.Draw(rc);
	if (InBase()) m_base.Draw(rc);
	if (m_visual) m_visual->DrawClouds(rc);
	m_particles.Draw();   // 雲のあとに（どちらも半透明。粒は遠い順に自分で並べる）

	// 演出の間（離陸・最後の撃破・自機が落ちるところ）は、計器を全部隠す。nullptr を渡すと隠れる
	const GameFlowId flow = (m_flow.CurrentId() == GameFlowId::Paused) ? m_resumeFlow : m_flow.CurrentId();   // ポーズ中は、止めたときの流れで決める
	const bool scene = flow == GameFlowId::Takeoff || flow == GameFlowId::FinalKill || flow == GameFlowId::Win;
	Aircraft* const shown = scene ? nullptr : m_player;

	// HUD：全オブジェクトの更新（カメラ含む）が終わったあとなので、敵の画面上の位置がずれない
	{ ProfScope ps(prof::Id::Hud);
	m_hud.Update(shown, g_gameTime->GetFrameDeltaTime());
	m_hud.Draw(); }
	{ ProfScope ps(prof::Id::Minimap);
	m_minimap.Update(shown, g_gameTime->GetFrameDeltaTime());   // ミニマップ（レーダー）
	m_minimap.Draw(); }
	ProfScope psOther(prof::Id::OtherUI);   // ここから関数の終わりまで（操作説明・高度計・時計・無線・チュートリアル）の時間を測る
	m_controlGuide.Update(shown, g_gameTime->GetFrameDeltaTime());   // 操作ボタンの案内
	m_controlGuide.Draw();
	m_altimeter.Update(shown, g_gameTime->GetFrameDeltaTime());   // 高度計
	m_altimeter.Draw();
	m_missionTimer.Update(m_record.Time(), m_timeLimit, !scene && IsPlayerAlive() && !pauseflag::IsPaused(), g_gameTime->GetFrameDeltaTime());   // 経過時間
	m_missionTimer.Draw();
	const bool radioOn = (m_flow.CurrentId() == GameFlowId::Playing || (scene && !pauseflag::IsPaused()) || (m_flow.CurrentId() == GameFlowId::Lose && m_leftArea)) && !pauseflag::IsPaused();   // 空域から出て失敗したときは「作戦は失敗だ」を言い終えるまで   // 勝ったあとも「全機撃墜を確認」を言い終えるまで
	m_radio.Update(shown, m_timeLimit, m_record.Time(), radioOn, g_gameTime->GetFrameDeltaTime());   // 無線（演出の間は、頼まれたセリフだけ）
	m_radio.Draw();
	if (m_useTakeoff) m_takeoff.Draw(flow == GameFlowId::Takeoff, g_gameTime->GetFrameDeltaTime());   // 離陸の案内
	if (m_isTutorial) m_tutorial.Draw(!scene && IsPlayerAlive() && !pauseflag::IsPaused(), g_gameTime->GetFrameDeltaTime());   // チュートリアルの案内
}

// ---- 対戦の流れ：いまの状態に任せる ----
void Game::UpdateFlow()
{
	m_flow.Tick(g_gameTime->GetFrameDeltaTime());
	m_flow.Current()->Update(*this, g_gameTime->GetFrameDeltaTime());
	m_flow.Apply(*this, &MakeFlowState);   // 切り替えを頼まれていたら、次のフレームから新しい状態
}

// ---- 出撃の演出 ----
bool Game::UpdateTakeoff(float dt)
{
	m_takeoff.Update(dt);
	if (!m_takeoff.InBase()) m_base.Release();   // 作戦の空へ移った：基地のぶつかる形と区域は、もう要らない
	if (!m_takeoff.IsDone()) return false;
	combathold::Set(false);   // ここから、敵も味方も動き出す
	return true;
}

// ---- 最後の撃破 ----
void Game::BeginFinalKill()
{
	// 自機は自動操縦へ。演出の間に、傷・墜落・残ったミサイルで落ちないようにする
	m_player->SetPilot(std::make_unique<AutoPilot>());
	m_player->SetProtected(true);
	QueryGOs<Missile>("missile", [&](Missile* m) {
		if (m->GetTarget() == m_player) m->Decoy();
		return true;
	});
	combathold::Set(true);
	m_radio.Announce(RadioManager::Line::LastDown, true);

	// 最後の敵の残骸は、次のフレームに出てくる（機体が自分の Update で残骸に替わるため）。前に落ちた残骸と間違えないように、忘れておく
	for (const Aircraft* a : Aircraft::GetAll()) {
		if (a->GetTeam() == Team::Enemy) m_enemyWreck = nullptr;
	}
}

bool Game::UpdateFinalKill()
{
	if (m_flow.Time() > FINAL_MAX_TIME) return true;
	if (m_enemyWreck == nullptr) return false;
	if (!m_wreckCamera) {
		m_wreckCamera = true;
		m_enemyWreck->SetTimeLimit(FINAL_BLAST_TIME);
		m_camera->SetPaused(true);
		m_eventCamera->Chase(m_enemyWreck);
	}
	if (SkipPressed(m_flow.Time())) return true;
	return m_flow.Time() >= FINAL_MIN_TIME && m_enemyWreck->TimeSinceFate() >= FINAL_AFTER_TIME;
}

// ---- 自機が落ちたところ ----
bool Game::UpdatePlayerFall()
{
	if (m_flow.Time() > FALL_MAX_TIME) return true;
	if (m_playerWreck == nullptr) return false;
	if (!m_wreckCamera) {
		m_wreckCamera = true;
		m_camera->SetPaused(true);
		m_eventCamera->Chase(m_playerWreck);
	}
	// 高い空から落ちると 20 秒以上かかるので、地面の近くへカットを変えて、落ちる瞬間を見せる
	if (!m_wreckJumped && m_playerWreck->GetFate() == WreckFate::None && m_playerWreck->Age() > FALL_CUT_TIME) {
		m_wreckJumped = true;
		m_playerWreck->JumpNearGround();
		m_eventCamera->WatchGround(m_playerWreck);
	}
	if (SkipPressed(m_flow.Time())) return true;
	return m_playerWreck->TimeSinceFate() >= FALL_AFTER_TIME;
}

bool Game::IsPlayerAlive() const
{
	return m_player && Aircraft::Exists(m_player) && !m_player->IsDead();
}

void Game::OpenPauseMenu()
{
	if (m_pauseMenu) return;
	m_pauseMenu = NewGO<PauseMenu>(2, "pauseMenu");

	// 作戦の状況（ポーズ中は変わらないので、開くときにまとめて渡す）
	MissionStatus s;
	for (const Aircraft* a : Aircraft::GetAll()) {
		if (a->GetTeam() != Team::Enemy || a->IsDead()) continue;
		if (a->IsShip()) s.shipsLeft++; else s.planesLeft++;
	}
	// チュートリアルの練習相手のように、あとから出た敵もいるので、残りより少なくならないようにする
	s.planesTotal = (m_enemyPlaneTotal > s.planesLeft) ? m_enemyPlaneTotal : s.planesLeft;
	s.shipsTotal = (m_enemyShipTotal > s.shipsLeft) ? m_enemyShipTotal : s.shipsLeft;
	s.elapsed = m_record.Time();
	s.timeLimit = m_timeLimit;
	s.outside = m_areaOutside;
	m_pauseMenu->SetStatus(s);
}

void Game::ClosePauseMenu()
{
	if (m_pauseMenu) { DeleteGO(m_pauseMenu); m_pauseMenu = nullptr; }
}

bool Game::PauseResumeRequested() const
{
	return m_pauseMenu && m_pauseMenu->GetResult() == PauseMenu::Result::Resume;
}

bool Game::PauseHomeRequested() const
{
	return m_pauseMenu && m_pauseMenu->GetResult() == PauseMenu::Result::Home;
}

bool Game::PauseRetryRequested() const
{
	return m_pauseMenu && m_pauseMenu->GetResult() == PauseMenu::Result::Retry;
}

bool Game::IsAnyEnemyAlive() const
{
	for (const Aircraft* a : Aircraft::GetAll()) {
		if (a->GetTeam() == Team::Enemy && !a->IsDead()) return true;
	}
	return false;
}

// ---- 後片付け（リザルトへ行くときも、タイトルへ戻るときも同じ）----
void Game::Cleanup()
{
	m_cleaned = true;
	missionarea::Clear();   // 作戦空域を無くす（次の場面に残さない）
	combathold::Set(false);
	m_base.Release();
	Wreck::DeleteAll();
	m_enemyWreck = m_playerWreck = nullptr;
	if (m_eventCamera) { m_eventCamera->Stop(); DeleteGO(m_eventCamera); m_eventCamera = nullptr; }
	// 機体（一覧のコピーを回す。DeleteGO は印を付けるだけなので二重に呼んでも安全）
	const std::vector<Aircraft*> all = Aircraft::GetAll();
	for (Aircraft* a : all) DeleteGO(a);

	// ミサイル（待機中のものも含めて、全部消す）
	QueryGOs<Missile>("missile", [](Missile* m) {
		DeleteGO(m);
		return true;
	});

	pauseflag::Set(false);   // ポーズの旗が残らないように
	SoundManager::Get().SetPaused(false);
	ClosePauseMenu();
	if (m_camera) { DeleteGO(m_camera); m_camera = nullptr; }
	if (m_visual) { DeleteGO(m_visual); m_visual = nullptr; }
	m_player = nullptr;

	RenderingEngine::GetInstance().SetIcing(0.0f);   // 次の画面に氷を持ち越さない
	RenderingEngine::GetInstance().SetRain(0.0f);    // 雨も持ち越さない
	StormField::Get().Clear();                       // 嵐も持ち越さない（残すと、戦闘の外でも雨が降り、雷が鳴る）
	GlobalStorm::Get().Reset();
	SoundManager::Get().StopLoops();                 // 風・雨・エンジンの音を止める（BGM は Result が入れ替える）
}

// ---- リザルトへ（GameLoop に頼む）----
void Game::EndScene()
{
	if (m_leaving) return;
	m_leaving = true;
	const BattleResult result = MakeResult(m_flow.CurrentId() == GameFlowId::Win);   // 自機の耐久を読むので、Cleanup の前に
	Cleanup();
	if (GameLoop* loop = GameLoop::Find()) {
		loop->SetBattleResult(result);          // 結果を渡して、
		loop->RequestScene(SceneId::Result);    // リザルトを頼む。この Game を消すのは GameLoop
	}
}

// ---- 積み方（ブリーフィングで選んだ特別なミサイル）を自機に ----
void Game::ApplyLoadout()
{
	if (m_player == nullptr || !Aircraft::Exists(m_player)) return;
	const GameSettings& gs = GameSettings::Get();
	m_player->SetSpecialWeapon(static_cast<WeaponType>(gs.specialWeapon));
	m_player->SetUpgrades(gs.TurnMul(), gs.AccelMul(), gs.DamageMul());   // 機体の改造（作業表 No.48）
}

// ---- 結果をまとめる（勝ったときだけ、ベストタイムを出す）----
BattleResult Game::MakeResult(bool won)
{
	Sortie sortie;
	if (GameLoop* loop = GameLoop::Find()) sortie = loop->GetSortie();
	const MissionContent& content = missions::Content(sortie);   // 出撃で確定した内容

	const float hp = IsPlayerAlive() ? m_player->GetHP() : 0.0f;
	BattleResult r = m_record.Finish(won, hp, content);
	r.leftArea = m_leftArea;   // 失敗の理由（作戦空域を離脱した）
	// 負けた理由：空域 → 自機が落ちた（ぶつかったか、撃たれたか）→ 時間切れ の順に見る
	if (!won) {
		if (m_leftArea)            r.cause = LoseCause::LeftArea;
		else if (!IsPlayerAlive()) r.cause = m_playerCrashed ? LoseCause::Crashed : LoseCause::ShotDown;
		else                       r.cause = LoseCause::TimeUp;
		// 自機の最期（とちゅうでとばしたときは、どこへ落ちるはずだったか）
		if (m_playerWreck && !IsPlayerAlive()) {
			r.fate = m_playerWreck->PredictFate();
			r.fallPos = m_playerWreck->GetFocus();
		}
	}
	if (m_isTutorial) {
		r.enemyTotal = 1;   // 練習相手 1 機（ミサイルの的は数えない）
		return r;           // チュートリアルは、ベストタイムを残さない
	}
	// ベストタイムは HARD のときだけ残す（EASY は敵が遅く、記録の比べ方が変わるため。作業表 No.31）
	const bool easy = GameSettings::Get().difficulty == GameSettings::DIFFICULTY_EASY;
	// 改造に使うクレジット（作業表 No.48）：スコアと同じだけ貯まる（EASY は半分）
	GameSettings& gs = GameSettings::Get();
	gs.credits += easy ? r.score / 2 : r.score;
	gs.Save();
	if (won && !easy) r.newRecord = ClearRecords::Get().Submit(sortie.category, sortie.index, r.time);   // 速ければ保存
	r.hasBest = ClearRecords::Get().Find(sortie.category, sortie.index, r.best);
	return r;
}

// ---- ミッション選択へ（ポーズのメニューから。GameLoop に頼む）----
void Game::GoHome()
{
	if (m_leaving) return;
	m_leaving = true;
	Cleanup();
	if (GameLoop* loop = GameLoop::Find()) loop->RequestScene(SceneId::MissionSelect);   // ポーズの「戻る」は、ミッション選択へ（前に選んだミッションから）
}

// ---- 同じミッションをやり直す（ポーズのメニューから。GameLoop に頼む）----
void Game::Retry()
{
	if (m_leaving) return;
	m_leaving = true;
	Cleanup();
	if (GameLoop* loop = GameLoop::Find()) loop->RequestRetry();   // 読み込み直して、すぐ戦闘へ（使用料も、もう一度払う）
}

// ---- 音：聞く人の位置と、天候・エンジン・ロックの状態を SoundManager に渡す ----
void Game::UpdateSound()
{
	SoundManager& sm = SoundManager::Get();
	sm.SetListener(g_camera3D->GetPosition(), g_camera3D->GetTarget());
	const float wind01 = (std::min)(1.0f, WindField::Get().speed / 150.0f);   // 風の強さ 0～1（スライダーの最大 150 を 1 とする）
	VisualManager* vm = VisualManager::Find();
	sm.SetWeather(wind01, vm ? vm->Rain() : 0.0f);
	if (m_player && Aircraft::Exists(m_player) && !m_player->IsDead()) {
		const float speed01 = (m_player->GetSpeed() - 160.0f) / (640.0f - 160.0f);   // 160 m/s → 0、最高 640 m/s → 1   // 最低速度 200 → 0、最高速度 800 → 1
		sm.SetEngine(true, speed01);
		sm.SetLockState(m_player->GetWeapon().GetLockProgress(), m_player->GetWeapon().IsLocked());
		sm.SetIcingStage(m_player->GetWeather().Stage());
	}
	else {
		sm.SetEngine(false, 0.0f);
	}
	// situation sounds (BGM / airflow / sea / flameout / stall). Overrides the weather and engine values above
	FlightSound::Update(m_player, wind01, vm ? vm->Rain() : 0.0f, g_gameTime->GetFrameDeltaTime());
}

// ---- 作戦空域（ミッションの有効範囲）----
// 地形の真ん中を中心に、地形の広さの 80% を半径にする。海だけのマップは 20 km を元にする。
// 出撃位置（原点）が円の外や境目の近くになる地形（山は、出撃が南の端の海岸）では、同じ大きさのまま、円を原点のほうへ寄せる
void Game::SetupMissionArea()
{
	if (m_isTutorial) { missionarea::Clear(); return; }   // チュートリアルは範囲なし
	const bool sea = m_terrain.GetType() == TerrainType::Sea;
	Vector3 c = sea ? Vector3::Zero : m_terrain.LandCenter();
	const float half = sea ? SEA_HALF_SIZE : m_terrain.LandHalfSize();
	const float radius = half * AREA_RATIO;
	c.y = 0.0f;
	const float dist = c.Length();   // 原点（出撃位置）から真ん中まで
	if (dist > radius - AREA_SPAWN_MARGIN) c *= (radius - AREA_SPAWN_MARGIN) / dist;
	missionarea::Set(c.x, c.z, radius);
}

// 自機が作戦空域の境目に近い・外にいるかを見て、HUD と無線で知らせる。外に AREA_OUT_TIME 秒いたら失敗にする
void Game::UpdateMissionArea(float dt)
{
	if (m_areaWarnCooldown > 0.0f) m_areaWarnCooldown -= dt;
	if (!missionarea::Active() || !IsPlayerAlive()) { m_hud.SetAreaState(0, 0.0f); return; }
	const Vector3 p = m_player->GetPosition();
	const float margin = missionarea::Margin(p.x, p.z);

	if (margin < 0.0f) {
		// 外：出た瞬間に司令部が「戻れ」。数え下げが 0 になったら失敗
		if (!m_areaOutside) {
			m_areaOutside = true;
			m_areaOutTimer = AREA_OUT_TIME;
			m_radio.Announce(RadioManager::Line::AreaOut, true);
		}
		m_areaOutTimer -= dt;
		if (m_areaOutTimer <= 0.0f && !m_leftArea) {
			m_leftArea = true;
			m_radio.Announce(RadioManager::Line::AreaFail, true);
		}
		m_hud.SetAreaState(2, (std::max)(0.0f, m_areaOutTimer));
		return;
	}
	m_areaOutside = false;   // 戻った：次に出たときは、また 5 秒から
	if (margin < AREA_WARN_DISTANCE) {
		if (m_areaWarnCooldown <= 0.0f) {
			m_radio.Announce(RadioManager::Line::AreaWarn, false);
			m_areaWarnCooldown = AREA_WARN_COOLDOWN;
		}
		m_hud.SetAreaState(1, 0.0f);
	}
	else {
		m_hud.SetAreaState(0, 0.0f);
	}
}