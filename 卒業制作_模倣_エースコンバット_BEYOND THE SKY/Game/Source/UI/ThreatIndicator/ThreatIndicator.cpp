#include "stdafx.h"
#include "ThreatIndicator.h"
#include <cmath>
#include <algorithm>
#include "../../Object/Actor/Aircraft.h"
#include "../../Object/Actor/WeaponSystem/Missile/Missile.h"
#include "../../SoundManager/SoundManager.h"

namespace {
	const float RADIUS_X = 0.30f;          // 矢印を置く楕円の横の半径（画面の幅に対する割合）
	const float RADIUS_Y = 0.32f;          // 縦の半径（画面の高さに対する割合）
	const float BAR_LEN = 34.0f;           // くの字の線の長さ（ピクセル）
	const float BAR_THICK = 7.0f;          // 線の太さ
	const float ARM_DEG = 35.0f;           // くの字の開き（矢印の向きから、左右にこれだけ開く）
	const float ROTATE_SIGN = 1.0f;        // UIRect の回転の向き（+ で反時計まわり。くの字が崩れて見えたら -1 にする）

	const float MISSILE_NEAR = 1500.0f;    // ミサイルがこれより近いと、矢印がいちばん大きく・速く点滅する
	const float MISSILE_FAR = 8000.0f;     // これより遠いと、いちばん小さい
	const float HIT_SHOW = 1.5f;           // 当たった方向を出している秒
	const float HIT_SOUND_GAP = 0.25f;     // 当たった音を、続けて鳴らすときの最短の間（秒）
	const float EDGE_SHOW = 0.6f;          // 当たったとき、画面の縁を赤く光らせる秒
	const float EDGE_THICK = 40.0f;        // 縁の赤い帯の太さ（ピクセル。内側の薄い帯は、この 2.2 倍）
	const float EDGE_ALPHA = 0.35f;
	const float WARN_THICK = 30.0f;        // ミサイルが来る側の帯の太さ（内側の薄い帯は、この 2.4 倍）
	const float WARN_ALPHA = 0.32f;        // ミサイルがいちばん近いときの、帯 1 枚の濃さ        // 当たった瞬間の、帯 1 枚の濃さ（2 枚重なる外側は、もっと濃い）

	const Vector4 RED(1.0f, 0.2f, 0.15f, 1.0f);
	const Vector4 ORANGE(1.0f, 0.55f, 0.15f, 1.0f);

	float Clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }
}

void ThreatIndicator::Init(ui::UIManager& ui)
{
	// 画面の縁の赤い帯（外側が濃く、内側が薄い 2 段で、ぼかしたように見せる）
	const float W = static_cast<float>(FRAME_BUFFER_W);
	const float H = static_cast<float>(FRAME_BUFFER_H);
	for (int layer = 0; layer < 2; layer++) {
		const float t = EDGE_THICK * (layer == 0 ? 1.0f : 2.2f);   // 内側の帯は太く（外側と重なって、外ほど濃くなる）
		ui::UIRect** e = &m_edge[layer * 4];
		e[0] = ui.AddRect(0.0f, H * 0.5f - t * 0.5f, W, t, RED);    // 上
		e[1] = ui.AddRect(0.0f, -H * 0.5f + t * 0.5f, W, t, RED);   // 下
		e[2] = ui.AddRect(-W * 0.5f + t * 0.5f, 0.0f, t, H, RED);   // 左
		e[3] = ui.AddRect(W * 0.5f - t * 0.5f, 0.0f, t, H, RED);    // 右
	}
	for (ui::UIRect* e : m_edge) e->visible = false;

	// ミサイルが来る側の画面の端（当たったときの帯とは別に、来る方向だけを光らせる）
	for (int layer = 0; layer < 2; layer++) {
		const float t = WARN_THICK * (layer == 0 ? 1.0f : 2.4f);
		ui::UIRect** e = &m_warnEdge[layer * 4];
		e[0] = ui.AddRect(0.0f, H * 0.5f - t * 0.5f, W, t, RED);    // 上
		e[1] = ui.AddRect(0.0f, -H * 0.5f + t * 0.5f, W, t, RED);   // 下
		e[2] = ui.AddRect(-W * 0.5f + t * 0.5f, 0.0f, t, H, RED);   // 左
		e[3] = ui.AddRect(W * 0.5f - t * 0.5f, 0.0f, t, H, RED);    // 右
	}
	for (ui::UIRect* e : m_warnEdge) e->visible = false;

	for (Arrow& a : m_arrows) {
		for (ui::UIRect*& b : a.bar) {
			b = ui.AddRect(0.0f, 0.0f, BAR_LEN, BAR_THICK, RED);
			b->visible = false;
		}
	}
}

void ThreatIndicator::Hide(Arrow& a)
{
	for (ui::UIRect* b : a.bar) b->visible = false;
}

float ThreatIndicator::ScreenDirectionDeg(const Vector3& from)
{
	// カメラから見た向き（右・上の成分）を、画面の上の向きにする。真後ろでも、少しでも上下左右にずれていれば向きが出る
	const Vector3 to = from - g_camera3D->GetPosition();
	const float sx = to.Dot(g_camera3D->GetRight());
	const float sy = to.Dot(g_camera3D->GetUp());
	if (sx * sx + sy * sy < 1e-6f) return -90.0f;   // ちょうど真後ろ・真正面：下に出す
	return std::atan2(sy, sx) * 180.0f / 3.14159265f;
}

