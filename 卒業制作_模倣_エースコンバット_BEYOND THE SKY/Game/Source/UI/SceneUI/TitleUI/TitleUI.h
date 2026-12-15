#pragma once
#include "../SceneUI.h"

/// <summary>タイトル画面の UI（黒帯・題字・点滅する案内）。題字は 1 文字ずつ詰まり、光が走る。動きの内容はここにまとめてある。</summary>
class TitleUI : public SceneUI
{
protected:
	void OnBuild() override;
	void OnUpdate(float dt) override;
	float FadeInTime() const override { return 0.8f; }

private:
	/// <summary>きっかけの 1 行：time 秒になったら、action を 1 回呼ぶ。</summary>
	struct Cue
	{
		float time;
		void (TitleUI::*action)();
	};
	static const Cue CUES[];       // 時刻の早い順に並べる
	static const int CUE_COUNT;

	void BuildTitle();             // 題字（1 文字 = 1 つの UIText）
	void StartShine();             // 光の線を走らせる
	void EndShine();
	void StartFlash();             // 画面を一瞬光らせる
	void EndFlash();

	ui::UIRect* m_shine = nullptr;
	ui::UIRect* m_flash = nullptr;
	float m_time = 0.0f;           // 画面が出てからの秒
	int m_nextCue = 0;             // 次に呼ぶ、きっかけの番号
};
