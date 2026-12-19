#include "stdafx.h"
#include "Terrain.h"
#include "GroundField.h"
#include "../Actor/Aircraft.h"
#include "../PauseFlag.h"
#include <algorithm>

namespace {
	// 山・町のモデルの倍率。1.0 = 書き出したまま（山は ±787km、頂上 128km。町は ±236km、ビルは 16km）。
	// tkm は m の 39.37 倍で出ているので、0.0254 にすると 1 単位 = 1 m（本物の大きさ）になる。
	// 戦闘機も本物の大きさ（全長 19 m。ModelProfile.cpp）にしたので、地形も本物の大きさにそろえた。
	// 前は機体が 1.1 km もあったため、地形を横 0.1・高さ 0.04 に広げてごまかしていた（機体と地形の比が、現実の約 58 分の 1 だった）。
	const float TERRAIN_SCALE = 0.0254f;          // 本物の大きさ（1 単位 = 1 m）：山 ±20km・頂上 約 3.0km、町 ±6km・ビル 約 410m
	const float TERRAIN_HEIGHT_SCALE = 0.0254f;   // 横と同じ（形をゆがめない）
	// 町だけは、高さを 1.6 倍にして、ビルを大きくする（作業表 No.41。ビル 約 410 m → 約 650 m）。
	// 市街地戦は低く飛ぶ（Game の CITY_ALTITUDE）ので、ビルの間を抜ける戦いになる
	// 12/14：町をまるごと 1.5 倍にした（横 ±6 km → ±9 km、ビルの間も 1.5 倍）。高さは 1.6 x 1.5 = 2.4 倍で、形の比は前と同じ（いちばん高いビル 約 650 m → 約 985 m）
	// 12/15：さらに 2 倍にした（戦闘機と比べて建物が小さく見えたため）。横 ±18 km、いちばん高いビル 約 1,970 m
	const float CITY_SIZE_MUL = 3.0f;     // 町の横の倍率（作戦空域も、この広さの 80% になる）
	const float CITY_HEIGHT_MUL = 4.8f;
	float HeightScaleFor(TerrainType type) { return TERRAIN_HEIGHT_SCALE * (type == TerrainType::City ? CITY_HEIGHT_MUL : 1.0f); }
	float WidthScaleFor(TerrainType type) { return TERRAIN_SCALE * (type == TerrainType::City ? CITY_SIZE_MUL : 1.0f); }   // 横（x・z）の倍率

	// 海の広さの倍率。海は平らな板なので、広げると飛べる領域が広がる（元は ±1180km、5 倍で ±5900km）。
	const float SEA_SCALE = 5.0f;

	// 機体の中心が地面からこれより低くなったら、墜落（m）
	const float CRASH_MARGIN = 3.0f;

	// 出撃位置：地形のこの場所（モデルの XY）が、ワールドの原点になるように地形をずらす。
	// 低い海岸から、山が前方（+Z）にそびえる向きに選んである。新しい種類は、ここに 1 行足す。
	// 山・町・山と町・海岸・内陸は、どれも make_maps.ps1 / make_terrain.ps1 で作った 1 枚の地形モデル
	// （真ん中が (0, 0)、モデルの y は南向き、単位は m の 39.37 倍）。なので「真ん中から南へ何 m」を TERRAIN_SCALE で割って書く。
	struct SpawnPoint {
		TerrainType type;
		float modelX, modelY;
	};
	const SpawnPoint SPAWN_POINTS[] = {
		// 山：島の南の海岸線の上（真ん中から南へ 14.5 km）。前（北）に川の谷と、頂上 約 3 km の山なみ。後ろ（南）が海
		{ TerrainType::Mountain,        0.0f, 14500.0f / TERRAIN_SCALE },
		// 町：南の海辺の緑地（実行時の大きさで、真ん中から南へ 12 km。12/15 に町を 2 倍にしたので、6 km から同じ緑地の場所へ直した）。前（北）に川と橋、その先に都心の高いビル。後ろ（南）が港と海。
		// 町は横を CITY_SIZE_MUL 倍にして置くので、モデルの位置は 12000 m ÷ CITY_SIZE_MUL（町の倍率を変えたら、この m も同じだけ変える）
		{ TerrainType::City,            0.0f, 12000.0f / CITY_SIZE_MUL / TERRAIN_SCALE },
		// 山と町：南の海岸線の上（真ん中から南へ 15 km）。前（北）に、谷の平地の町（約 6 km 先）と、その奥の山
		{ TerrainType::MountainCity,    0.0f, 15000.0f / TERRAIN_SCALE },
		// 海岸：海岸線の上（真ん中から南へ 3 km）。前（北）に浜・丘・山、後ろ（南）が海。
		// 内陸：真ん中から南へ 8 km の平地。前と左右に、山・谷・平地が広がる
		{ TerrainType::Coast,           0.0f, 3000.0f / TERRAIN_SCALE },
		{ TerrainType::Inland,          0.0f, 8000.0f / TERRAIN_SCALE },
	};

