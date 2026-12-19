#include "stdafx.h"
#include "AirBase.h"
#include <algorithm>
#include <vector>
#include "../Terrain/GroundField.h"

namespace {
	const char* const BASE_MODEL = "Assets/modelData/airbase.tkm";   // 滑走路の真ん中が原点、単位 m、+Z が北
	const char* const PLANE_MODEL = "Assets/modelData/fighter_ally.tkm";
	const char* const GEAR_MODEL = "Assets/modelData/fighter_gear.tkm";

	// 基地の世界：作戦の原点から南へ 150 km。作戦の地形・敵・味方は見えない（カメラの遠い所は 100 km まで）
	const Vector3 BASE_WORLD(0.0f, 0.0f, -150000.0f);
	const float ZONE_HALF = 25000.0f;       // 基地の区域（この中は、作戦の地形を見ない）
	const float SEA_DECK = 8.0f;            // 海の上のときの、地面の高さ
	const float LAND_MARGIN = 2.0f;         // 陸の上のときは、島の下のいちばん高い地面より、これだけ上

	// 種類ごとの、まわりの地形と、基地を置く場所（地形モデルの真ん中からの m）。
	// 場所は、地形モデルの高さを道具で測って選んだ：島の下が平ら、飛び立つ先に高い物が無い、まわりに山・ビルが見える。
	// 飛び立つ向きは、いつも +Z。turn = true なら、陸のほうを 180 度回す（街は南が海なので、回すと海へ向かって飛び立てる）
	struct Site { BaseKind kind; bool hasLand; TerrainType terrain; float x, z; bool turn; };
	const Site SITES[] = {
		{ BaseKind::Sea,      false, TerrainType::Sea,    0.0f,      0.0f,     false },   // 海の上の人工島
		{ BaseKind::Mountain, true,  TerrainType::Inland, -3500.0f, -12500.0f, false },   // 内陸の南西の盆地（高さ 約 40〜70 m、東西 3.4 km 先に山なみ）
		{ BaseKind::City,     true,  TerrainType::City,   0.0f,     -14300.0f, true },    // 街の南の海岸の、約 300 m 沖の人工島（街は後ろの背景）
	};
	const Site& SiteOf(BaseKind kind)
	{
		for (const Site& s : SITES) if (s.kind == kind) return s;
		return SITES[0];
	}

	// 島の広さ（モデルと同じ）
	const float ISLAND_X0 = -420.0f, ISLAND_X1 = 120.0f, ISLAND_Z = 1400.0f;
	const float RUNWAY_HALF = 1250.0f;

	// ぶつかる建物（x0, x1, z0, z1, 高さ）
	struct Building { float x0, x1, z0, z1, h; };
	const Building BUILDINGS[] = {
		{ -410.0f, -362.0f, -1135.0f, -1085.0f, 16.0f }, { -410.0f, -362.0f, -985.0f, -935.0f, 16.0f },   // 格納庫
		{ -410.0f, -362.0f,  -835.0f,  -785.0f, 16.0f }, { -410.0f, -362.0f, -685.0f, -635.0f, 16.0f },
		{ -262.0f, -238.0f,  -467.0f,  -443.0f, 56.0f },   // 管制塔
		{ -395.0f, -345.0f,  -400.0f,  -250.0f, 14.0f },   // 兵舎
		{ -396.0f, -330.0f,  -186.0f,  -120.0f, 14.0f },   // 燃料のタンク
		{ -305.0f, -275.0f,  -175.0f,  -145.0f, 22.0f },   // レーダー
	};

	// 駐機している機体（東を向く）。地上を走る道（z = -900）は空けておく
	const float PARKED_X = -335.0f;
	const float PARKED_Z[] = { -1060.0f, -985.0f, -810.0f };
	const float GEAR_HEIGHT = 1.95f;

	// 遠いときは描かない（戦闘の間の重さを減らす）
	const float DRAW_RANGE = 16000.0f;
	const float PARKED_RANGE = 3000.0f;

}

