#pragma once
#include "../UIManager.h"

/// <summary>
/// 戦闘の経過時間（画面の上の中央。「TIME 01:23.45」）。時間を数えるのは BattleRecord で、ここは見せるだけ。
/// ポーズ中と、自機が落ちたあとは隠す（出すかどうかは Game が決めて渡す）。
/// </summary>
/// <example>
/// // Game の読み込みで m_missionTimer.Init();
/// // Game::Render で m_missionTimer.Update(m_record.Time(), show, dt); m_missionTimer.Draw();
/// </example>
class MissionTimer
{
public:
	/// <summary>文字を作る。シーンの開始時に 1 回だけ呼ぶ。</summary>
	void Init();

	/// <summary>時間の文字を更新する。毎フレーム 1 回。</summary>
	/// <param name="sec">戦闘の経過時間（秒）。</param>
	/// <param name="limit">制限時間（秒）。0 なら経過時間「TIME」、0 より大きければ残り時間「TIME LEFT」を出す（作業表 No.17）。</param>
	/// <param name="visible">出すか。</param>
	/// <param name="dt">経過秒。</param>
	void Update(float sec, float limit, bool visible, float dt);

	/// <summary>描画を予約する。Update のあとに毎フレーム 1 回。</summary>
	void Draw() { m_ui.Draw(); }

private:
	ui::UIManager m_ui;
	ui::UIText* m_label = nullptr;   // 「TIME」
	ui::UIText* m_value = nullptr;   // 「01:23.45」
	float m_time = 0.0f;             // 残りが少ないときの点滅に使う
};
