#pragma once
#include "../SceneUI.h"
#include "../../../Mission/MissionTable.h"

/// <summary>
/// ミッション選択画面の UI（見出し・一覧・カーソル・右の詳しい内容）。
/// 何を選んでいるかは画面（MissionSelect）が持ち、見た目だけをここで合わせる：Refresh を呼ぶ。
/// </summary>
class MissionSelectUI : public SceneUI
{
public:
	static const int ROWS = 6;       // 一度に見える行数

	/// <summary>選択に合わせて、文字・カーソル・詳しい内容を合わせる。選択が変わるたびに呼ぶ。</summary>
	/// <param name="category">いまの種類。</param>
	/// <param name="top">一覧の先頭に見えている番号（スクロール）。</param>
	/// <param name="selected">選んでいる番号。</param>
	void Refresh(MissionCategory category, int top, int selected);
	/// <summary>難易度の表示を合わせる（右の詳細の下。EASY は緑、HARD は橙）。</summary>
	void ShowDifficulty(bool easy);
	/// <summary>出撃の演出の ON・OFF を出す（Y で切り替え）。</summary>
	void ShowTakeoff(bool on);
	/// <summary>後ろのステージに掛ける黒い幕の濃さ（0〜1）。ステージを入れ替えるときに暗くする（StagePreview::BackFade）。</summary>
	void SetBackFade(float amount) { if (m_backFade) m_backFade->color.w = amount; }

protected:
	void OnBuild() override;
	void OnUpdate(float dt) override;

private:
	static float RowY(int row) { return 190.0f - row * 100.0f; }

	float m_time = 0.0f;
	ui::UIRect* m_cursor = nullptr;
	ui::UIRect* m_mark = nullptr;     // 選んでいる行の左の、ひし形の印
	ui::UIRect* m_tabLine = nullptr;
	ui::UIRect* m_backFade = nullptr;   // 後ろのステージに掛ける黒い幕（一覧や文字より後ろ）
	static const int TABS = 3;       // 種類の見出しの数（固定・ランダム・チュートリアル）
	ui::UIText* m_tab[TABS] = {};
	ui::UIText* m_row[ROWS] = {};
	ui::UIText* m_count = nullptr;
	ui::UIText* m_name = nullptr;
	ui::UIText* m_brief = nullptr;
	ui::UIText* m_briefJp = nullptr;            // 説明の 2 行目（今は使わない。いまの言語の 1 行だけを m_brief に出す）
	static constexpr float BRIEF_JP_SCALE = 0.65f;
	/// <summary>説明を、いまの言語で 1 行だけ出す（作業表 No.23。前は英語の下に日本語を並べていた）。</summary>
	void ShowBrief(const wchar_t* en, const wchar_t* ja);
	static const int INFO_ROWS = 5;  // 右の詳細の行数（地形・敵・味方・目的・ベストタイム）
	ui::UIText* m_info[INFO_ROWS] = {};
	ui::UIText* m_difficulty = nullptr;          // 「DIFFICULTY : EASY」（X で切り替え）
	ui::UIText* m_takeoff = nullptr;             // 「出撃の演出：ON」（Y で切り替え）
};
