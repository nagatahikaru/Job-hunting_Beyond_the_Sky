#include "stdafx.h"
#include "Altimeter.h"
#include <cmath>
#include <cstdio>
#include "../../Object/Actor/Aircraft.h"
#include "../../Object/Altitude.h"
#include "../../Object/PauseFlag.h"
#include "../../Object/Terrain/GroundField.h"

namespace {
	// 目盛りの配置（画面の幅・高さに対する割合、または px）
	const float LINE_X_RATIO = 0.225f;    // 縦線の位置（ALT の枠のすぐ外側。枠の右端は 385）
	const float HALF_HEIGHT = 180.0f;     // 中央から上下に何 px まで目盛りを出すか（HUD をコンパクトにするため、300 から短くした）
	const float SPAN_M = 420.0f;          // 中央から上下に何 m まで出すか（1 m あたりの長さは、前と同じ）
	const float PX_PER_M = HALF_HEIGHT / SPAN_M;
	const float TICK_STEP = 100.0f;       // 短い線の間隔（m）
	const float MAJOR_STEP = 500.0f;      // 長い線＋数字の間隔（m）
	const float TICK_SHORT = 14.0f;       // 短い線の長さ
	const float TICK_LONG = 28.0f;        // 長い線の長さ
	const float TICK_THICK = 2.0f;
	const float LABEL_OFFSET = 16.0f;     // 数字は、縦線の右にこれだけずらす
	const float LABEL_SCALE = 0.6f;
	const float EDGE_FADE = 0.7f;         // 端ほど薄くする割合
	const float MARK_LENGTH = 60.0f;      // 印の線の長さ

	// 目盛りの部品の数（範囲 ±SPAN_M に入りうる本数＋余り）
	const int TICK_POOL = static_cast<int>(SPAN_M * 2.0f / TICK_STEP) + 2;
	const int LABEL_POOL = static_cast<int>(SPAN_M * 2.0f / MAJOR_STEP) + 1;

	// 印 1 つ = 「いまの機体の位置から、印の高度を出す関数」と色（足したい印は、ここに 1 行足す）
	float GroundHeight(const Vector3& p) { return GroundField::Get().HeightAt(p.x, p.z); }
	float IceBandLow(const Vector3&) { return altitude::CLOUD_ICE_MIN; }
	float IceBandHigh(const Vector3&) { return altitude::CLOUD_ICE_MAX; }
	float WarnHighHeight(const Vector3&) { return altitude::WARN_HIGH; }

	struct MarkDef { float (*height)(const Vector3&); Vector4 color; };
	const MarkDef MARKS[] = {
		{ GroundHeight,   Vector4(1.0f, 0.3f, 0.25f, 0.95f) },   // 地面（赤）
		{ IceBandLow,     Vector4(0.5f, 0.85f, 1.0f, 0.9f) },    // 雲の中で着氷する高さの下端（水色）
		{ IceBandHigh,    Vector4(0.5f, 0.85f, 1.0f, 0.9f) },    // 同じく上端（水色）。これより上の雲は、長く居ると傷む
		{ WarnHighHeight, Vector4(1.0f, 0.6f, 0.2f, 0.95f) },    // ALTITUDE HIGH の高さ（橙）。空気が薄く、性能が落ちる
	};
	const int MARK_COUNT = static_cast<int>(sizeof(MARKS) / sizeof(MARKS[0]));
}

