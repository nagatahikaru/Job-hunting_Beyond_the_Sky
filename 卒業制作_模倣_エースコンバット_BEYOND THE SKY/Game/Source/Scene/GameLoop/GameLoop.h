#pragma once
#include <memory>
#include "../../Core/StateMachine.h"
#include "../../Mission/MissionTable.h"
#include "../../Mission/BattleRecord.h"

/// <summary>画面（シーン）の名前。ステートパターンの「状態の名前」。</summary>
enum class SceneId
{
	Title,           // タイトル
	MissionSelect,   // ミッション選択（タイトルの次）
	Loading,         // ロード（ブリーフィング。戦闘に必要なものを用意する。終わったら Hangar へ）
	Hangar,          // 整備場（特別な武器と改造を選ぶ。A で Battle、B で Loading へ戻る）
	Volume,   // 音量調整（タイトルから）
	Battle,   // 戦闘（Game。中に「対戦の流れ」のステートがある）
	Result,   // リザルト
	Transit,  // つなぎのロード（場面と場面のあいだに挟む。ボタンなしで、覚えた行き先へ自動で進む）
};

class GameLoop;
class Game;

/// <summary>
/// 画面ひとつぶんの状態。自機の PlayerState と同じ形（Enter / Update / Exit）。
/// 新しい画面を足すときは、これを継承して SceneId と MakeSceneState に足す（GameLoop.cpp）。
/// </summary>
class SceneState
{
public:
	virtual ~SceneState() {}
	virtual void Enter(GameLoop& loop) { (void)loop; }
	virtual void Update(GameLoop& loop, float dt) { (void)loop; (void)dt; }
	virtual void Exit(GameLoop& loop) { (void)loop; }
};

/// <summary>画面の名前から、状態のクラスを作る（新しい画面は、GameLoop.cpp のここに 1 行足す）。</summary>
std::unique_ptr<SceneState> MakeSceneState(SceneId id);

/// <summary>
/// ゲーム全体の流れ（画面の切り替え）を持つ。ステートパターンで、状態 = 画面。
/// 各画面（Title / VolumeTest / Game / Result）は、自分で次の画面を作らず、RequestScene で頼むだけ。
/// 画面を作る・消すのは、このクラスの状態（Enter / Exit）の役目。
///   ゲームの階層：GameLoop（画面） → Game（対戦の流れ） → Pilot（操縦） → 各マネージャー（音・見た目）
/// </summary>
/// <example>
/// GameLoop::Find()->RequestScene(SceneId::Result);   // 次のフレームの頭で、いまの画面を消して、リザルトを出す
/// </example>
class GameLoop : public IGameObject
{
public:
	/// <summary>いまのゲームループ。無ければ nullptr。</summary>
	static GameLoop* Find() { return Slot(); }

	GameLoop() { Slot() = this; }
	~GameLoop() { if (Slot() == this) Slot() = nullptr; }

	bool Start() override;
	void Update() override;

	/// <summary>次の画面を頼む（切り替えは、次の Apply で行われる）。</summary>
	/// <summary>場面の切り替えを頼む。つなぎを挟む組み合わせなら、先に Transit（つなぎのロード）へ行き、そこから id へ進む。</summary>
	void RequestScene(SceneId id);
	/// <summary>同じミッションをやり直す（ポーズから）。ブリーフィングと整備場を通らずに、読み込んだらすぐ戦闘へ。</summary>
	void RequestRetry() { m_quickRetry = true; RequestScene(SceneId::Loading); }
	/// <summary>やり直しの印を受け取る（受け取ったら消える）。ロードの場面が、入ったときに呼ぶ。</summary>
	bool TakeQuickRetry() { const bool r = m_quickRetry; m_quickRetry = false; return r; }
	/// <summary>つなぎのロードのあとに行く場面。</summary>
	SceneId TransitTarget() const { return m_transitTarget; }
	/// <summary>いまの画面。</summary>
	SceneId CurrentScene() const { return m_fsm.CurrentId(); }
	/// <summary>いまの画面にいる時間（秒）。</summary>
	float SceneTime() const { return m_fsm.Time(); }

	/// <summary>戦闘の結果（勝敗・時間・撃墜・スコア）を覚えておく（Game が書き、リザルトが読む）。</summary>
	void SetBattleResult(const BattleResult& result) { m_battleResult = result; }
	/// <summary>直前の戦闘の結果。</summary>
	const BattleResult& GetBattleResult() const { return m_battleResult; }
	/// <summary>直前の戦闘に勝ったか。</summary>
	bool BattleWon() const { return m_battleResult.won; }

	/// <summary>出撃の記録を覚えておく（ミッション選択が書き、戦闘の Game が読む）。</summary>
	void SetSortie(const Sortie& sortie) { m_sortie = sortie; }
	/// <summary>いまの出撃の記録（どのミッションに、どの地形で出るか）。</summary>
	const Sortie& GetSortie() const { return m_sortie; }

	/// <summary>ロードが終わった Game を、戦闘の画面に渡す（ロード画面が置いて、戦闘の画面が受け取る）。</summary>
	void SetLoadedGame(Game* game) { m_loadedGame = game; }
	/// <summary>渡された Game を受け取る（受け取ったら空になる。無ければ nullptr）。</summary>
	Game* TakeLoadedGame() { Game* g = m_loadedGame; m_loadedGame = nullptr; return g; }

private:
	static GameLoop*& Slot() { static GameLoop* p = nullptr; return p; }
	/// <summary>画面が変わったら、その画面の BGM に切り替える（どの画面でどの曲かは GameLoop.cpp の SceneBgm の表）。</summary>
	void UpdateSceneBgm();
	static bool NeedsTransit(SceneId from, SceneId to);   // その切り替えに、つなぎのロードを挟むか

	StateMachine<GameLoop, SceneId, SceneState> m_fsm;
	BattleResult m_battleResult;
	Sortie m_sortie;
	SceneId m_transitTarget = SceneId::Title;   // つなぎのロードのあとに行く場面
	bool m_quickRetry = false;                  // やり直し：ロードのあと、すぐ戦闘へ
	Game* m_loadedGame = nullptr;   // ロード済みで、戦闘の画面を待っている Game
	bool    m_bgmApplied = false;            // まだ 1 度も BGM を決めていなければ false
	SceneId m_bgmScene = SceneId::Title;     // 最後に BGM を決めた画面
};
