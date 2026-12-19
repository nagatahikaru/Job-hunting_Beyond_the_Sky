#include "stdafx.h"
#include "VolumeUI.h"
#include <cmath>
#include <cwchar>
#include "../../Lang.h"
#include "../../../Object/GameSettings.h"

using ui::Ease;

namespace {
	const float BAR_LEFT = -250.0f;      // 棒の左端
	const float BAR_W = 700.0f;          // 棒の長さ（音量 1 のとき）
	const float BAR_H = 26.0f;
	const float ROW_GAP = 88.0f;         // 言語・出撃の演出・初期の音量に戻す の行を足したので、前の 130 から詰めた
	// 項目名（いまの言語で）。VOICE：無線の音声（作業表 No.36）
	const wchar_t* Label(int i)
	{
		switch (i) {
		case 0:  return lang::T(L"MASTER", L"全体");
		case 1:  return L"BGM";
		case 2:  return lang::T(L"SE", L"効果音");
		default: return lang::T(L"VOICE", L"音声（無線）");
		}
	}
}

void VolumeUI::OnBuild()
{
	m_ui.AddScreen({ 0.02f, 0.04f, 0.10f, 0.55f });   // 背景を暗くする

	m_title = m_ui.AddText(L"", 0.0f, 360.0f, 2.0f, { 1.0f, 1.0f, 1.0f, 0.0f });
	m_title->SetShadow(true, 2.0f, { 0.0f, 0.0f, 0.0f, 0.8f });
	m_ui.FadeTo(m_title, 1.0f, 0.6f, Ease::OutCubic);
	m_ui.MoveTo(m_title, 0.0f, 380.0f, 0.6f, Ease::OutCubic);

	// 選んでいる項目の背景
	m_cursor = m_ui.AddRect(0.0f, 0.0f, 1300.0f, 100.0f, { 0.3f, 0.5f, 0.9f, 0.0f });

	for (int i = 0; i < ROWS; i++) {
		Row& r = m_rows[i];
		r.y = 190.0f - i * ROW_GAP;
		const float delay = 0.1f * i;
		r.name = m_ui.AddText(Label(i), -600.0f, r.y, 1.2f, { 1.0f, 1.0f, 1.0f, 0.0f });
		r.name->SetPivot(0.0f, 0.5f);
		m_ui.FadeTo(r.name, 1.0f, 0.5f, Ease::OutCubic, delay);
		r.barBack = m_ui.AddRect(BAR_LEFT + BAR_W * 0.5f, r.y, BAR_W, BAR_H, { 0.15f, 0.18f, 0.25f, 0.0f });
		m_ui.FadeTo(r.barBack, 0.9f, 0.5f, Ease::OutCubic, delay);
		r.barFill = m_ui.AddRect(BAR_LEFT, r.y, 0.0f, BAR_H, { 0.85f, 0.92f, 1.0f, 0.0f });
		m_ui.FadeTo(r.barFill, 1.0f, 0.5f, Ease::OutCubic, delay);
		r.number = m_ui.AddText(L"0", 520.0f, r.y, 1.2f, { 1.0f, 1.0f, 1.0f, 0.0f });
		r.number->SetPivot(0.0f, 0.5f);
		m_ui.FadeTo(r.number, 1.0f, 0.5f, Ease::OutCubic, delay);
	}
	// 言語の行（棒は無く、左右で 日本語 ⇔ English）
	m_langY = 190.0f - ROWS * ROW_GAP;
	m_langName = m_ui.AddText(L"", -600.0f, m_langY, 1.2f, { 1.0f, 1.0f, 1.0f, 0.0f });
	m_langName->SetPivot(0.0f, 0.5f);
	m_ui.FadeTo(m_langName, 1.0f, 0.5f, Ease::OutCubic, 0.1f * ROWS);
	m_langValue = m_ui.AddText(L"", BAR_LEFT + BAR_W * 0.5f, m_langY, 1.2f, { 1.0f, 1.0f, 1.0f, 0.0f });
	m_ui.FadeTo(m_langValue, 1.0f, 0.5f, Ease::OutCubic, 0.1f * ROWS);

	// 出撃の演出の行（左右で ON ⇔ OFF）
	m_takeoffY = 190.0f - (ROWS + 1) * ROW_GAP;
	m_takeoffName = m_ui.AddText(L"", -600.0f, m_takeoffY, 1.2f, { 1.0f, 1.0f, 1.0f, 0.0f });
	m_takeoffName->SetPivot(0.0f, 0.5f);
	m_ui.FadeTo(m_takeoffName, 1.0f, 0.5f, Ease::OutCubic, 0.1f * (ROWS + 1));
	m_takeoffValue = m_ui.AddText(L"", BAR_LEFT + BAR_W * 0.5f, m_takeoffY, 1.2f, { 1.0f, 1.0f, 1.0f, 0.0f });
	m_ui.FadeTo(m_takeoffValue, 1.0f, 0.5f, Ease::OutCubic, 0.1f * (ROWS + 1));

	// 初期の音量に戻す（A で、4 つの音量を初めの値に）
	m_resetY = 190.0f - (ROWS + 2) * ROW_GAP;
	m_reset = m_ui.AddText(L"", 0.0f, m_resetY, 1.0f, { 1.0f, 1.0f, 1.0f, 0.0f });
	m_ui.FadeTo(m_reset, 1.0f, 0.5f, Ease::OutCubic, 0.1f * (ROWS + 2));

	m_cursor->pos = { -50.0f, m_rows[0].y };

	m_help = m_ui.AddText(L"", 0.0f, -410.0f, 0.8f, { 0.85f, 0.92f, 1.0f, 0.0f });   // 文字は Refresh で、いまの言語で入れる
	m_ui.FadeTo(m_help, 1.0f, 0.6f, Ease::Linear, 0.6f);
}

