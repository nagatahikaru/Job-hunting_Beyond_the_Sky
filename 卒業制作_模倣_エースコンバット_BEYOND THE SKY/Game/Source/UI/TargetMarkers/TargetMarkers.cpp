#include "stdafx.h"
#include "TargetMarkers.h"
#include <algorithm>
#include <cmath>
#include <vector>
#include "../ThreatIndicator/ThreatIndicator.h"
#include "../../Object/Actor/Aircraft.h"

namespace {
	const float SHOW_RANGE = 30000.0f;     // この距離までの敵に、印を出す
	const float NEAR_RANGE = 3000.0f;      // これより近い敵は、いちばん濃く
	const float BOX_HALF = 18.0f;          // 四角の枠の半分の大きさ（ピクセル）
	const float BOX_THICK = 2.5f;          // 枠の線の太さ
	const float EDGE_X = 0.44f;            // 画面の外の敵の矢印を置く位置（画面の幅に対する、中心からの割合）
	const float EDGE_Y = 0.40f;            // 同じく、高さに対する割合
	const float ARROW_SIZE = 0.8f;         // 矢印の大きさ（ThreatIndicator の矢印に対する倍率）
	const Vector4 ENEMY_COLOR(1.0f, 0.3f, 0.25f, 1.0f);

	float Clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

	/// <summary>距離を「850 m」「2.4 km」の形にする。</summary>
	void FormatDistance(float d, wchar_t* buf, size_t n)
	{
		if (d < 1000.0f) swprintf_s(buf, n, L"%.0f m", d);
		else             swprintf_s(buf, n, L"%.1f km", d / 1000.0f);
	}
}

void TargetMarkers::Init(ui::UIManager& ui)
{
	for (Mark& m : m_marks) {
		for (ui::UIRect*& b : m.box) b = ui.AddRect(0.0f, 0.0f, 10.0f, BOX_THICK, ENEMY_COLOR);
		for (ui::UIRect*& b : m.arrow) b = ui.AddRect(0.0f, 0.0f, 10.0f, 4.0f, ENEMY_COLOR);
		m.dist = ui.AddText(L"", 0.0f, 0.0f, 0.55f, ENEMY_COLOR);
		m.dist->SetShadow(true, 1.5f, Vector4(0.0f, 0.0f, 0.0f, 0.7f));
		Hide(m);
	}
}

void TargetMarkers::Hide(Mark& m)
{
	for (ui::UIRect* b : m.box) b->visible = false;
	for (ui::UIRect* b : m.arrow) b->visible = false;
	m.dist->visible = false;
}

void TargetMarkers::Update(const Aircraft* p, bool show)
{
	for (Mark& m : m_marks) Hide(m);
	if (!show || p == nullptr) return;

	// 近い順に並べて、MAX_MARKS 機まで
	struct Entry { const Aircraft* a; float dist; };
	std::vector<Entry> list;
	for (const Aircraft* a : Aircraft::GetAll()) {
		if (a == p || a->IsDead() || a->GetTeam() == p->GetTeam()) continue;
		const float d = (a->GetPosition() - p->GetPosition()).Length();
		if (d <= SHOW_RANGE) list.push_back({ a, d });
	}
	std::sort(list.begin(), list.end(), [](const Entry& x, const Entry& y) { return x.dist < y.dist; });

	const float W = static_cast<float>(FRAME_BUFFER_W);
	const float H = static_cast<float>(FRAME_BUFFER_H);
	const int count = (std::min)(static_cast<int>(list.size()), MAX_MARKS);
	for (int i = 0; i < count; i++) {
		Mark& m = m_marks[i];
		const Vector3 tp = list[i].a->GetPosition();
		const float alpha = 0.55f + 0.45f * (1.0f - Clamp01((list[i].dist - NEAR_RANGE) / (SHOW_RANGE - NEAR_RANGE)));   // 近いほど濃い
		Vector4 col = ENEMY_COLOR;
		col.w = alpha;

		wchar_t buf[32];
		FormatDistance(list[i].dist, buf, 32);
		m.dist->SetText(buf);
		m.dist->color = col;
		m.dist->visible = true;

		// ワールド座標 → 画面座標（Hud のロックの枠と同じ計算）
		Vector4 c(tp.x, tp.y, tp.z, 1.0f);
		g_camera3D->GetViewProjectionMatrix().Apply(c);
		const bool front = c.w > 0.001f;
		const float sx = front ? c.x / c.w * W * 0.5f : 0.0f;
		const float sy = front ? c.y / c.w * H * 0.5f : 0.0f;
		const bool onScreen = front && std::fabs(sx) < W * 0.5f && std::fabs(sy) < H * 0.5f;

		if (onScreen) {
			// 四角の枠（上・下・左・右）と、その下に距離
			const float len = BOX_HALF * 2.0f + BOX_THICK;
			m.box[0]->pos = { sx, sy + BOX_HALF }; m.box[0]->w = len;       m.box[0]->h = BOX_THICK;
			m.box[1]->pos = { sx, sy - BOX_HALF }; m.box[1]->w = len;       m.box[1]->h = BOX_THICK;
			m.box[2]->pos = { sx - BOX_HALF, sy }; m.box[2]->w = BOX_THICK; m.box[2]->h = len;
			m.box[3]->pos = { sx + BOX_HALF, sy }; m.box[3]->w = BOX_THICK; m.box[3]->h = len;
			for (ui::UIRect* b : m.box) { b->color = col; b->visible = true; }
			m.dist->pos = { sx, sy - BOX_HALF - 16.0f };
		}
		else {
			// 画面の外：縁に、そちらを向いた矢印。距離は矢印の内側に
			const float dirDeg = ThreatIndicator::ScreenDirectionDeg(tp);
			const float rad = dirDeg * 3.14159265f / 180.0f;
			const Vector2 tip(std::cos(rad) * W * EDGE_X, std::sin(rad) * H * EDGE_Y);
			for (ui::UIRect* b : m.arrow) b->color = col;
			ThreatIndicator::PlaceChevron(m.arrow, tip, dirDeg, ARROW_SIZE, alpha);
			m.dist->pos = { tip.x - std::cos(rad) * 48.0f, tip.y - std::sin(rad) * 40.0f };
		}
	}
}
