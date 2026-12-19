#pragma once
#include "../UIManager.h"

/// <summary>
/// 離陸の案内（画面の下の中央）。いまやる操作と、速さの棒（右端 = 浮ける速さ）、高さを出す。
/// 何を出すかは TakeoffDirector が決める。ここは見せるだけ。
/// </summary>
class TakeoffUI
{
public:
	enum class Guide { None, Skip, Accelerate, Rotate, Climb };

	void Init();
	/// <param name="guide">いまの案内（None なら全部隠す）。</param>
	/// <param name="speed">速さ（m/s）。</param>
	/// <param name="rate">棒の伸び（0〜1。1 = 浮ける速さ、または目標の高さ）。</param>
	/// <param name="height">滑走路からの高さ（m）。</param>
	void Update(Guide guide, float speed, float rate, float height, float dt);
	void Draw() { m_ui.Draw(); }
	/// <summary>画面全体の黒い幕の濃さ（0〜1）。基地から作戦の空へ移るときに暗くする。</summary>
	void SetCurtain(float alpha) { if (m_curtain) m_curtain->color.w = alpha; }

private:
	ui::UIManager m_ui;
	ui::UIRect* m_panel = nullptr;
	ui::UIText* m_text = nullptr;
	ui::UIText* m_value = nullptr;
	ui::UIRect* m_barBack = nullptr;
	ui::UIRect* m_barFill = nullptr;
	ui::UIText* m_skip = nullptr;
	ui::UIRect* m_curtain = nullptr;
	bool  m_keyboard = false;       // コントローラーが無い（キーの名前で案内する）
	float m_padCheck = 0.0f;
};
