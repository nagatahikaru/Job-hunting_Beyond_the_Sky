#pragma once
#include "../../UI/SceneUI/MissionSelectUI/MissionSelectUI.h"
#include "../../Core/StateMachine.h"
#include "../../Mission/MissionTable.h"
#include "../GameLoop/GameLoop.h"

class MissionSelect;
class StagePreview;

/// 選択画面の中の状態の名前（ステートパターン）
enum class SelectStepId
{
	Browse,    // ミッションを見て選ぶ
	Leaving,   // 暗くなって、次の画面へ
};

/// 選択画面の状態。GameLoop の SceneState と同じ形（Enter / Update / Exit）。
class SelectState
{
public:
	virtual ~SelectState() {}
	virtual void Enter(MissionSelect& select) { (void)select; }
	virtual void Update(MissionSelect& select, float dt) = 0;
	virtual void Exit(MissionSelect& select) { (void)select; }
};

/// <summary>
/// ミッション選択画面。タイトルの次に出る。
///   左右：種類（固定・ランダム・チュートリアル）  上下：ミッション（長押しで送り続ける）  X：難易度  A：出撃  B：タイトルへ
/// 選んだ結果は Sortie（出撃の記録）にして GameLoop に渡す。戦闘の画面は、それを読んで地形と敵を決める。
/// 次の画面は GameLoop に頼むだけ（作る・消すのは GameLoop）。
/// </summary>
class MissionSelect : public IGameObject
{
public:
	/// <summary>この画面の UI を渡す（GameLoop の状態が、画面を作った直後に呼ぶ。nullptr で外す）。</summary>
	void SetUI(MissionSelectUI* ui) { m_ui = ui; }
	/// <summary>後ろのステージの空撮を渡す（選んでいる地形を見せてもらう。nullptr で外す）。</summary>
	void SetPreview(StagePreview* preview) { m_preview = preview; }

	bool Start() override;
	void Update() override;

	// ---- 状態（SelectState）が使う窓口 ----
	void RequestStep(SelectStepId id) { m_fsm.Request(id); }
	float StepTime() const { return m_fsm.Time(); }
	bool InputReady() const { return m_inputLock <= 0.0f; }
	void MoveCategory(int dir);      // 種類を切り替える
	void MoveSelection(int dir);     // ミッションを上下に動かす
	void ToggleDifficulty();         // 難易度を EASY ⇔ HARD に切り替える（X。設定に保存する）
	void ToggleTakeoff();            // 出撃の演出を ON ⇔ OFF に切り替える（Y。設定に保存する）
	void Depart();                   // 出撃を決める（Sortie を GameLoop に渡して、戦闘へ）
	void BackToTitle();              // タイトルへ戻る
	void FadeOut(float seconds);
	void GoNext();                   // 次の画面を GameLoop に頼む

private:
	static const int ROWS = MissionSelectUI::ROWS;   // 一度に見える行数

	void BeginLeave(SceneId destination);
	void RefreshView();              // 選択が変わったとき、スクロールを直して、UI に見た目を合わせてもらう

	MissionSelectUI* m_ui = nullptr;   // 見た目（GameLoop の状態が作って渡す）
	StagePreview* m_preview = nullptr; // 後ろのステージの空撮（GameLoop の状態が作って渡す）
	StateMachine<MissionSelect, SelectStepId, SelectState> m_fsm;

	MissionCategory m_category = MissionCategory::FixedTerrain;
	int m_index[3] = { 0, 0, 0 };    // 種類ごとの、選んでいる番号（固定・ランダム・チュートリアル）
	int m_top = 0;                   // 見えている先頭の番号（スクロール）
	SceneId m_destination = SceneId::Battle;
	float m_inputLock = 0.3f;
};
