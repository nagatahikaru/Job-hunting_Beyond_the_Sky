#include "stdafx.h"
#include "Minimap.h"
#include <cmath>
#include "../../Object/Actor/Aircraft.h"
#include "../../Object/Actor/WeaponSystem/Missile/Missile.h"
#include "../../Object/PauseFlag.h"
#include "../../Mission/MissionArea.h"
#include "../Lang.h"

namespace {
	// レーダーの置き場所と大きさ（1920x1080 の画面で、中心が (0,0)。左下、HP バーの上）
	const float CENTER_X = -755.0f;   // 左下の隅（枠の左端が -902）
	const float CENTER_Y = -300.0f;   // 枠の下の端が -447（操縦席の計器盤より上）
	const float RADIUS = 135.0f;      // HUD をコンパクトにするため、180 から小さくした
	const float RADAR_FRAME_GAP = 12.0f; // 円から、まわりの四角の枠までの間
	const float RADAR_FRAME_LINE = 2.0f;    // 枠の線の太さ
	const float RANGES[] = { 12000.0f, 40000.0f, 80000.0f };   // 円の縁が、実際の何 m か（View ボタンで、12 → 40 → 80 km と順に切り替える。作業表 No.16）
	const int   RANGE_COUNT = static_cast<int>(sizeof(RANGES) / sizeof(RANGES[0]));
	const float POP_TIME = 1.6f;   // 範囲を切り替えたとき、円の上に大きく出す秒
	const float POP_FADE = 0.4f;   // そのうち、最後に薄れていく秒
	const float EDGE_MARGIN = 4.0f;      // 範囲の外の点を、縁からこれだけ内側に置く
	const float OUTSIDE_ALPHA = 0.4f;    // 範囲の外の点の濃さ

	const int   MAX_AIRCRAFT = 24;
	const int   MAX_MISSILE = 16;

	const float SWEEP_DEG_PER_SEC = 120.0f;   // 掃引線の回る速さ
	const float SWEEP_ROTATE_SIGN = -1.0f;    // 掃引線が反時計まわりに見えたら、+1 にする
	const int   AREA_DOTS = 96;                         // 作戦空域の円を描く点の数
	const float AREA_DOT_SIZE = 3.0f;
	const Vector4 AREA_COLOR(1.0f, 0.6f, 0.2f, 0.75f);   // 橙（HUD の注意の色）
	const float HEIGHT_DIFF = 500.0f;         // これ以上高い・低いと、点を大きく・小さくする
	const float FLASH_SPEED = 18.0f;          // 自機を狙うミサイルの点滅の速さ

	// 点の見た目（MinimapBlip の並びと同じ順）
	struct BlipStyle { Vector4 color; float size; };
	const BlipStyle STYLES[static_cast<int>(MinimapBlip::COUNT)] = {
		{ Vector4(1.0f, 0.2f, 0.2f, 1.0f), 10.0f },    // Enemy：赤
		{ Vector4(0.3f, 0.55f, 1.0f, 1.0f), 10.0f },   // Ally：青
		{ Vector4(1.0f, 0.9f, 0.3f, 1.0f), 5.0f },     // MissileAlly：黄
		{ Vector4(1.0f, 0.45f, 0.2f, 1.0f), 5.0f },    // MissileEnemy：赤みの黄
	};
	const Vector4 PLAYER_COLOR(1.0f, 1.0f, 1.0f, 1.0f);   // 自機：白

	const float RAD_TO_DEG_F = 57.29578f;
}