void VolumeUI::OnUpdate(float dt)
{
	m_time += dt;
	m_cursor->color.w = 0.35f + 0.1f * std::sin(m_time * 5.0f);
}

void VolumeUI::Refresh(int selected, const float* values)
{
	const float cursorY = (selected == LANG_ROW) ? m_langY : (selected == TAKEOFF_ROW) ? m_takeoffY : (selected == RESET_ROW) ? m_resetY : m_rows[selected].y;
	m_ui.MoveTo(m_cursor, -50.0f, cursorY, 0.15f, Ease::OutCubic);
	// 文字は、いまの言語で毎回入れる（言語の行で切り替えると、すぐ変わる）
	m_title->SetText(lang::T(L"SETTINGS", L"設定"));
	m_takeoffName->SetText(lang::T(L"TAKEOFF SCENE", L"出撃の演出"));
	m_takeoffValue->SetText(GameSettings::Get().takeoffScene ? L"<  ON  >" : L"<  OFF  >");
	const float tc = (selected == TAKEOFF_ROW) ? 1.0f : 0.6f;
	m_takeoffName->color.x = m_takeoffName->color.y = m_takeoffName->color.z = tc;
	m_takeoffValue->color.x = m_takeoffValue->color.y = m_takeoffValue->color.z = tc;
	m_langName->SetText(lang::T(L"LANGUAGE / 言語", L"言語 / LANGUAGE"));
	m_langValue->SetText(lang::T(L"<  ENGLISH  >", L"<  日本語  >"));
	m_reset->SetText(lang::T(L"RESET VOLUME", L"初期の音量に戻す"));
	const float rc = (selected == RESET_ROW) ? 1.0f : 0.6f;
	m_reset->color.x = m_reset->color.y = m_reset->color.z = rc;
	if (selected == RESET_ROW) m_help->SetText(lang::T(L"UP/DOWN: SELECT   A: RESET VOLUME   B: BACK", L"上下：選ぶ　　A：初期の音量に戻す　　B：戻る"));
	else m_help->SetText(lang::T(L"UP/DOWN: SELECT   LEFT/RIGHT: CHANGE (PLAYS ON RELEASE)   B: BACK", L"上下：選ぶ　　左右：変える（離すと、その音量で鳴る）　　B：戻る"));
	const float lc = (selected == LANG_ROW) ? 1.0f : 0.6f;
	m_langName->color.x = m_langName->color.y = m_langName->color.z = lc;
	m_langValue->color.x = m_langValue->color.y = m_langValue->color.z = lc;
	for (int i = 0; i < ROWS; i++) {
		Row& r = m_rows[i];
		const float v = values[i];
		r.barFill->w = BAR_W * v;
		r.barFill->pos.x = BAR_LEFT + BAR_W * v * 0.5f;
		wchar_t buf[8];
		swprintf_s(buf, L"%d", static_cast<int>(v * 100.0f + 0.5f));
		r.number->SetText(buf);
		const float c = (i == selected) ? 1.0f : 0.6f;     // 選んでいない項目は、少し暗く
		r.name->SetText(Label(i));
		r.name->color.x = r.name->color.y = r.name->color.z = c;
		r.number->color.x = r.number->color.y = r.number->color.z = c;
	}
}
