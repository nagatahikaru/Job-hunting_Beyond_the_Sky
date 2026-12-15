#include "stdafx.h"
#include "CloudField.h"
#include "../../Object/Altitude.h"
#include <cmath>

namespace {
	// 32 ビットの値をよく混ぜる（近い番号どうしでも、まったく違う値になる）。マスの乱数の種に使う
	unsigned Mix(unsigned x)
	{
		x ^= x >> 16; x *= 0x7feb352du;
		x ^= x >> 15; x *= 0x846ca68bu;
		x ^= x >> 16;
		return x;
	}

	float Smooth(float t) { return t * t * (3.0f - 2.0f * t); }   // 0〜1 をなめらかに（境目を目立たなくする）

	// 雲の塊の種類ごとの形（数字はここで調整）
	const int   PUFFS_MIN = 6;          // 普通の雲：球の数 6〜11
	const float PUFFS_EXTRA = 6.0f;
	const float SPREAD_MIN = 600.0f;    // 普通の雲：広がり
	const float SPREAD_MAX = 1400.0f;
	const float R_MIN = 400.0f;         // 普通の雲：球の半径
	const float R_MAX = 900.0f;

	const int   BIG_PUFFS = 8;          // 大きな雲
	const float BIG_SPREAD = 2500.0f;
	const float BIG_R_MIN = 1500.0f;
	const float BIG_R_MAX = 2800.0f;

	const int   HIGH_PUFFS = 5;         // 高い所の薄い氷の雲（横に広く、球は小さめ）
	const float HIGH_SPREAD = 1800.0f;
	const float HIGH_R_MIN = 500.0f;
	const float HIGH_R_MAX = 1000.0f;

	const float CELL_SWEEP_INTERVAL = 1.0f;   // 使わないマスを片付ける間隔（秒）
}

CloudField& CloudField::Get()
{
	static CloudField instance;
	return instance;
}

void CloudField::Clear()
{
	m_volumes.clear();
	m_cells.clear();
	m_cellsEnabled = false;
	m_windX = m_windZ = 0.0f;
	m_areaHalf = DEFAULT_AREA_HALF;   // 嵐（StormField）と同じ範囲に戻す。置いた雨雲と嵐が、同じ境目で折り返すように
}

void CloudField::EnableCells(unsigned seed)
{
	m_cells.clear();
	m_seed = seed;
	m_windX = m_windZ = 0.0f;
	m_cellsEnabled = true;
}

void CloudField::Drift(float vx, float vz, float dt)
{
	// 置いた雲：範囲を出たら反対側から入ってくる（雲が消えてなくならないように）
	const float span = m_areaHalf * 2.0f;
	for (CloudVolume& v : m_volumes) {
		v.center.x += vx * dt;
		v.center.z += vz * dt;
		if (v.center.x >  m_areaHalf) v.center.x -= span;
		if (v.center.x < -m_areaHalf) v.center.x += span;
		if (v.center.z >  m_areaHalf) v.center.z -= span;
		if (v.center.z < -m_areaHalf) v.center.z += span;
	}

	// マスの雲：空気ごと流す（球は動かさず、ずらす量だけ増やす）
	m_windX += vx * dt;
	m_windZ += vz * dt;

	// 使わなくなったマスを片付ける（また近づけば、同じ雲を作り直せる）
	m_time += dt;
	m_sweepTimer += dt;
	if (m_sweepTimer >= CELL_SWEEP_INTERVAL) {
		m_sweepTimer = 0.0f;
		for (auto it = m_cells.begin(); it != m_cells.end();) {
			if (m_time - it->second.lastUsed > CELL_KEEP_TIME) it = m_cells.erase(it);
			else ++it;
		}
	}
}

float CloudField::DensityAt(const Vector3& p) const
{
	float best = 0.0f;
	ForEachVolumeNear(p, CELL_SIZE, [&](const CloudVolume& v) {
		const float dx = p.x - v.center.x;
		const float dy = p.y - v.center.y;
		const float dz = p.z - v.center.z;
		const float d2 = dx * dx + dy * dy + dz * dz;
		if (d2 >= v.radius * v.radius) return;

		const float t = 1.0f - std::sqrt(d2) / v.radius;    // 中心 = 1、表面 = 0
		const float dens = t * t * (3.0f - 2.0f * t);        // smoothstep：表面はふわっと薄く
		if (dens > best) best = dens;
	});
	return best;
}