void Altimeter::Init()
{
	m_ui.SetProfileId(prof::Id::UiAltimeter);   // 描画の時間と描いた数を測る（FPS の調査）
	m_ui.SetTextOnTop(true);   // 四角・画像を先に描き、文字は最後に 1 回でまとめて描く（まとめ描きを減らして軽くする）
	const float W = static_cast<float>(FRAME_BUFFER_W);
	const float lineX = W * LINE_X_RATIO;
	const Vector4 green(0.55f, 1.0f, 0.65f, 0.9f);
	const Vector4 white(0.9f, 1.0f, 0.95f, 1.0f);

	// 縦線と、中央の印（現在の高度）
	m_base.push_back(m_ui.AddRect(lineX, 0.0f, 2.0f, HALF_HEIGHT * 2.0f, Vector4(green.x, green.y, green.z, 0.5f)));
	m_base.push_back(m_ui.AddRect(lineX - 20.0f, 0.0f, 40.0f, 3.0f, white));
	ui::UIRect* diamond = m_ui.AddRect(lineX, 0.0f, 12.0f, 12.0f, white);
	diamond->rotationDeg = 45.0f;
	m_base.push_back(diamond);

	for (int i = 0; i < TICK_POOL; i++) m_ticks.push_back(m_ui.AddRect(lineX, 0.0f, TICK_SHORT, TICK_THICK, green));
	for (int i = 0; i < MARK_COUNT; i++) m_marks.push_back(m_ui.AddRect(lineX, 0.0f, MARK_LENGTH, 3.0f, MARKS[i].color));
	for (int i = 0; i < LABEL_POOL; i++) {
		ui::UIText* t = m_ui.AddText(L"", lineX + LABEL_OFFSET, 0.0f, LABEL_SCALE, green);
		t->SetPivot(0.0f, 0.5f);
		t->SetShadow(true, 1.5f, Vector4(0.0f, 0.0f, 0.0f, 0.7f));
		m_labels.push_back(t);
	}
}

void Altimeter::Update(const Aircraft* p, float dt)
{
	m_ui.Update(dt);
	const bool show = p != nullptr && Aircraft::Exists(p) && !p->IsDead() && !pauseflag::IsPaused();
	for (ui::UIElement* e : m_base) e->visible = show;
	if (!show) {
		for (ui::UIRect* r : m_ticks) r->visible = false;
		for (ui::UIRect* r : m_marks) r->visible = false;
		for (ui::UIText* t : m_labels) t->visible = false;
		return;
	}

	const float W = static_cast<float>(FRAME_BUFFER_W);
	const float lineX = W * LINE_X_RATIO;
	const Vector3 pos = p->GetPosition();
	const float alt = pos.y;

	// 目盛りの線と数字（先頭の目盛りの高度から、TICK_STEP ずつ並べる）
	const float first = std::floor((alt - SPAN_M) / TICK_STEP);
	int labelUsed = 0;
	for (int i = 0; i < TICK_POOL; i++) {
		ui::UIRect* tick = m_ticks[i];
		const float tickAlt = (first + static_cast<float>(i)) * TICK_STEP;
		const float diff = tickAlt - alt;
		if (tickAlt < 0.0f || std::fabs(diff) > SPAN_M) { tick->visible = false; continue; }

		const bool major = std::fmod(tickAlt, MAJOR_STEP) < 0.5f;
		const float len = major ? TICK_LONG : TICK_SHORT;
		const float y = diff * PX_PER_M;
		const float alpha = 1.0f - EDGE_FADE * std::fabs(diff) / SPAN_M;
		tick->visible = true;
		tick->w = len;
		tick->pos = { lineX - len * 0.5f, y };
		tick->color.w = alpha;

		if (major && labelUsed < LABEL_POOL) {
			wchar_t buf[16];
			swprintf_s(buf, L"%.0f", tickAlt);
			ui::UIText* t = m_labels[labelUsed++];
			t->visible = true;
			t->SetText(buf);
			t->pos = { lineX + LABEL_OFFSET, y };
			t->color.w = alpha;
		}
	}
	for (int i = labelUsed; i < LABEL_POOL; i++) m_labels[i]->visible = false;

	// 印（地面・着氷する雲の高さ・ALTITUDE HIGH）。範囲に入っているものだけ出す
	for (int i = 0; i < MARK_COUNT; i++) {
		const float diff = MARKS[i].height(pos) - alt;
		const bool inRange = std::fabs(diff) <= SPAN_M;
		m_marks[i]->visible = inRange;
		if (inRange) m_marks[i]->pos = { lineX - MARK_LENGTH * 0.5f, diff * PX_PER_M };
	}
}
