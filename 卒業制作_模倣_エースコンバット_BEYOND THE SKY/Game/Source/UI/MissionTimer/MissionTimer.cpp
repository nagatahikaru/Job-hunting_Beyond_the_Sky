#include "stdafx.h"
#include "MissionTimer.h"
#include "../TimeText.h"
#include "../Lang.h"
#include <cmath>

namespace {
	const float LEFT_X = -900.0f;         // 左上の情報のかたまりの左端（Hud の目的・残りの敵と同じ）
	const float LABEL_Y = 505.0f;         // 「経過」の高さ（いちばん上）
	const float VALUE_Y = 475.0f;         // 数字の高さ（その下）
		const float LABEL_SCALE = 0.5f;
	const float VALUE_SCALE = 0.8f;
	const Vector4 GREEN(0.55f, 1.0f, 0.65f, 0.9f);   // HUD と同じ色
	const Vector4 SHADOW(0.0f, 0.0f, 0.0f, 0.7f);
	const float CAUTION_SEC = 60.0f;      // 残りがこれ以下で、橙
	const float DANGER_SEC = 30.0f;       // これ以下で、赤く点滅
}

void MissionTimer::Init()
{
	m_ui.SetProfileId(prof::Id::UiTimer);   // 描画の時間と描いた数を測る（FPS の調査）
	m_ui.SetTextOnTop(true);   // 四角・画像を先に描き、文字は最後に 1 回でまとめて描く（まとめ描きを減らして軽くする）
	m_label = m_ui.AddText(L"TIME", LEFT_X, LABEL_Y, LABEL_SCALE, GREEN);
	m_label->SetPivot(0.0f, 0.5f);   // 左端をそろえる（左上の情報のかたまりの、いちばん上）
	m_label->SetShadow(true, 1.5f, SHADOW);
	m_value = m_ui.AddText(L"00:00.00", LEFT_X, VALUE_Y, VALUE_SCALE, GREEN);
	m_value->SetPivot(0.0f, 0.5f);   // 左端をそろえる（「経過」の下。数字が変わっても左端は動かない）
	m_value->SetShadow(true, 1.5f, SHADOW);
}

void MissionTimer::Update(float sec, float limit, bool visible, float dt)
{
	m_ui.Update(dt);
	m_time += dt;
	m_label->visible = visible;
	m_value->visible = visible;
	if (!visible) return;

	wchar_t buf[16];
	if (limit <= 0.0f) {
		// 制限なし：経過時間
		m_label->SetText(lang::T(L"TIME", L"経過"));
		ui::FormatTime(sec, buf, 16);
		m_value->SetText(buf);
		m_value->color = GREEN;
		return;
	}

	// 制限あり：残り時間（作業表 No.17）。少なくなるほど、橙 → 赤の点滅で知らせる
	const float left = (limit - sec > 0.0f) ? limit - sec : 0.0f;
	m_label->SetText(lang::T(L"TIME LEFT", L"残り時間"));
	ui::FormatTime(left, buf, 16);
	m_value->SetText(buf);
	if (left <= DANGER_SEC)       m_value->color = Vector4(1.0f, 0.25f, 0.2f, 0.6f + 0.4f * std::sin(m_time * 10.0f));
	else if (left <= CAUTION_SEC) m_value->color = Vector4(1.0f, 0.65f, 0.2f, 0.95f);
	else                          m_value->color = GREEN;
}
