#include "stdafx.h"
#include "WeaponDiagram.h"
#include "../../Object/Actor/Aircraft.h"

namespace {
	const float DIAGRAM_SCALE = 0.7f;        // 絵の大きさ（前の大きさを 1。右下の表の上に、小さく置く）
	const Vector4 BODY(0.55f, 1.0f, 0.65f, 0.55f);    // 機体の線（HUD の緑を薄く）
	const Vector4 EMPTY(0.35f, 0.45f, 0.4f, 0.45f);   // 空のミサイル・機関砲・フレア

	// 種類ごとのミサイルの色（MSL = 緑、HMM = 水色、MLM = 黄、LRM = 橙。WeaponType と同じ順）
	const Vector4 TYPE_COLOR[] = {
		Vector4(0.55f, 1.0f, 0.65f, 1.0f),
		Vector4(0.45f, 0.9f, 1.0f, 1.0f),
		Vector4(1.0f, 0.9f, 0.35f, 1.0f),
		Vector4(1.0f, 0.6f, 0.25f, 1.0f),
	};
	const float SLOT_X[4] = { -46.0f, -24.0f, 24.0f, 46.0f };   // 翼の下のミサイルの、左右の位置
}

void WeaponDiagram::Init(ui::UIManager& ui, float cx, float cy)
{
	m_cx = cx;
	m_cy = cy;
	// 部品を 1 つ作る。位置と大きさは、前の大きさ（DIAGRAM_SCALE = 1）のときの値で書き、DIAGRAM_SCALE を掛ける
	auto part = [&](float x, float y, float w, float h, const Vector4& c) {
		return ui.AddRect(cx + x * DIAGRAM_SCALE, cy + y * DIAGRAM_SCALE, w * DIAGRAM_SCALE, h * DIAGRAM_SCALE, c);
	};

	// 機体（上から見た形。機首が上）
	m_body[0] = part(0.0f, 4.0f, 10.0f, 86.0f, BODY);          // 胴体
	m_body[1] = part(0.0f, 2.0f, 118.0f, 9.0f, BODY);          // 主翼
	m_body[2] = part(0.0f, -32.0f, 46.0f, 7.0f, BODY);         // 水平尾翼
	m_body[3] = part(-7.0f, -26.0f, 3.0f, 16.0f, BODY);        // 垂直尾翼（左）
	m_body[4] = part(7.0f, -26.0f, 3.0f, 16.0f, BODY);         // 垂直尾翼（右）
	// 翼の下のミサイル
	for (int i = 0; i < MISSILE_SLOTS; i++) m_missile[i] = part(SLOT_X[i], -6.0f, 5.0f, 22.0f, EMPTY);
	// 機首の機関砲・尾のフレア
	m_gun = part(0.0f, 52.0f, 4.0f, 10.0f, EMPTY);
	m_flare = part(0.0f, -44.0f, 14.0f, 4.0f, EMPTY);

	int n = 0;
	for (ui::UIRect* r : m_body) m_parts[n++] = r;
	for (ui::UIRect* r : m_missile) m_parts[n++] = r;
	m_parts[n++] = m_gun;
	m_parts[n++] = m_flare;
}

void WeaponDiagram::SetCenter(float cx, float cy)
{
	const float dx = cx - m_cx, dy = cy - m_cy;
	if (dx == 0.0f && dy == 0.0f) return;
	for (ui::UIRect* r : m_parts) { r->pos.x += dx; r->pos.y += dy; }   // 全部の部品を、同じだけずらす
	m_cx = cx;
	m_cy = cy;
}

void WeaponDiagram::Update(const Aircraft* p, bool show)
{
	ui::UIRect* all[] = { m_body[0], m_body[1], m_body[2], m_body[3], m_body[4], m_missile[0], m_missile[1], m_missile[2], m_missile[3], m_gun, m_flare };
	for (ui::UIRect* r : all) r->visible = show;
	if (!show || p == nullptr) return;

	const WeaponSystem& w = p->GetWeapon();
	int type = static_cast<int>(w.GetType());
	if (type < 0 || type >= static_cast<int>(sizeof(TYPE_COLOR) / sizeof(TYPE_COLOR[0]))) type = 0;
	const int ammo = w.GetAmmo();

	// 残りの数だけ、内側から外側の順に光らせる（4 発より多くても、4 つ全部）
	const int order[MISSILE_SLOTS] = { 1, 2, 0, 3 };
	for (int k = 0; k < MISSILE_SLOTS; k++) m_missile[order[k]]->color = (k < ammo) ? TYPE_COLOR[type] : EMPTY;
	m_gun->color = (w.GetGunAmmo() > 0) ? Vector4(1.0f, 1.0f, 1.0f, 0.9f) : EMPTY;
	m_flare->color = (w.GetFlares() > 0) ? Vector4(1.0f, 0.75f, 0.35f, 0.9f) : EMPTY;
}