	// 陸のモデル（Terrain::MODEL_KINDS と同じ順）と、真ん中から端までの長さ（モデルの単位。tkm の頂点の範囲から測った値）
	// 海岸・内陸のモデルは、山と同じ ±20 km（787401.6 x 0.0254 = 20000 m）
	enum LandModel { MODEL_MOUNTAIN = 0, MODEL_CITY = 1, MODEL_MOUNTAIN_CITY = 2, MODEL_COASTLINE = 3, MODEL_INLAND = 4 };
	const char* const MODEL_PATHS[] = {
		"Assets/modelData/mountain.tkm", "Assets/modelData/city.tkm", "Assets/modelData/mountain_city.tkm",
		"Assets/modelData/coastline.tkm", "Assets/modelData/inland.tkm" };
	const float MODEL_HALF[] = { 787401.6f, 236220.5f, 787401.6f, 787401.6f, 787401.6f };

	// 内陸では、モデルの外（地図の外の海）も、この高さ（m）の陸として答える。
	// こうすると、船（FLEET STRIKE）は「海が無い」と判断され、地図の外の海には出ずに、代わりに戦闘機が出る
	const float INLAND_OUTSIDE_HEIGHT = 1.0f;

	// 出撃位置（SPAWN_POINTS）を原点にしたときの、モデルの真ん中のワールドの位置
	Vector3 SpawnCenter(TerrainType type)
	{
		for (const SpawnPoint& sp : SPAWN_POINTS) {
			if (sp.type == type) return Vector3(-sp.modelX * WidthScaleFor(type), 0.0f, sp.modelY * WidthScaleFor(type));   // モデル (x, y, z) -> ワールド (x, z, -y)
		}
		return Vector3::Zero;
	}

	struct TileDef { int model; float dx, dz; };
	// 種類ごとの、陸の並べ方（新しい種類は、ここに足す）。出撃は原点
	int LayoutFor(TerrainType type, TileDef* out)
	{
		int n = 0;
		auto add = [&](int model, const Vector3& c) { out[n++] = { model, c.x, c.z }; };
		switch (type) {
		case TerrainType::Mountain:     add(MODEL_MOUNTAIN, SpawnCenter(TerrainType::Mountain)); break;
		case TerrainType::City:         add(MODEL_CITY, SpawnCenter(TerrainType::City)); break;
		case TerrainType::MountainCity: add(MODEL_MOUNTAIN_CITY, SpawnCenter(TerrainType::MountainCity)); break;
		// 海岸：1 枚の海岸のモデル。南（後ろ）が海なので、船は後ろの海に出る
		case TerrainType::Coast:        add(MODEL_COASTLINE, SpawnCenter(TerrainType::Coast)); break;
		// 内陸：1 枚の内陸のモデル（海は無い。まわりを山なみが囲む）
		case TerrainType::Inland:       add(MODEL_INLAND, SpawnCenter(TerrainType::Inland)); break;
		default: break;   // 海だけ
		}
		return n;
	}
}