bool CloudField::Nearest(const Vector3& p, float& outDistance, Vector3& outDir) const
{
	bool found = false;
	float bestDist = 0.0f;
	ForEachVolumeNear(p, CELL_SIZE * 2.0f, [&](const CloudVolume& v) {
		const float dx = v.center.x - p.x;
		const float dy = v.center.y - p.y;
		const float dz = v.center.z - p.z;
		const float len = std::sqrt(dx * dx + dy * dy + dz * dz);
		const float surface = len - v.radius;
		if (!found || surface < bestDist) {
			found = true;
			bestDist = surface;
			if (len > 0.0001f) outDir = Vector3(dx / len, dy / len, dz / len);
			else               outDir = Vector3(0.0f, 0.0f, 1.0f);
		}
	});
	outDistance = bestDist;
	return found;
}

void CloudField::AddStormCloud(const Vector3& center, float spread, int puffs, unsigned seed)
{
	Rng rng{ seed };
	AddCluster(center, puffs, spread, 500.0f, 1000.0f, rng);
}

void CloudField::Generate(unsigned seed, int numClusters, float areaHalf)
{
	Clear();
	m_areaHalf = areaHalf;
	Rng rng{ seed };

	// 動作確認用：スタート地点の近くに、必ず雲を1つ置く
	AddCluster(Vector3(-1200.0f, altitude::CRUISE - 200.0f, 1800.0f), 6, 500.0f, 350.0f, 600.0f, rng);

	// あとは、高度 CLOUD_MIN〜CLOUD_MAX（Altitude.h）にランダムな雲の塊を散らす
	for (int i = 0; i < numClusters; i++) {
		const Vector3 c(
			rng.Range(-areaHalf, areaHalf),
			rng.Range(altitude::CLOUD_MIN, altitude::CLOUD_MAX),
			rng.Range(-areaHalf, areaHalf));
		const int   puffs = PUFFS_MIN + static_cast<int>(rng.Range(0.0f, PUFFS_EXTRA));
		const float spread = rng.Range(SPREAD_MIN, SPREAD_MAX);
		AddCluster(c, puffs, spread, R_MIN, R_MAX, rng);
	}
}

void CloudField::AppendCluster(std::vector<CloudVolume>& out, const Vector3& c, int n, float spread, float rMin, float rMax, Rng& rng)
{
	for (int i = 0; i < n; i++) {
		const Vector3 pos(
			c.x + rng.Range(-spread, spread),
			c.y + rng.Range(-spread * 0.25f, spread * 0.25f),   // 横に広く、縦には薄く
			c.z + rng.Range(-spread, spread));
		out.push_back({ pos, rng.Range(rMin, rMax) });
	}
}

void CloudField::AddBigClouds(unsigned seed, int count, float areaHalf)
{
	Rng rng{ seed };
	for (int i = 0; i < count; i++) {
		const Vector3 c(
			rng.Range(-areaHalf, areaHalf),
			rng.Range(altitude::CLOUD_MIN, altitude::CLOUD_MAX),
			rng.Range(-areaHalf, areaHalf));
		AddCluster(c, BIG_PUFFS, BIG_SPREAD, BIG_R_MIN, BIG_R_MAX, rng);
	}
}

// ---- マスの雲 ----

unsigned CloudField::CellSeed(int ix, int iz, unsigned salt) const
{
	// 同じ (ix, iz, salt) なら、いつでも同じ値。番号を混ぜてから使う
	return Mix(m_seed ^ Mix(static_cast<unsigned>(ix) * 0x9E3779B1u ^ Mix(static_cast<unsigned>(iz) + salt * 0x85EBCA77u)));
}

