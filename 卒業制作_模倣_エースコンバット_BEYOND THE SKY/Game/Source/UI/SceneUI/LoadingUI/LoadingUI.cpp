#include "stdafx.h"
#include "LoadingUI.h"
#include <cwchar>
#include "../../Tips/Tips.h"
#include "../../../Object/GameSettings.h"
#include "../../Lang.h"

using ui::Ease;

void LoadingUI::OnBuild()
{
	m_ui.AddScreen({ 0.02f, 0.04f, 0.10f, 1.0f });   // 後ろの 3D が見えないように、不透明にする

	const Vector4 white(1.0f, 1.0f, 1.0f, 1.0f);
	const Vector4 pale(0.85f, 0.92f, 1.0f, 1.0f);
	const Vector4 gold(1.0f, 0.85f, 0.35f, 1.0f);    // 目的（勝ちの条件）の見出し
	const Vector4 red(1.0f, 0.45f, 0.4f, 1.0f);      // 失敗の条件の見出し

	// 出撃するミッションの名前・説明・地形と味方の数
	const MissionContent& c = missions::Content(m_sortie);   // 出撃で確定した内容（ランダムの種類でも、ここでは決まっている）
	ui::AddLabel(m_ui, missions::Name(c), 0.0f, 380.0f, 1.5f, white, true)->SetShadow(true, 2.0f, { 0.0f, 0.0f, 0.0f, 0.8f });
	// 説明は、いまの言語の 1 行だけ（作業表 No.23。前は英語の下に日本語を並べていた）
	ui::AddLabel(m_ui, lang::T(c.brief, c.briefJp ? c.briefJp : c.brief), 0.0f, 310.0f, 0.8f, pale, true);
	wchar_t buf[128];
	swprintf_s(buf, lang::T(L"TERRAIN : %ls     WINGMEN : %d     DIFFICULTY : %ls", L"地形：%ls　　僚機：%d 機　　難易度：%ls"),
		missions::TerrainName(m_sortie.terrain), c.allyCount, GameSettings::Get().DifficultyName());
	ui::AddLabel(m_ui, buf, 0.0f, 255.0f, 0.75f, pale, true);

	// 目的と、失敗の条件（Game の PlayingFlow の判定と同じ内容）。帯（幅 1300）からはみ出す長い文は、小さくして描く（作業表 No.28）
	// どちらも、見出しの下に、いまの言語の 1 行を出す
	const float BAND_TEXT_MAX = 1240.0f;
	m_ui.AddRect(0.0f, 95.0f, 1300.0f, 250.0f, { 0.08f, 0.12f, 0.22f, 0.9f });   // 読みやすいように、後ろに帯を敷く
	ui::AddLabel(m_ui, lang::T(L"OBJECTIVE", L"目標"), 0.0f, 185.0f, 0.8f, gold, true)->maxWidth = BAND_TEXT_MAX;
	// 文は MissionTable の ObjectiveText / FailText（ポーズの「作戦の状況」と同じ文）
	ui::AddLabel(m_ui, missions::ObjectiveText(m_sortie).c_str(), 0.0f, 135.0f, missions::IsTutorial(m_sortie.category) ? 1.0f : 1.1f, white, true)->maxWidth = BAND_TEXT_MAX;
	ui::AddLabel(m_ui, lang::T(L"MISSION FAILED IF", L"失敗の条件"), 0.0f, 65.0f, 0.8f, red, true)->maxWidth = BAND_TEXT_MAX;
	ui::AddLabel(m_ui, missions::FailText(m_sortie).c_str(), 0.0f, 15.0f, (c.timeLimit > 0.0f) ? 0.9f : 1.0f, white, true)->maxWidth = BAND_TEXT_MAX;

	// NOW LOADING（ゆっくり点滅）。ロードが終わったら「A：次へ」に変わる（特別な武器と改造は、次の整備場で選ぶ）
	m_status = ui::AddLabel(m_ui, lang::T(L"NOW LOADING", L"読み込み中"), 0.0f, STATUS_Y, 1.2f, white, true);
	m_ui.Blink(m_status, 1.6f, 0.4f, 1.0f);

	// 進み具合の棒（左端から伸びる）
	m_ui.AddRect(0.0f, BAR_Y, BAR_W + 8.0f, BAR_H + 8.0f, { 0.15f, 0.18f, 0.25f, 1.0f });
	m_fill = m_ui.AddRect(-BAR_W * 0.5f, BAR_Y, 0.0f, BAR_H, { 0.6f, 0.8f, 1.0f, 1.0f });
	m_percent = ui::AddLabel(m_ui, L"0%", 0.0f, BAR_Y - 45.0f, 0.9f, { 0.85f, 0.92f, 1.0f, 1.0f }, true);

	// 攻略のコツを 1 つ（作業表 No.13）
	ui::AddLabel(m_ui, tips::Random(), 0.0f, BAR_Y - 110.0f, 0.7f, gold, true)->maxWidth = 1700.0f;
}

void LoadingUI::OnUpdate(float dt)
{
	m_time += dt;

	// 棒は、目標に向かってなめらかに伸ばす（ロードは 1 段ごとにカクッと進むため）
	const float speed = 1.5f;
	if (m_shown < m_target) m_shown = (std::min)(m_target, m_shown + speed * dt);

	m_fill->w = BAR_W * m_shown;
	m_fill->pos.x = -BAR_W * 0.5f + BAR_W * m_shown * 0.5f;
	wchar_t buf[16];
	swprintf_s(buf, L"%d%%", static_cast<int>(m_shown * 100.0f + 0.5f));
	ui::SetLabel(m_percent, buf, 0.0f, BAR_Y - 45.0f, 0.9f, true);

	if (m_finishing) m_finishTimer += dt;

}

void LoadingUI::ShowSortiePrompt()
{
	if (m_prompt) return;
	m_prompt = true;
	ui::SetLabel(m_status, lang::T(L"A : NEXT", L"A：次へ"), 0.0f, STATUS_Y, 1.2f, true);
	m_status->color = Vector4(1.0f, 0.85f, 0.35f, 1.0f);
	m_ui.Blink(m_status, 0.9f, 0.5f, 1.0f);   // 押せることが分かるよう、少し速く点滅
}

void LoadingUI::Finish()
{
	if (m_finishing) return;
	m_finishing = true;
	FadeOut(FADE_OUT_TIME * 0.9f);
}
