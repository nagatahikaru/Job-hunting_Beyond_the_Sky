#pragma once
#include <vector>
#include "../UIManager.h"

class Aircraft;

/// <summary>
/// 操作ボタンの案内（画面の左上）。ボタンの名前と、その操作を、1 行ずつ出す。
/// 戦闘中は「基本の操作」（飛ぶ・撃つ・よける）だけを出す。全部の操作は、ポーズ画面の CONTROLS で見る。
/// 出すかどうかは、GameSettings の showControlGuide。戦闘中に十字キーの下（キーボードは 2）で切り替える。ポーズ画面の CONTROLS でも切り替えられる。
/// 自機が生きていて、ポーズ中でないときだけ出す（Hud と同じ判定）。
/// </summary>
/// <example>
/// // Game::Start で m_controlGuide.Init();
/// // Game::Render で m_controlGuide.Update(m_player, dt); m_controlGuide.Draw();
/// </example>
class ControlGuide
{
public:
	/// <summary>操作の 1 行（ボタンの名前、操作、戦闘中にも出す基本の操作か）。</summary>
	struct Row
	{
		const wchar_t* key;      // ボタンの名前（文字だけで出すとき）
		const wchar_t* action;   // 操作（英語）
		bool basic;              // 戦闘中にも出す、基本の操作か
		const wchar_t* jp;       // 日本語の短い説明（作業表 No.12）
		const char* icons;       // ボタンの絵（Assets/sprite/button の名前）。「+」= 同時に押す、「/」= どちらか（作業表 No.39）
	};

	/// <summary>
	/// 1 行ぶんのボタンを、絵（icons）と文字（key）の両方で作る（どちらを出すかは、呼ぶ側が GameSettings::showButtonIcons で決める）。
	/// 戦闘中の案内と、ポーズ画面の CONTROLS の両方で使う。
	/// </summary>
	/// <param name="x">左端。</param>
	/// <param name="y">行の高さの中心。</param>
	/// <param name="iconSize">絵 1 つの大きさ（ピクセル）。</param>
	/// <param name="textScale">文字の大きさ。</param>
	/// <param name="iconParts">絵と、絵の間の「+」「/」を、ここに足す。</param>
	/// <returns>文字のほう。</returns>
	static ui::UIText* BuildKey(ui::UIManager& ui, const Row& r, float x, float y, float iconSize, float textScale, const Vector4& color, std::vector<ui::UIElement*>& iconParts);

	/// <summary>全部の操作の行数（ポーズ画面の一覧が使う）。</summary>
	static int RowCount();
	/// <summary>i 番目の操作。</summary>
	static const Row& GetRow(int i);

	/// <summary>文字を作る。行の内容は、ControlGuide.cpp の表で決める。シーンの開始時に 1 回だけ呼ぶ。</summary>
	void Init();

	/// <summary>表示・非表示を更新する。毎フレーム 1 回。</summary>
	void Update(const Aircraft* p, float dt);

	/// <summary>描画を予約する。Update のあとに毎フレーム 1 回。</summary>
	void Draw() { m_ui.Draw(); }

private:
	ui::UIManager m_ui;
	std::vector<ui::UIElement*> m_items;   // 出したり隠したりする文字（操作の説明）
	std::vector<ui::UIElement*> m_keyTexts;   // ボタンの名前（文字だけのとき）
	std::vector<ui::UIElement*> m_keyIcons;   // ボタンの絵（絵で出すとき）
	std::vector<ui::UIText*> m_actTexts;   // 操作の説明の文字（言語を切り替えたら書き直す）
	std::vector<int> m_actRows;            // それぞれが、表の何行目か
	int m_lang = -1;                       // 説明を書いたときの言語
	float m_actIconX = 0.0f;               // 絵のときの、説明の左端（いちばん長い絵の並びのすぐ右）
	float m_actTextX = 0.0f;               // 文字だけのときの、説明の左端
	ui::UIText* m_hint = nullptr;          // 消しているときの「D-PAD DOWN：操作説明」
};