float CloudField::Cloudiness(int ix, int iz) const
{
	// 地域（REGION_CELLS マス四方）の角ごとに乱数で雲の多さを決め、その間をなめらかにつなぐ（値ノイズ）
	const float fx = static_cast<float>(ix) / REGION_CELLS;
	const float fz = static_cast<float>(iz) / REGION_CELLS;
	const int rx = static_cast<int>(std::floor(fx));
	const int rz = static_cast<int>(std::floor(fz));
	const float tx = Smooth(fx - rx);
	const float tz = Smooth(fz - rz);
	auto corner = [&](int x, int z) { return (Mix(CellSeed(x, z, 7u)) & 0xFFFF) / 65535.0f; };
	const float a = corner(rx, rz),     b = corner(rx + 1, rz);
	const float c = corner(rx, rz + 1), d = corner(rx + 1, rz + 1);
	const float v = (a + (b - a) * tx) + ((c + (d - c) * tx) - (a + (b - a) * tx)) * tz;
	// 少しだけ極端に：はっきり晴れた地域と、雲の多い地域ができる
	const float s = Smooth(v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v));
	return s;
}

void CloudField::BuildCell(int ix, int iz, std::vector<CloudVolume>& out) const
{
	Rng rng{ CellSeed(ix, iz, 1u) };
	const float x0 = ix * CELL_SIZE;
	const float z0 = iz * CELL_SIZE;

	// 雲の多さ：地域の値。開始地点の近くは減らして、戦い始めの視界を空ける
	float cloudiness = Cloudiness(ix, iz);
	const float cx = x0 + CELL_SIZE * 0.5f;
	const float cz = z0 + CELL_SIZE * 0.5f;
	if (std::sqrt(cx * cx + cz * cz) < START_CLEAR_RADIUS) cloudiness *= START_CLEAR_MUL;

	// 普通の雲（積雲）：CLOUD_MIN〜CLOUD_MAX の高さ。雲の多い地域ほど、塊が多い
	const int clusters = static_cast<int>(cloudiness * CELL_CLUSTERS_MAX + rng.Next01());
	for (int i = 0; i < clusters; i++) {
		const Vector3 c(x0 + rng.Range(0.0f, CELL_SIZE), rng.Range(altitude::CLOUD_MIN, altitude::CLOUD_MAX), z0 + rng.Range(0.0f, CELL_SIZE));
		const int   puffs = PUFFS_MIN + static_cast<int>(rng.Range(0.0f, PUFFS_EXTRA));
		const float spread = rng.Range(SPREAD_MIN, SPREAD_MAX);
		AppendCluster(out, c, puffs, spread, R_MIN, R_MAX, rng);
	}

	// 大きな雲：雲の多い地域ほど出やすい
	if (rng.Next01() < cloudiness * BIG_CLOUD_CHANCE) {
		const Vector3 c(x0 + rng.Range(0.0f, CELL_SIZE), rng.Range(altitude::CLOUD_MIN, altitude::CLOUD_MAX), z0 + rng.Range(0.0f, CELL_SIZE));
		AppendCluster(out, c, BIG_PUFFS, BIG_SPREAD, BIG_R_MIN, BIG_R_MAX, rng);
	}

	// 高い所の薄い氷の雲（巻雲）：晴れた地域にも少し出る。CLOUD_ICE_MAX より上なので、長く居ると機体が傷む
	if (rng.Next01() < HIGH_CLOUD_CHANCE * (0.5f + 0.5f * cloudiness)) {
		const Vector3 c(x0 + rng.Range(0.0f, CELL_SIZE), rng.Range(HIGH_CLOUD_MIN, HIGH_CLOUD_MAX), z0 + rng.Range(0.0f, CELL_SIZE));
		AppendCluster(out, c, HIGH_PUFFS, HIGH_SPREAD, HIGH_R_MIN, HIGH_R_MAX, rng);
	}
}

const std::vector<CloudVolume>& CloudField::GetCell(int ix, int iz) const
{
	const int64_t key = CellKey(ix, iz);
	auto it = m_cells.find(key);
	if (it == m_cells.end()) {
		Cell cell;
		BuildCell(ix, iz, cell.volumes);   // 初めて近づいたマス：番号から雲を作る（何度作っても同じ雲）
		it = m_cells.emplace(key, std::move(cell)).first;
	}
	it->second.lastUsed = m_time;
	return it->second.volumes;
}
