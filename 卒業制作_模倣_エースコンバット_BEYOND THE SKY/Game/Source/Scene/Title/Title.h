#pragma once

class SceneUI;
class TitleBackground;

/// <summary>タイトル画面。入力と次の画面への流れだけを持つ。見た目は TitleUI が持つ。</summary>
class Title : public IGameObject
{
public:
	bool Start() override;
	void Update() override;

	/// <summary>この画面の UI を渡す。GameLoop の状態が、画面を作った直後に呼ぶ。nullptr で外す。</summary>
	void SetUI(SceneUI* ui) { m_ui = ui; }
	/// <summary>後ろの空（飛び去る演出をさせる）を渡す。GameLoop の状態が、画面を作った直後に呼ぶ。</summary>
	void SetBackground(TitleBackground* background) { m_background = background; }

private:
	SceneUI* m_ui = nullptr;
	TitleBackground* m_background = nullptr;   // 後ろの空（無ければ、飛び去る演出なしで暗くするだけ）
	bool  m_fading = false;              // 飛び去る演出のあと、暗くしはじめたか
	float m_inputLock = 0.3f;            // 遷移直後のボタン押しっぱなしで、すぐ次へ進まないための待ち
	bool  m_leaving = false;             // 次の画面へ移る演出中
	bool  m_toVolume = false;            // 移る先が音量調整か（false ならゲーム）
	float m_leaveTimer = 0.0f;
};
