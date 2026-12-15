#pragma once
#include "../../UI/SceneUI/VolumeUI/VolumeUI.h"
#include "../../UI/MenuRepeat.h"

/// <summary>
/// 音量を調整する画面（タイトルから X ボタンで来る）。
/// 上下：項目を選ぶ／左右：音量を変える（押しっぱなしで連続。離すと、その行の見本の音を、新しい音量で鳴らす）／B：保存してタイトルへ戻る。
/// BGM と環境音（風）は、鳴らしたまま調整できる。
/// </summary>
class VolumeTest : public IGameObject
{
public:
	/// <summary>この画面の UI を渡す（GameLoop の状態が、画面を作った直後に呼ぶ。nullptr で外す）。</summary>
	void SetUI(VolumeUI* ui) { m_ui = ui; }

	bool Start() override;
	void Update() override;

private:
	static const int ROWS = VolumeUI::ROWS;      // 全体 / BGM / 効果音 / 音声（無線）

	struct Row {
		float* value = nullptr;      // SoundManager が持っている音量（直接書き換える）
	};

	void Leave();
	void PlaySample(int row);                    // 行の見本の音を鳴らす（VolumeTest.cpp の SAMPLES の表）

	VolumeUI*     m_ui = nullptr;                // 見た目（GameLoop の状態が作って渡す）
	Row           m_rows[ROWS];
	int           m_selected = 0;      // VolumeUI::LANG_ROW なら言語の行
	float         m_repeat = 0.0f;               // 押しっぱなしの連続入力の待ち時間
	float         m_inputLock = 0.3f;            // 遷移直後の押しっぱなし対策
	bool          m_changing = false;            // 左右で音量を変えている最中か（離したら、見本を鳴らす）
	float         m_voiceWait = 0.0f;            // 前の声が鳴り終わるまでの秒（声は重ねない）
	MenuRepeat    m_nav;                         // 上下・言語の左右（長押しで送り続ける。ミッション選択と同じ）
};