Terrain::~Terrain()
{
	for (TerrainHeight& h : m_heights) GroundField::Get().ClearSource(&h);   // 消えたあとの表を、指したままにしない
	GroundField::Get().ClearFloor(this);   // 内陸で決めた「外の高さ」も外す（自分が決めたときだけ外れる）
}

float Terrain::HeightAt(float x, float z) const
{
	if (GroundField::Get().InBaseZone(x, z)) return GroundField::Get().BoxHeightAt(x, z);   // 基地の区域：島と建物だけ
	float h = 0.0f;   // 海面
	for (int i = 0; i < m_tileCount; i++) {
		const Tile& t = m_tiles[i];
		h = (std::max)(h, m_heights[t.model].HeightAt(x - t.dx, z - t.dz));
	}
	return (std::max)(h, GroundField::Get().BoxHeightAt(x, z));   // 基地の島と建物も、ぶつかる
}

void Terrain::CollectTriangles(float x, float z, float radius, std::vector<Vector3>& out) const
{
	const float hs = WidthScaleFor(m_type), vs = HeightScaleFor(m_type);
	for (int i = 0; i < m_tileCount; i++) {
		const Tile& tile = m_tiles[i];
		TkmFile* tkm = g_engine->GetTkmFileFromBank(MODEL_PATHS[tile.model]);   // 描くために読み込んだモデルを、そのまま使う
		if (tkm == nullptr) continue;
		const float turn = m_turnAround ? -1.0f : 1.0f;   // 180 度回したときは、横と奥行の向きが逆
		auto world = [&](const Vector3& p) { return Vector3(p.x * hs * turn + tile.dx, p.z * vs, -p.y * hs * turn + tile.dz); };   // モデルは X 軸まわりに -90 度回して置いてある
		auto add = [&](const Vector3& ma, const Vector3& mb, const Vector3& mc) {
			const Vector3 a = world(ma), b = world(mb), c = world(mc);
			if ((std::max)({ a.x, b.x, c.x }) < x - radius || (std::min)({ a.x, b.x, c.x }) > x + radius) return;
			if ((std::max)({ a.z, b.z, c.z }) < z - radius || (std::min)({ a.z, b.z, c.z }) > z + radius) return;
			out.push_back(a); out.push_back(b); out.push_back(c);
		};
		for (const auto& mesh : tkm->GetMeshParts()) {
			const auto& v = mesh.vertexBuffer;
			for (const auto& ib : mesh.indexBuffer32Array)
				for (size_t k = 0; k + 2 < ib.indices.size(); k += 3) add(v[ib.indices[k]].pos, v[ib.indices[k + 1]].pos, v[ib.indices[k + 2]].pos);
			for (const auto& ib : mesh.indexBuffer16Array)
				for (size_t k = 0; k + 2 < ib.indices.size(); k += 3) add(v[ib.indices[k]].pos, v[ib.indices[k + 1]].pos, v[ib.indices[k + 2]].pos);
		}
	}
}

void Terrain::Init(TerrainType type)
{
	InitCommon(type, true);
}

void Terrain::InitPreview(TerrainType type)
{
	InitCommon(type, false);
}

void Terrain::InitPreviewAt(TerrainType type, const Vector3& center, bool turnAround)
{
	InitCommon(type, false, center - SpawnCenter(type), false);   // LayoutFor が足す「出撃位置を原点にするずれ」を、先に引いておく
	m_turnAround = turnAround;
	if (!turnAround) return;
	Quaternion half;
	half.SetRotationDegY(180.0f);
	for (int i = 0; i < m_tileCount; i++) m_lands[i].SetRotation(half);
}

