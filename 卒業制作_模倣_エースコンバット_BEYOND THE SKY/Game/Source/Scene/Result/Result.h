#pragma once

class SceneUI;

/// <summary>リザルト画面。入力とミッション選択へ戻る流れだけを持つ。見た目は ResultUI が持つ。</summary>
class Result : public IGameObject
{
public:
	/// <summary>勝ったかどうかを渡す。NewGO の直後（Start が走る前）に呼ぶ。</summary>
	void Setup(bool isWin) { m_isWin = isWin; }
	/// <summary>この画面の UI を渡す。GameLoop の状態が、画面を作った直後に呼ぶ。nullptr で外す。</summary>
	void SetUI(SceneUI* ui) { m_ui = ui; }

	bool Start() override;
	void Update() override;

private:
	SceneUI* m_ui = nullptr;
	bool  m_isWin = false;
	float m_inputLock = 0.5f;
	bool  m_leaving = false;
	float m_leaveTimer = 0.0f;
};