void ThreatIndicator::PlaceChevron(ui::UIRect* bars[2], const Vector2& tip, float dirDeg, float size, float alpha)
{
	// くの字：先から、後ろ向きに左右へ開いた 2 本の線
	for (int k = 0; k < 2; k++) {
		const float armDeg = dirDeg + 180.0f + (k == 0 ? ARM_DEG : -ARM_DEG);
		const float rad = armDeg * 3.14159265f / 180.0f;
		const float half = BAR_LEN * size * 0.5f;
		ui::UIRect* b = bars[k];
		b->pos = Vector2(tip.x + std::cos(rad) * half, tip.y + std::sin(rad) * half);
		b->w = BAR_LEN * size;
		b->h = BAR_THICK * size;
		b->rotationDeg = ROTATE_SIGN * armDeg;
		b->color.w = alpha;
		b->visible = true;
	}
}

void ThreatIndicator::Place(Arrow& a, const Vector3& from, float size, float alpha)
{
	const float W = static_cast<float>(FRAME_BUFFER_W);
	const float H = static_cast<float>(FRAME_BUFFER_H);
	const float dirDeg = ScreenDirectionDeg(from);
	const float rad = dirDeg * 3.14159265f / 180.0f;
	const Vector2 tip(std::cos(rad) * W * RADIUS_X, std::sin(rad) * H * RADIUS_Y);   // 矢印の先（楕円の上）
	PlaceChevron(a.bar, tip, dirDeg, size, alpha);
}

void ThreatIndicator::Update(const Aircraft* p, bool show, float dt)
{
	m_time += dt;
	for (Arrow& a : m_arrows) Hide(a);
	for (ui::UIRect* e : m_edge) e->visible = false;
	for (ui::UIRect* e : m_warnEdge) e->visible = false;
	if (!show || p == nullptr) return;

	// 当たった：撃ってきた方向を覚えて、しばらく出す。画面の縁を赤く光らせて、当たった音を鳴らす
	const int hits = p->GetHitCount();
	if (m_started && hits > m_lastHitCount) {
		Vector3 from;
		if (p->GetLastHitFrom(from)) { m_hitFrom = from; m_hitTimer = HIT_SHOW; }
		m_edgeTimer = EDGE_SHOW;
		if (m_soundCooldown <= 0.0f) {   // 機関砲は毎秒 20 発当たるので、音は間をあけて鳴らす
			SoundManager::Get().PlaySE(snd::Id::SeHit, 0.9f, 0.8f);   // 自分が当たった音（相手に当てた音より低く）
			m_soundCooldown = HIT_SOUND_GAP;
		}
	}
	if (m_soundCooldown > 0.0f) m_soundCooldown -= dt;
	m_lastHitCount = hits;
	m_started = true;
	if (m_hitTimer > 0.0f) m_hitTimer -= dt;
	if (m_edgeTimer > 0.0f) {
		m_edgeTimer -= dt;
		const float a = EDGE_ALPHA * Clamp01(m_edgeTimer / EDGE_SHOW);
		for (ui::UIRect* e : m_edge) { e->color = Vector4(1.0f, 0.05f, 0.05f, a); e->visible = a > 0.0f; }
	}

	// ミサイルが来る側の画面の端を光らせる強さ（上・下・左・右）。向きが近い端ほど、ミサイルが近いほど強い
	float side[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	float fastest = 0.0f;   // いちばん近いミサイルの近さ（脈打つ速さに使う）

	int used = 0;
	// 自分を追ってくるミサイル（近いほど大きく、速く点滅）
	QueryGOs<Missile>("missile", [&](Missile* m) {
		if (used >= MAX_ARROWS - 1 || !m->IsFlying() || m->GetTarget() != p) return true;
		const float dist = (m->GetPosition() - p->GetPosition()).Length();
		const float nearness = 1.0f - Clamp01((dist - MISSILE_NEAR) / (MISSILE_FAR - MISSILE_NEAR));   // 近いほど 1
		const float speed = 6.0f + 14.0f * nearness;
		{
			const float rad = ScreenDirectionDeg(m->GetPosition()) * 3.14159265f / 180.0f;
			const float cx = std::cos(rad), cy = std::sin(rad);
			const float w = 0.35f + 0.65f * nearness;   // 遠くても少しは光らせる（来ていることに気づけるように）
			side[0] = (std::max)(side[0], (std::max)(0.0f, cy) * w);    // 上
			side[1] = (std::max)(side[1], (std::max)(0.0f, -cy) * w);   // 下（後ろから来るミサイルは、たいていここ）
			side[2] = (std::max)(side[2], (std::max)(0.0f, -cx) * w);   // 左
			side[3] = (std::max)(side[3], (std::max)(0.0f, cx) * w);    // 右
			fastest = (std::max)(fastest, nearness);
		}
		const float blink = 0.6f + 0.4f * std::sin(m_time * speed);
		Arrow& a = m_arrows[used++];
		for (ui::UIRect* b : a.bar) b->color = RED;
		Place(a, m->GetPosition(), 0.8f + 0.6f * nearness, blink);
		return true;
	});

	// ミサイルが来る側の端を、赤く脈打たせる
	if (side[0] + side[1] + side[2] + side[3] > 0.0f) {
		const float pulse = 0.55f + 0.45f * std::sin(m_time * (5.0f + 9.0f * fastest));
		for (int k = 0; k < 4; k++) {
			const float a = WARN_ALPHA * side[k] * pulse;
			for (int layer = 0; layer < 2; layer++) {
				ui::UIRect* e = m_warnEdge[layer * 4 + k];
				e->color = Vector4(1.0f, 0.08f, 0.05f, a);
				e->visible = a > 0.005f;
			}
		}
	}

	// 当たった方向（だんだん薄れる）
	if (m_hitTimer > 0.0f) {
		Arrow& a = m_arrows[used++];
		for (ui::UIRect* b : a.bar) b->color = ORANGE;
		Place(a, m_hitFrom, 1.2f, Clamp01(m_hitTimer / HIT_SHOW));
	}
}
