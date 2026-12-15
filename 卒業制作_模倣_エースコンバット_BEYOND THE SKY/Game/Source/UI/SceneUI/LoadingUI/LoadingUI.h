#pragma once
#include "../SceneUI.h"
#include "../../../Mission/MissionTable.h"

/// <summary>
/// ロード画面の UI（ブリーフィング）。ミッション名・目的（勝ちの条件）・失敗の条件・地形と味方の数・進み具合の棒。
/// 試遊のアンケートで「ルールが分かりにくい」が一番低かったので、出撃前に「何をすれば勝ちか／負けか」をここで見せる。
/// 読み終わる前に始まらないよう、ロードが終わったら「A：次へ」を出して、A を押すまで待つ。A のあとは整備場（HangarUI）で、特別な武器と改造を選ぶ。
/// 戦闘に必要なもの（地形・機体・天候など）を用意するのは Game。この UI は進み具合を受け取って見せるだけ。
/// 流れは GameLoop の LoadingScene が見る：SetProgress → IsReady → ShowSortiePrompt → （A）→ Finish → IsFinished。
/// </summary>
class LoadingUI : public SceneUI
{
public:
	/// <summary>出撃するミッションを渡す（名前と地形を見せる）。Build の前に呼ぶ。</summary>
	void Setup(const Sortie& sortie) { m_sortie = sortie; }
	/// <summary>進み具合（0〜1）を受け取る。</summary>
	void SetProgress(float progress) { m_target = progress; }
	/// <summary>見せ終わってよいか（最低限の時間が過ぎて、棒も最後まで進んだ）。</summary>
	bool IsReady() const { return m_time >= MIN_TIME && m_shown >= 0.999f; }
	/// <summary>ロードが終わった：NOW LOADING を「A：次へ」に変える（何度呼んでもよい）。</summary>
	void ShowSortiePrompt();
	/// <summary>暗くしはじめる。</summary>
	void Finish();
	/// <summary>暗くなりきったか。</summary>
	bool IsFinished() const { return m_finishing && m_finishTimer >= FADE_OUT_TIME; }

protected:
	void OnBuild() override;
	void OnUpdate(float dt) override;
	float FadeInTime() const override { return 0.4f; }

private:
	static constexpr float MIN_TIME = 1.5f;        // 一瞬で A が効かないように、最低限出しておく時間（秒）
	static constexpr float FADE_OUT_TIME = 0.4f;   // 終わるときに暗くなる時間（秒）
	static constexpr float BAR_W = 800.0f;
	static constexpr float BAR_H = 18.0f;
	static constexpr float BAR_Y = -320.0f;        // 上にブリーフィングを置いたので、棒は下へ
	static constexpr float STATUS_Y = -120.0f;     // NOW LOADING / A：次へ の高さ（ブリーフィングの帯の下）

	Sortie m_sortie;
	ui::UIRect* m_fill = nullptr;
	ui::UIText* m_percent = nullptr;
	ui::UIText* m_status = nullptr;   // NOW LOADING → A：次へ
	bool  m_prompt = false;           // A：次へ を出したか
	float m_target = 0.0f;       // 受け取った進み具合
	float m_shown = 0.0f;        // 棒に見せている進み具合（目標へなめらかに近づく）
	float m_time = 0.0f;
	bool  m_finishing = false;
	float m_finishTimer = 0.0f;
};
