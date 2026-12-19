#pragma once
#include "../SceneUI.h"

/// <summary>
/// 音量調整画面の UI（4 項目の名前・棒・数字と、選んでいる項目のカーソル）。
/// 音量そのものは画面（VolumeTest）が持ち、見た目だけをここで合わせる：Refresh を毎フレーム呼ぶ。
/// </summary>
class VolumeUI : public SceneUI
{
public:
	static const int ROWS = 4;       // 全体 / BGM / 効果音 / 音声（無線）
	static const int LANG_ROW = ROWS;   // 音量の下の、言語の行の番号（作業表 No.23）
	static const int TAKEOFF_ROW = ROWS + 1;   // 出撃の演出の ON・OFF の行
	static const int RESET_ROW = ROWS + 2;   // いちばん下の「初期の音量に戻す」の行
	static const int ALL_ROWS = ROWS + 3;

	/// <summary>選んでいる項目と、各項目の音量（0〜1）に、見た目を合わせる。</summary>
	/// <param name="selected">選んでいる項目の番号（LANG_ROW なら言語の行）。</param>
	/// <param name="values">各項目の音量。ROWS 個。</param>
	void Refresh(int selected, const float* values);

protected:
	void OnBuild() override;
	void OnUpdate(float dt) override;
	float FadeInTime() const override { return 0.4f; }

private:
	struct Row {
		ui::UIText* name = nullptr;
		ui::UIText* number = nullptr;
		ui::UIRect* barBack = nullptr;
		ui::UIRect* barFill = nullptr;
		float       y = 0.0f;
	};

	Row  m_rows[ROWS];
	ui::UIText* m_langName = nullptr;    // 言語の行の名前
	ui::UIText* m_langValue = nullptr;   // いまの言語（< 日本語 >）
	ui::UIText* m_takeoffName = nullptr;    // 出撃の演出の行の名前
	ui::UIText* m_takeoffValue = nullptr;   // < ON > / < OFF >
	float m_takeoffY = 0.0f;
	ui::UIText* m_title = nullptr;       // 題字。言語を切り替えたら書き直す
	ui::UIText* m_help = nullptr;        // 下の操作の案内
	ui::UIText* m_reset = nullptr;       // 初期の音量に戻す
	float m_resetY = 0.0f;
	float m_langY = 0.0f;
	ui::UIRect* m_cursor = nullptr;   // 選んでいる項目の背景（項目の間をすべって動く）
	float m_time = 0.0f;
};
