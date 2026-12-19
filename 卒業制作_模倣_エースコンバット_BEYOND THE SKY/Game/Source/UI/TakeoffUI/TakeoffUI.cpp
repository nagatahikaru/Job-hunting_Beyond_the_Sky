#include "stdafx.h"
#include "TakeoffUI.h"
#include <algorithm>
#include "../Lang.h"

namespace {
	const float PANEL_Y = -300.0f;
	const float PANEL_W = 820.0f, PANEL_H = 130.0f;
	const float BAR_W = 620.0f, BAR_H = 10.0f;
	const float PAD_CHECK_INTERVAL = 1.0f;   // つながっていないパッドを調べるのは遅いので、毎フレームはしない
	const Vector4 WHITE(1.0f, 1.0f, 1.0f, 1.0f);
	const Vector4 GREEN(0.55f, 1.0f, 0.65f, 1.0f);
	const Vector4 GOLD(1.0f, 0.85f, 0.35f, 1.0f);
	const Vector4 SHADOW(0.0f, 0.0f, 0.0f, 0.8f);

	bool IsAnyPadConnected()
	{
		for (DWORD i = 0; i < XUSER_MAX_COUNT; i++) {
			XINPUT_STATE s;
			if (XInputGetState(i, &s) == ERROR_SUCCESS) return true;
		}
		return false;
	}
}

void TakeoffUI::Init()
{
	m_ui.SetTextOnTop(true);
	m_panel = m_ui.AddRect(0.0f, PANEL_Y, PANEL_W, PANEL_H, Vector4(0.0f, 0.0f, 0.0f, 0.5f));
	m_text = m_ui.AddText(L"", 0.0f, PANEL_Y + 22.0f, 0.95f, WHITE);
	m_text->maxWidth = PANEL_W - 40.0f;
	m_value = m_ui.AddText(L"", 0.0f, PANEL_Y - 22.0f, 0.65f, GREEN);
	m_barBack = m_ui.AddRect(0.0f, PANEL_Y - 48.0f, BAR_W, BAR_H, Vector4(0.2f, 0.25f, 0.35f, 0.9f));
	m_barFill = m_ui.AddRect(0.0f, PANEL_Y - 48.0f, 0.0f, BAR_H, GREEN);
	m_skip = m_ui.AddText(L"", 900.0f, -490.0f, 0.55f, WHITE);
	m_skip->SetPivot(1.0f, 0.5f);
	for (ui::UIText* t : { m_text, m_value, m_skip }) t->SetShadow(true, 1.5f, SHADOW);
	m_curtain = m_ui.AddScreen({ 0.0f, 0.0f, 0.0f, 0.0f });   // 案内より後に足すので、いちばん上に重なる
	Update(Guide::None, 0.0f, 0.0f, 0.0f, 0.0f);
}

void TakeoffUI::Update(Guide guide, float speed, float rate, float height, float dt)
{
	m_padCheck -= dt;
	if (m_padCheck <= 0.0f) { m_padCheck = PAD_CHECK_INTERVAL; m_keyboard = !IsAnyPadConnected(); }
	m_ui.Update(dt);

	const bool flying = guide == Guide::Accelerate || guide == Guide::Rotate || guide == Guide::Climb;
	m_panel->visible = m_text->visible = m_value->visible = m_barBack->visible = m_barFill->visible = flying;
	m_skip->visible = guide == Guide::Skip;
	if (guide == Guide::Skip) {
		m_skip->SetText(m_keyboard ? lang::T(L"J : SKIP", L"J：とばす") : lang::T(L"A : SKIP", L"A：とばす"));
		return;
	}
	if (!flying) return;

	switch (guide) {
	case Guide::Accelerate:
		m_text->SetText(m_keyboard ? lang::T(L"HOLD 8 : FULL THROTTLE", L"8（長押し）：加速する") : lang::T(L"HOLD RT : FULL THROTTLE", L"RT（長押し）：加速する"));
		break;
	case Guide::Rotate:
		m_text->SetText(m_keyboard ? lang::T(L"S : PULL UP AND LIFT OFF", L"S：機首を上げて離陸する") : lang::T(L"PULL L STICK BACK : LIFT OFF", L"左スティックを手前に引く：離陸する"));
		break;
	default:
		m_text->SetText(lang::T(L"KEEP CLIMBING", L"そのまま上昇する"));
		break;
	}
	m_text->color = (guide == Guide::Rotate) ? GOLD : WHITE;

	wchar_t buf[64];
	if (guide == Guide::Climb) swprintf_s(buf, lang::T(L"ALT %.0f m", L"高度 %.0f m"), height);
	else                       swprintf_s(buf, L"%.0f km/h", speed * 3.6f);
	m_value->SetText(buf);

	const float w = BAR_W * (std::min)(1.0f, (std::max)(0.0f, rate));
	m_barFill->w = w;
	m_barFill->pos.x = (w - BAR_W) * 0.5f;   // 左端をそろえて伸ばす
	m_barFill->color = (guide == Guide::Rotate) ? GOLD : GREEN;
}
