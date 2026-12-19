#pragma once

// The starting point of your game.
// This is a plain IGameObject running on K2EngineLow only.
// Right now it draws nothing, so you will just see the gray clear color.
// Add your own rendering (a triangle, a sprite, a model...) step by step.

#include "../../UI/Hud.h"
#include "../../Effect/ParticleSystem.h"
#include <vector>
#include "../../Core/StateMachine.h"
#include "../../Object/Terrain/Terrain.h"
#include "../../UI/Minimap/Minimap.h"
#include "../../UI/ControlGuide/ControlGuide.h"
#include "../../UI/Altimeter/Altimeter.h"
#include "../../UI/MissionTimer/MissionTimer.h"
#include "../../Mission/BattleRecord.h"
#include "../../Mission/Tutorial.h"
#include "../../UI/Radio/RadioManager.h"
#include "../../Object/Base/AirBase.h"
#include "TakeoffDirector.h"

class Aircraft;
class PlayerCamera;
class VisualManager;
class PauseMenu;
class EventCamera;
class Wreck;

/// 対戦の流れの名前（ステートパターンの「状態」の名前）
enum class GameFlowId
{
	Briefing,   // 開始直後。機体が登録されるのを待つ（判定しない）
	Takeoff,    // 出撃の演出。誘導路は自動、滑走路からはプレイヤーが操縦して離陸する
	FinalKill,  // 最後の敵が落ちていくのを、カメラで見せる。自機は自動操縦
	Playing,    // 戦闘中。勝敗を見張る。スタートボタンでポーズへ
	Paused,     // ポーズ中。機体・ミサイル・カメラ・天候が止まる。スタートボタンで戻る
	Win,        // 勝ち。少し待ってからリザルトへ
	Lose,       // 負け。少し待ってからリザルトへ
};

class Game;

/// 対戦の流れの状態。新しい流れ（ポーズなど）を足すときは、これを継承して MakeFlowState に足す。
class GameFlowState
{
public:
	virtual ~GameFlowState() {}
	virtual void Enter(Game& game) { (void)game; }
	virtual void Update(Game& game, float dt) = 0;
	virtual void Exit(Game& game) { (void)game; }
};

class Game : public IGameObject
{
public:
	Game() {}
	~Game() {}
	bool Start();   // ロード中は 1 フレームに 1 段ずつ用意して false を返す。用意が終わって BeginBattle が呼ばれたら true
	float LoadProgress() const;                // ロードの進み具合（0～1）
	bool IsLoaded() const { return m_loaded; } // 必要なものが全部できて、動き出すのを待っているか
	void BeginBattle() { m_go = true; }        // ロード画面が終わって、戦闘が始まる（ここから全部が動く）
	void Update();
	void CreateImGui();
	void UpdateFlow();   // 対戦の流れ（状態）を進める
	void UpdateSound();
	void EndScene();   // 残ったオブジェクトを消して、リザルトを GameLoop に頼む
	void GoHome();     // 残ったオブジェクトを消して、ミッション選択を GameLoop に頼む（ポーズのメニューから）
	/// <summary>この Game を消す直前に、必ず呼ぶ（GameLoop の場面の Exit）。戦闘をせずに消すときも、天候・カメラ・機体を残さない。片付け済みなら何もしない。</summary>
	void Discard() { m_leaving = true; if (!m_cleaned) Cleanup(); }
	void Retry();      // 残ったオブジェクトを消して、同じミッションのやり直しを GameLoop に頼む（ポーズのメニューから）

	// ---- 流れの状態（GameFlowState）が使う窓口 ----
	void RequestFlow(GameFlowId id) { m_flow.Request(id); }
	void RequestPause() { m_resumeFlow = m_flow.CurrentId(); m_flow.Request(GameFlowId::Paused); }   // 戻る先を覚えて、ポーズへ
	void RequestResume() { m_flow.Request(m_resumeFlow); }                                            // ポーズの前の流れへ戻る
	void SetQuickStart(bool quick) { m_quickStart = quick; }   // やり直し：地上の走りを省いて、滑走路の端から始める
	bool UpdateTakeoff(float dt);      // 離陸の演出を進める。終わったら true
	void BeginFinalKill();             // 自機を自動操縦にして守る
	bool UpdateFinalKill();            // 最後の敵の残骸をカメラで追う。見せ終わったら true
	bool UpdatePlayerFall();           // 自機の残骸をカメラで追う。見せ終わったら true
	float FlowTime() const { return m_flow.Time(); }
	bool IsPlayerAlive() const;
	void ApplyLoadout();             // ブリーフィングで選んだ特別なミサイルを、自機に積む（出撃の A を押したとき。作業表 No.47）      // 自機が生きているか
	bool IsAnyEnemyAlive() const;
	bool TutorialBlocksWin() const { return m_isTutorial && !m_tutorial.IsFinished(); }   // チュートリアルで、練習相手を出す前は、敵がいなくても勝ちにしない    // 敵が 1 機でも生きているか
	void UpdateMissionArea(float dt);   // 作戦空域：境目の警告・外に出たときの数え下げ（戦闘中の流れだけが呼ぶ）
	bool LeftArea() const { return m_leftArea; }   // 作戦空域から出て、時間内に戻らなかったか（失敗）
	void TickMissionTime(float dt) { m_record.Tick(dt); }
	bool TimeUp() const { return m_timeLimit > 0.0f && m_record.Time() >= m_timeLimit; }   // 制限時間を使い切ったか（作業表 No.17。0 になったら失敗）   // 戦闘の時間を進める（戦闘中の流れだけが呼ぶ）
	void OpenPauseMenu();            // ポーズのメニューを出す
	void ClosePauseMenu();           // ポーズのメニューを消す
	bool PauseResumeRequested() const;   // メニューで「戻る」が選ばれたか
	bool PauseHomeRequested() const;     // メニューで「ホームへ」が選ばれたか
	bool PauseRetryRequested() const;    // メニューで「やり直す」が選ばれたか