void Minimap::Init()
{
	m_ui.SetProfileId(prof::Id::UiMinimap);   // 描画の時間と描いた数を測る（FPS の調査）
	m_ui.SetTextOnTop(true);   // 四角・画像を先に描き、文字は最後に 1 回でまとめて描く（まとめ描きを減らして軽くする）
	// 背景の円（DDS。png のままでは読めない）
	m_base.push_back(m_ui.AddImage("Assets/modelData/radar_circle.DDS", CENTER_X, CENTER_Y, RADIUS * 2.0f, RADIUS * 2.0f, Vector4(1.0f, 1.0f, 1.0f, 0.85f)));

	// 掃引線：円の直径の線。回転の中心は部品の中心なので、直径にしておく
	m_sweep = m_ui.AddRect(CENTER_X, CENTER_Y, 2.0f, RADIUS * 2.0f, Vector4(0.55f, 1.0f, 0.65f, 0.35f));
	m_base.push_back(m_sweep);

	// 点の置き場（最初は隠す。毎フレーム、使う分だけ出す）
	for (int i = 0; i < MAX_AIRCRAFT; i++) {
		ui::UIRect* r = m_ui.AddRect(CENTER_X, CENTER_Y, 10.0f, 10.0f, Vector4(1.0f, 1.0f, 1.0f, 1.0f));
		r->visible = false;
		m_aircraftPool.push_back(r);
	}
	for (int i = 0; i < MAX_MISSILE; i++) {
		ui::UIRect* r = m_ui.AddRect(CENTER_X, CENTER_Y, 5.0f, 5.0f, Vector4(1.0f, 1.0f, 1.0f, 1.0f));
		r->visible = false;
		m_missilePool.push_back(r);
	}

	// まわりの細い四角の枠（HUD の速度・高度の枠と同じ線）
	{
		const float half = RADIUS + RADAR_FRAME_GAP;
		const Vector4 c(0.55f, 1.0f, 0.65f, 0.6f);
		m_base.push_back(m_ui.AddRect(CENTER_X, CENTER_Y + half, half * 2.0f, RADAR_FRAME_LINE, c));
		m_base.push_back(m_ui.AddRect(CENTER_X, CENTER_Y - half, half * 2.0f, RADAR_FRAME_LINE, c));
		m_base.push_back(m_ui.AddRect(CENTER_X - half, CENTER_Y, RADAR_FRAME_LINE, half * 2.0f, c));
		m_base.push_back(m_ui.AddRect(CENTER_X + half, CENTER_Y, RADAR_FRAME_LINE, half * 2.0f, c));
	}

	// いまの範囲（枠の上の端の、すぐ上。左そろえ）
	m_rangeText = m_ui.AddText(lang::T(L"RANGE 12 km", L"範囲 12 km"), CENTER_X - RADIUS - RADAR_FRAME_GAP, CENTER_Y + RADIUS + RADAR_FRAME_GAP + 14.0f, 0.5f, Vector4(0.55f, 1.0f, 0.65f, 0.85f));
	m_rangeText->SetPivot(0.0f, 0.5f);
	m_base.push_back(m_rangeText);

	// 範囲を切り替えた瞬間に、円の上に大きく出す（VIEW を押すと何が変わるか、分かるように。作業表 No.38）
	m_rangePop = m_ui.AddText(L"", CENTER_X, CENTER_Y + RADIUS + RADAR_FRAME_GAP + 50.0f, 0.75f, Vector4(0.55f, 1.0f, 0.65f, 0.0f));
	m_rangePop->SetShadow(true, 1.5f, Vector4(0.0f, 0.0f, 0.0f, 0.8f));

	// 作戦空域の円の点（最初は隠す）
	for (int i = 0; i < AREA_DOTS; i++) {
		ui::UIRect* r = m_ui.AddRect(CENTER_X, CENTER_Y, AREA_DOT_SIZE, AREA_DOT_SIZE, AREA_COLOR);
		r->visible = false;
		m_areaDots.push_back(r);
	}

	// 自機（白）：四角と、機首の棒。いちばん手前に重ねる
	m_base.push_back(m_ui.AddRect(CENTER_X, CENTER_Y, 8.0f, 8.0f, PLAYER_COLOR));
	m_base.push_back(m_ui.AddRect(CENTER_X, CENTER_Y + 9.0f, 2.0f, 10.0f, PLAYER_COLOR));
}

void Minimap::Update(const Aircraft* p, float dt)
{
	m_ui.Update(dt);
	m_time += dt;

	const bool alive = p != nullptr && Aircraft::Exists(p) && !p->IsDead() && !pauseflag::IsPaused();   // ポーズ中は隠す
	for (ui::UIElement* e : m_base) e->visible = alive;
	if (m_popTimer > 0.0f && alive) m_popTimer -= dt;
	const float pop = alive ? (m_popTimer > 0.0f ? (m_popTimer < POP_FADE ? m_popTimer / POP_FADE : 1.0f) : 0.0f) : 0.0f;
	m_rangePop->color.w = pop;
	m_rangePop->visible = pop > 0.0f;
	if (!alive) {
		HideFrom(m_aircraftPool, 0);
		HideFrom(m_missilePool, 0);
		HideFrom(m_areaDots, 0);
		return;
	}

	// View ボタン：レーダーの範囲を切り替える（本家の「レーダーマップの切り替え」の代わり）
	if (g_pad[0]->IsTrigger(enButtonSelect)) {
		m_rangeIndex = (m_rangeIndex + 1) % RANGE_COUNT;
		wchar_t buf[32];
		swprintf_s(buf, lang::T(L"RANGE %.0f km", L"範囲 %.0f km"), RANGES[m_rangeIndex] / 1000.0f);
		m_rangeText->SetText(buf);
		swprintf_s(buf, lang::T(L"RADAR RANGE  %.0f km", L"レーダーの範囲  %.0f km"), RANGES[m_rangeIndex] / 1000.0f);
		m_rangePop->SetText(buf);
		m_popTimer = POP_TIME;
	}

	SetupFrame(*p);
	UpdateSweep(dt);
	UpdateAircraft(*p);
	UpdateMissiles(*p);
	UpdateArea();
}

