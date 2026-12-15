#include "stdafx.h"
#include "TransitUI.h"
#include <algorithm>
#include "../../Lang.h"

namespace {
	// 右下に小さくまとめる（真ん中を空けて、場面のつなぎだと分かるように）
	const float STATUS_X = 760.0f;       // 「NOW LOADING」の右端
	const float STATUS_Y = -440.0f;
	const float STATUS_SCALE = 0.8f;
	const float BAR_RIGHT = 760.0f;      // 棒の右端
	const float BAR_Y = -475.0f;
	const float BAR_W = 360.0f;
	const float BAR_H = 4.0f;
	const float TEXT_DROP_PER_SCALE = 12.5f;   // フォントは指定の高さより上に描かれるので、大きさに合わせて下げる

	const Vector4 BACK(0.02f, 0.04f, 0.08f, 1.0f);   // 後ろが透けないよう、不透明
	const Vector4 TEXT_COLOR(0.85f, 0.92f, 1.0f, 1.0f);
	const Vector4 BAR_BACK(0.15f, 0.18f, 0.25f, 1.0f);
	const Vector4 BAR_FILL(0.45f, 0.95f, 1.0f, 1.0f);
}

void TransitUI::OnBuild()
{
	m_ui.AddScreen(BACK);
	ui::UIText* status = ui::AddLabel(m_ui, lang::T(L"NOW LOADING", L"読み込み中"), STATUS_X, STATUS_Y - TEXT_DROP_PER_SCALE * STATUS_SCALE, STATUS_SCALE, TEXT_COLOR, false);
	status->SetPivot(1.0f, 0.5f);   // 右そろえ
	m_ui.Blink(status, 1.2f, 0.4f, 1.0f);
	m_ui.AddRect(BAR_RIGHT - BAR_W * 0.5f, BAR_Y, BAR_W, BAR_H, BAR_BACK);
	m_fill = m_ui.AddRect(BAR_RIGHT - BAR_W, BAR_Y, 0.0f, BAR_H, BAR_FILL);
}

void TransitUI::OnUpdate(float dt)
{
	m_time += dt;

	// 棒は、最低限の時間をかけて左から伸びる
	const float t = (std::min)(1.0f, m_time / MIN_TIME);
	m_fill->w = BAR_W * t;
	m_fill->pos.x = BAR_RIGHT - BAR_W + BAR_W * t * 0.5f;

	if (m_finishing) { m_finishTimer += dt; return; }
	if (m_time >= MIN_TIME) {   // 伸びきったら、暗くして次へ
		m_finishing = true;
		FadeOut(FADE_OUT_TIME * 0.9f);
	}
}
