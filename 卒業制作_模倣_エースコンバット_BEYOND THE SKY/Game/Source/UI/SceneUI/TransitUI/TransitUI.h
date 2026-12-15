#pragma once
#include "../SceneUI.h"

/// <summary>
/// 場面と場面のあいだに挟む、つなぎのロード画面の UI。ボタンは使わず、自動で次へ進む。
///   ・暗い画面に「NOW LOADING」（点滅）と、左から伸びる細い棒を出す。
///   ・最低 MIN_TIME だけ出して、棒が伸びきったら暗くする。暗くなりきったら IsFinished が true になる。
/// 次の場面の重い読み込み（ミッション選択の地形など）は、次の場面が黒から明るくなる間に隠れる。
/// 作る・消すのは GameLoop の TransitScene（行き先は GameLoop が覚えている）。
/// </summary>
class TransitUI : public SceneUI
{
public:
	/// <summary>暗くなりきって、次の場面へ切り替えてよいか。</summary>
	bool IsFinished() const { return m_finishing && m_finishTimer >= FADE_OUT_TIME; }

protected:
	void OnBuild() override;
	void OnUpdate(float dt) override;
	float FadeInTime() const override { return 0.2f; }

private:
	static constexpr float MIN_TIME = 0.8f;        // 最低限出しておく時間（秒）
	static constexpr float FADE_OUT_TIME = 0.3f;   // 終わるときに暗くなる時間（秒）

	ui::UIRect* m_fill = nullptr;   // 伸びる棒
	float m_time = 0.0f;
	bool  m_finishing = false;
	float m_finishTimer = 0.0f;
};