	void Render(RenderContext& rc);

private:
	static const int LOAD_STEPS = 10;   // ロードの段の数（Game.cpp の RunLoadStep）
	void RunLoadStep(int step);        // ロードの 1 段
	bool AllLoadedObjectsStarted() const;   // 作ったものが、全部 Start を終えたか
	void OnBattleStart();              // 戦闘が始まるとき（音・流れ・ポーズ旗を元に戻す）
	void Cleanup();   // 残ったオブジェクトを消す（EndScene と GoHome が使う）
	BattleResult MakeResult(bool won);   // 記録を結果にまとめ、勝ちならベストタイムを更新する（EndScene が、Cleanup の前に呼ぶ）

	Terrain m_terrain;           // 地面（海・山・市街地）
	VisualManager* m_visual = nullptr;   // 空・雲・雨・雷・光・霧（天候と見た目は、ここに任せた）
	Hud m_hud;                   // 計器（HUD）
	ParticleSystem m_particles;  // 煙・爆発・ミサイルの尾
	Altimeter m_altimeter;         // 高度計（右。横線の目盛りが流れる）
	MissionTimer m_missionTimer;   // 経過時間（上の中央）
	BattleRecord m_record;         // 戦闘の記録（時間・撃墜）。終わったら結果にまとめて、リザルトへ渡す
	ControlGuide m_controlGuide;   // 操作ボタンの案内（左上）
	Minimap m_minimap;
	RadioManager m_radio;          // 無線（司令部・僚機の声と字幕。作業表 No.35。チュートリアルでは使わない）
	Tutorial m_tutorial;           // チュートリアルの進め方（チュートリアルのときだけ動かす）
	void SetupMissionArea();      // 地形の広さから、作戦空域を決める（ロードの地形の段で 1 回）
	bool  m_leftArea = false;     // 作戦空域から出て、時間内に戻らなかった（失敗の理由）
	bool  m_playerCrashed = false;   // 自機が地面・海にぶつかって落ちた（撃たれて落ちたのと分ける。自機は落ちると消えるので、ぶつかった時に覚える）

	bool  m_areaOutside = false;  // いま作戦空域の外にいるか
	float m_areaOutTimer = 0.0f;  // 外にいられる残りの秒
	float m_areaWarnCooldown = 0.0f; // 境目の警告の無線を、また言えるまでの秒
	bool m_isTutorial = false;
	bool m_useTakeoff = false;   // 基地から離陸する演出を入れるか（訓練では入れない。設定の takeoffScene）
	bool InBase() const { return m_useTakeoff && m_takeoff.InBase(); }   // 自機が、まだ基地の世界にいるか
	int  m_enemyPlaneTotal = 0;    // 戦闘を始めたときの敵機の数（ポーズの「作戦の状況」に出す）
	int  m_enemyShipTotal = 0;     // 戦闘を始めたときの敵の船の数
	float m_timeLimit = 0.0f;     // 制限時間（秒。0 なら制限なし）    // いまの出撃がチュートリアルか           // ミニマップ（敵の位置・ロックオンの枠）

	

	Aircraft* m_player = nullptr;
	StateMachine<Game, GameFlowId, GameFlowState> m_flow;   // 対戦の流れ（Briefing → Playing → Win / Lose）
	PlayerCamera* m_camera = nullptr;
	EventCamera* m_eventCamera = nullptr;   // 演出のカメラ（離陸・最後の撃破・自機の墜落）
	AirBase m_base;                         // 味方の基地（訓練では使わない）
	TakeoffDirector m_takeoff;              // 離陸の演出の進行役
	GameFlowId m_resumeFlow = GameFlowId::Playing;   // ポーズから戻る流れ
	bool m_quickStart = false;
	Wreck* m_enemyWreck = nullptr;          // いちばん新しく落ちた敵の残骸
	Wreck* m_playerWreck = nullptr;         // 自機の残骸
	bool m_wreckCamera = false;             // 残骸を追うカメラに切り替えたか
	bool m_wreckJumped = false;             // 自機の残骸を、地面の近くへ移したか
	PauseMenu* m_pauseMenu = nullptr;   // ポーズ中だけある、メニュー
	int m_loadStep = 0;                 // 次に行うロードの段
	bool m_loaded = false;              // ロードが終わったか
	bool m_go = false;                  // 戦闘を始めてよいか（ロード画面が終わったら立つ）
	std::vector<IGameObject*> m_loadObjects;   // ロードで作ったもの（Start が終わるのを待つ）
	bool m_leaving = false;             // 次の画面を頼んだあとか（二重に頼まないため）
	bool m_cleaned = false;             // 後片付け（Cleanup）が済んだか
	// Game.h
	// BloomSettings bloomSettings;   ← これを消して、次に置き換える
	BloomSettings& bloomSettings = RenderingEngine::GetInstance().GetBloomSettings();
	SceneLight& sceneLight = SceneLight::GetInstance();
	DofSettings& dofSettings = RenderingEngine::GetInstance().GetDofSettings();
};