// まわりの地形を置き、島の下のいちばん高い地面から、滑走路の高さを決める
void AirBase::InitLand(BaseKind kind)
{
	const Site& site = SiteOf(kind);
	m_hasLand = site.hasLand;
	float deck = SEA_DECK;
	if (m_hasLand) {
		// モデルの (site.x, site.z) が基地の真ん中に来るように置く。回すときは、モデルの中の向きが逆になるので、足す
		const float sign = site.turn ? 1.0f : -1.0f;
		m_land.InitPreviewAt(site.terrain, Vector3(BASE_WORLD.x + site.x * sign, 0.0f, BASE_WORLD.z + site.z * sign), site.turn);
		// 島の四角にかかる三角形の、いちばん高い頂点（三角形を全部見るので重い。ロードで 1 回だけ）
		std::vector<Vector3> tris;
		m_land.CollectTriangles(BASE_WORLD.x, BASE_WORLD.z, ISLAND_Z, tris);
		for (size_t i = 0; i + 2 < tris.size(); i += 3) {
			const Vector3& a = tris[i];
			const Vector3& b = tris[i + 1];
			const Vector3& c = tris[i + 2];
			const float x0 = (std::min)({ a.x, b.x, c.x }) - BASE_WORLD.x, x1 = (std::max)({ a.x, b.x, c.x }) - BASE_WORLD.x;
			const float z0 = (std::min)({ a.z, b.z, c.z }) - BASE_WORLD.z, z1 = (std::max)({ a.z, b.z, c.z }) - BASE_WORLD.z;
			if (x1 < ISLAND_X0 || x0 > ISLAND_X1 || z1 < -ISLAND_Z || z0 > ISLAND_Z) continue;   // 島にかからない
			deck = (std::max)(deck, (std::max)({ a.y, b.y, c.y }) + LAND_MARGIN);
		}
	}
	m_center = Vector3(BASE_WORLD.x, deck, BASE_WORLD.z);
}

void AirBase::InitForBattle(BaseKind kind)
{
	InitLand(kind);
	GroundField& field = GroundField::Get();
	field.ClearBoxes();
	const float cx = m_center.x, cz = m_center.z, deck = m_center.y;
	field.AddBox(cx + ISLAND_X0, cx + ISLAND_X1, cz - ISLAND_Z, cz + ISLAND_Z, deck);
	for (const Building& b : BUILDINGS) field.AddBox(cx + b.x0, cx + b.x1, cz + b.z0, cz + b.z1, deck + b.h);
	field.SetBaseZone(cx, cz, ZONE_HALF);
	InitModels();
}

void AirBase::InitForView(BaseKind kind)
{
	InitLand(kind);
	InitModels();
}

void AirBase::Update()
{
	if (m_hasLand) m_land.Update();
}

void AirBase::InitModels()
{
	m_model.Init(BASE_MODEL, nullptr, 0, enModelUpAxisY, /*影を落とす*/false, /*影を受ける*/true);
	m_model.SetPosition(m_center);
	m_model.Update();
	Quaternion east;
	east.SetRotationDegY(90.0f);
	for (int i = 0; i < PARKED; i++) {
		m_parked[i].Init(PLANE_MODEL, nullptr, 0, enModelUpAxisY, false, false);
		m_parkedGear[i].Init(GEAR_MODEL, nullptr, 0, enModelUpAxisY, false, false);
		for (ModelRender* m : { &m_parked[i], &m_parkedGear[i] }) {
			m->SetPosition(At(PARKED_X, GEAR_HEIGHT, PARKED_Z[i]));
			m->SetRotation(east);
			m->Update();
		}
	}
	m_inited = true;
}

void AirBase::Release()
{
	GroundField::Get().ClearBoxes();
	GroundField::Get().ClearBaseZone();
}

float AirBase::HeightAt(float x, float z) const
{
	const float bx = x - m_center.x, bz = z - m_center.z;
	return (bx >= ISLAND_X0 && bx <= ISLAND_X1 && bz >= -ISLAND_Z && bz <= ISLAND_Z) ? m_center.y : 0.0f;
}

float AirBase::RunwayEndZ() const
{
	return m_center.z + RUNWAY_HALF;
}

void AirBase::Draw(RenderContext& rc)
{
	if (!m_inited) return;
	if (m_hasLand) m_land.Draw(rc);   // 海は描かない（作戦の地形の海を使う）
	const float dist = (g_camera3D->GetPosition() - m_center).Length();
	if (dist > DRAW_RANGE) return;
	m_model.Draw(rc);
	if (dist > PARKED_RANGE) return;
	for (int i = 0; i < PARKED; i++) { m_parked[i].Draw(rc); m_parkedGear[i].Draw(rc); }
}