void Terrain::InitCommon(TerrainType type, bool withHeight, const Vector3& shift, bool withSea)
{
	m_type = type;
	m_landVisible = true;
	m_turnAround = false;

	// 海：原点を中心に敷く（モデルは Z-up。影は落とさず、受けるだけ）
	// モデルは Z-up で、X 軸まわりに回して置くので、ワールドの (横, 高さ, 奥行) = モデルの (x, z, y)
	const Vector3 scale(WidthScaleFor(type), HeightScaleFor(type), WidthScaleFor(type));
	if (withSea) m_sea.Init(SEA_SCALE);   // 波打つ海（SeaSurface）。位置は原点、大きさは SEA_SCALE 倍

	for (TerrainHeight& h : m_heights) { GroundField::Get().ClearSource(&h); h.Clear(); }
	if (withHeight) GroundField::Get().SetSource(nullptr);   // 高さの表は、下で陸を並べるたびに窓口に登録する（AI・HUD が使う）
	if (withHeight) {
		if (type == TerrainType::Inland) GroundField::Get().SetFloor(INLAND_OUTSIDE_HEIGHT, this);   // 内陸：地図の外も陸として答える
		else GroundField::Get().ClearFloor(nullptr);   // ほかの種類：外は海（高さ 0）
	}

	// 陸を並べる（出撃位置がワールドの原点に来るように、陸をずらしてある。雲・嵐・編隊は原点のまわりに作ってあるため）
	TileDef defs[MAX_TILES];   // ずらすので、const にしない
	m_tileCount = LayoutFor(type, defs);
	m_hasLand = m_tileCount > 0;
	if (!m_hasLand) return;

	bool built[MODEL_KINDS] = {};
	float minX = 1e9f, maxX = -1e9f, minZ = 1e9f, maxZ = -1e9f;
	for (int i = 0; i < m_tileCount; i++) {
		TileDef& d = defs[i];
		d.dx += shift.x;   // 基地の地形は、作戦から離れた場所へずらして置く
		d.dz += shift.z;
		m_tiles[i] = { d.model, d.dx, d.dz };
		m_lands[i].Init(MODEL_PATHS[d.model], nullptr, 0, enModelUpAxisZ, false, true);
		m_lands[i].SetPosition({ d.dx, 0.0f, d.dz });   // モデルの真ん中 (0, 0) を置く場所
		m_lands[i].SetScale(scale);
		// 高さの表は、モデルごとに 1 回だけ（真ん中を原点にして）作り、並べた場所の数だけずらして登録する
		if (withHeight) {
			if (!built[d.model]) { m_heights[d.model].Build(MODEL_PATHS[d.model], WidthScaleFor(type), HeightScaleFor(type), 0.0f, 0.0f); built[d.model] = true; }
			GroundField::Get().AddSource(&m_heights[d.model], d.dx, d.dz);
		}
		const float half = MODEL_HALF[d.model] * WidthScaleFor(type);
		minX = (std::min)(minX, d.dx - half); maxX = (std::max)(maxX, d.dx + half);
		minZ = (std::min)(minZ, d.dz - half); maxZ = (std::max)(maxZ, d.dz + half);
	}
	m_center = Vector3((minX + maxX) * 0.5f, 0.0f, (minZ + maxZ) * 0.5f);   // 並べた陸の全体の真ん中
	m_halfSize = (std::max)(maxX - minX, maxZ - minZ) * 0.5f;
}

void Terrain::Update()
{
	m_sea.Update(g_gameTime->GetFrameDeltaTime());
	for (int i = 0; i < m_tileCount; i++) m_lands[i].Update();
}

void Terrain::Draw(RenderContext& rc)
{
	m_sea.Draw();
	if (!m_landVisible) return;
	for (int i = 0; i < m_tileCount; i++) m_lands[i].Draw(rc);
}

void Terrain::CrashAircraft()
{
	if (pauseflag::IsPaused()) return;
	for (Aircraft* a : Aircraft::GetAll()) {
		if (a->IsDead() || a->IsShip() || a->IsTakingOff()) continue;   // 地上にいる・浮いたばかりの自機は、墜落ではない   // 船は海面を走る（作業表 No.42）
		const Vector3 p = a->GetPosition();
		if (p.y <= HeightAt(p.x, p.z) + CRASH_MARGIN) a->Crash();   // 海面は高さ 0 なので、海も同じ判定
	}
}
