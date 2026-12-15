#pragma once
#include "../SceneUI.h"
#include "../../../Mission/BattleRecord.h"

/// <summary>
/// リザルト画面の UI。勝ちは明るい青み、負けは暗い赤みで、結果の文字がポンと出る。
/// その下に、戦果の行（時間・ベストタイム・撃墜・耐久）が上から順に出て、最後にスコアが数え上がる。
/// 行の中身は ResultUI.cpp の表で決める。
/// 撃たれて落ちた・時間切れで負けたときは、後ろに作戦報告書の紙を描く（ほかの結果は、後ろに 3D の場面がある。GameLoop の ResultScene）。
/// </summary>
class ResultUI : public SceneUI
{
public:
	/// <summary>戦闘の結果を渡す。Build の前に呼ぶ。</summary>
	void Setup(const BattleResult& result) { m_result = result; }

protected:
	void OnBuild() override;
	void OnUpdate(float dt) override;
	float FadeInTime() const override { return 0.8f; }

private:
	void AddRow(const wchar_t* label, const wchar_t* value, float y, float delay);   // 戦果の 1 行（左に名前、右に値）
	void BuildReport();   // 後ろの作戦報告書（撃墜・時間切れのとき）
	void BuildStamp();    // 報告書の判（戦果の枠より手前に、あとから押す）
	float m_shiftX = 0.0f;   // 戦果の枠と行を、横にずらす量（報告書のときは左へ寄せて、判の場所をあける）

	BattleResult m_result;
	ui::UIText* m_score = nullptr;   // スコアの数字（数え上げる）
	float m_time = 0.0f;             // 画面が出てからの秒
	float m_scoreStart = 0.0f;       // 数え上げを始める秒
};