// 作戦空域の円：円の上の点を、機体と同じ向き・縮尺でレーダーに置く。レーダーの円の外に出る点は隠す
void Minimap::UpdateArea()
{
	if (!missionarea::Active()) { HideFrom(m_areaDots, 0); return; }
	const float range = RANGES[m_rangeIndex];
	const float r = missionarea::Radius();
	for (int i = 0; i < AREA_DOTS; i++) {
		const float a = 6.2831853f * static_cast<float>(i) / static_cast<float>(AREA_DOTS);
		const Vector3 rel(missionarea::CenterX() + r * cosf(a) - m_origin.x, 0.0f, missionarea::CenterZ() + r * sinf(a) - m_origin.z);
		const float x = rel.Dot(m_right) / range * RADIUS;
		const float y = rel.Dot(m_fwd) / range * RADIUS;
		ui::UIRect* d = m_areaDots[i];
		d->visible = (x * x + y * y) < (RADIUS - EDGE_MARGIN) * (RADIUS - EDGE_MARGIN);
		d->pos = { CENTER_X + x, CENTER_Y + y };
	}
}

// 自機の位置と、水平の前・右を決める（真上・真下を向いたら、前のフレームの向きを使う）
void Minimap::SetupFrame(const Aircraft& p)
{
	m_origin = p.GetPosition();
	m_selfY = m_origin.y;
	Vector3 f = p.GetForward();
	f.y = 0.0f;
	if (f.Length() < 0.01f) {
		f = m_lastForward;
	}
	else {
		f.Normalize();
		m_lastForward = f;
	}
	m_fwd = f;
	m_right = Vector3(f.z, 0.0f, -f.x);   // +Z が前、+X が右
}

void Minimap::UpdateSweep(float dt)
{
	m_sweepDeg = fmodf(m_sweepDeg + SWEEP_DEG_PER_SEC * dt, 360.0f);
	m_sweep->rotationDeg = SWEEP_ROTATE_SIGN * m_sweepDeg;
}

void Minimap::UpdateAircraft(const Aircraft& p)
{
	size_t used = 0;
	for (const Aircraft* a : Aircraft::GetAll()) {
		if (a == &p || a->IsDead()) continue;
		if (used >= m_aircraftPool.size()) break;
		const MinimapBlip kind = (a->GetTeam() == p.GetTeam()) ? MinimapBlip::Ally : MinimapBlip::Enemy;
		PlaceBlip(m_aircraftPool[used], kind, a->GetPosition(), false, true);
		used++;
	}
	HideFrom(m_aircraftPool, used);
}

void Minimap::UpdateMissiles(const Aircraft& p)
{
	size_t used = 0;
	QueryGOs<Missile>("missile", [&](Missile* m) {
		if (!m->IsFlying()) return true;      // 待機中のミサイルは、出さない
		if (used >= m_missilePool.size()) return false;
		const bool mine = (m->GetTeam() == p.GetTeam());
		const bool aimedAtMe = (m->GetTarget() == &p);
		PlaceBlip(m_missilePool[used], mine ? MinimapBlip::MissileAlly : MinimapBlip::MissileEnemy, m->GetPosition(), aimedAtMe, false);
		used++;
		return true;
	});
	HideFrom(m_missilePool, used);
}

void Minimap::PlaceBlip(ui::UIRect* blip, MinimapBlip kind, const Vector3& target, bool flash, bool sweepFade)
{
	const BlipStyle& style = STYLES[static_cast<int>(kind)];
	const Vector3 rel = target - m_origin;

	// 自機から見た、右と前（レーダーの x, y）
	const float range = RANGES[m_rangeIndex];
	float x = rel.Dot(m_right) / range * RADIUS;
	float y = rel.Dot(m_fwd) / range * RADIUS;
	const float bearing = atan2f(x, y) * RAD_TO_DEG_F;   // 上から時計まわりの角度（縁に寄せる前に求める）

	// 範囲の外は、縁に押し付けて薄くする
	float alpha = 1.0f;
	const float len = sqrtf(x * x + y * y);
	const float limit = RADIUS - EDGE_MARGIN;
	if (len > limit) {
		x *= limit / len;
		y *= limit / len;
		alpha = OUTSIDE_ALPHA;
	}

	// 高度差：高いと大きく、低いと小さく
	float size = style.size;
	const float dy = target.y - m_selfY;
	if (dy > HEIGHT_DIFF)       size *= 1.3f;
	else if (dy < -HEIGHT_DIFF) size *= 0.7f;

	// 掃引線が通った直後ほど明るい（線は直径なので、半周で一巡する）
	if (sweepFade) {
		float since = fmodf(m_sweepDeg - bearing, 180.0f);
		if (since < 0.0f) since += 180.0f;
		alpha *= 0.35f + 0.65f * (1.0f - since / 180.0f);
	}
	if (flash) alpha *= 0.55f + 0.45f * sinf(m_time * FLASH_SPEED);

	blip->pos = { CENTER_X + x, CENTER_Y + y };
	blip->w = size;
	blip->h = size;
	blip->color = Vector4(style.color.x, style.color.y, style.color.z, style.color.w * alpha);
	blip->visible = true;
}

void Minimap::HideFrom(std::vector<ui::UIRect*>& pool, size_t from)
{
	for (size_t i = from; i < pool.size(); i++) pool[i]->visible = false;
}
