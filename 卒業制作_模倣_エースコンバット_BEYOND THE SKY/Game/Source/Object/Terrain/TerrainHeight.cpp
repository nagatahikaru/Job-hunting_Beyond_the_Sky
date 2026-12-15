#include "stdafx.h"
#include "TerrainHeight.h"
#include <algorithm>
#include <cmath>

namespace {
	const int GRID_SIZE = 512;   // 格子の一辺。山（横 0.1 倍で ±79km）で 1 マス約 300m、町（±24km）で約 90m

	// モデル（Z-up）の座標 -> ワールド。モデルは X 軸まわりに -90 度回して置かれる：(x, y, z) -> (x, z, -y)
	void ToWorld(const Vector3& p, float hScale, float vScale, float offX, float offZ, float out[3])
	{
		out[0] = p.x * hScale + offX;
		out[1] = p.z * vScale;
		out[2] = -p.y * hScale + offZ;
	}
}

void TerrainHeight::Clear()
{
	m_cells.clear();
	m_size = 0;
}

bool TerrainHeight::Build(const char* tkmPath, float hScale, float vScale, float offsetX, float offsetZ)
{
	Clear();
	TkmFile tkm;
	if (!tkm.Load(tkmPath, false, false, true)) return false;   // テクスチャは要らない

	// ワールドに直した頂点と、三角形の並びを集める
	std::vector<float> verts;
	std::vector<uint32_t> tris;
	for (const auto& mesh : tkm.GetMeshParts()) {
		const uint32_t base = static_cast<uint32_t>(verts.size() / 3);
		for (const auto& v : mesh.vertexBuffer) {
			float w[3];
			ToWorld(v.pos, hScale, vScale, offsetX, offsetZ, w);
			verts.insert(verts.end(), w, w + 3);
		}
		for (const auto& ib : mesh.indexBuffer32Array) for (uint32_t i : ib.indices) tris.push_back(base + i);
		for (const auto& ib : mesh.indexBuffer16Array) for (uint16_t i : ib.indices) tris.push_back(base + i);
	}
	if (verts.empty() || tris.size() < 3) return false;

	// 範囲（上から見た四角）
	float minX = verts[0], maxX = verts[0], minZ = verts[2], maxZ = verts[2];
	for (size_t i = 0; i < verts.size(); i += 3) {
		minX = (std::min)(minX, verts[i]);     maxX = (std::max)(maxX, verts[i]);
		minZ = (std::min)(minZ, verts[i + 2]); maxZ = (std::max)(maxZ, verts[i + 2]);
	}
	m_size = GRID_SIZE;
	m_minX = minX;
	m_minZ = minZ;
	m_cellSize = (std::max)(maxX - minX, maxZ - minZ) / static_cast<float>(m_size);
	m_cells.assign(static_cast<size_t>(m_size) * m_size, 0.0f);   // 何も無い所は海面（0）

	// 頂点の高さを入れる（細い物を取りこぼさないため）
	for (size_t i = 0; i < verts.size(); i += 3) {
		const int ix = (std::min)(m_size - 1, (std::max)(0, static_cast<int>((verts[i] - m_minX) / m_cellSize)));
		const int iz = (std::min)(m_size - 1, (std::max)(0, static_cast<int>((verts[i + 2] - m_minZ) / m_cellSize)));
		float& c = m_cells[static_cast<size_t>(iz) * m_size + ix];
		c = (std::max)(c, verts[i + 1]);
	}
	// 三角形の面の高さを入れる
	for (size_t t = 0; t + 2 < tris.size(); t += 3) {
		Rasterize(&verts[tris[t] * 3], &verts[tris[t + 1] * 3], &verts[tris[t + 2] * 3]);
	}
	return true;
}

// 三角形の上に中心がある格子に、その場所の面の高さを入れる（重なったら高い方）
void TerrainHeight::Rasterize(const float* a, const float* b, const float* c)
{
	const float minX = (std::min)({ a[0], b[0], c[0] }), maxX = (std::max)({ a[0], b[0], c[0] });
	const float minZ = (std::min)({ a[2], b[2], c[2] }), maxZ = (std::max)({ a[2], b[2], c[2] });
	const int ix0 = (std::max)(0, static_cast<int>((minX - m_minX) / m_cellSize));
	const int ix1 = (std::min)(m_size - 1, static_cast<int>((maxX - m_minX) / m_cellSize));
	const int iz0 = (std::max)(0, static_cast<int>((minZ - m_minZ) / m_cellSize));
	const int iz1 = (std::min)(m_size - 1, static_cast<int>((maxZ - m_minZ) / m_cellSize));

	const float det = (b[2] - c[2]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[2] - c[2]);
	if (std::fabs(det) < 1e-6f) return;   // 真上から見て線になる三角形（壁）は、頂点の高さに任せる

	for (int iz = iz0; iz <= iz1; iz++) {
		for (int ix = ix0; ix <= ix1; ix++) {
			const float px = m_minX + (ix + 0.5f) * m_cellSize;
			const float pz = m_minZ + (iz + 0.5f) * m_cellSize;
			const float l0 = ((b[2] - c[2]) * (px - c[0]) + (c[0] - b[0]) * (pz - c[2])) / det;
			const float l1 = ((c[2] - a[2]) * (px - c[0]) + (a[0] - c[0]) * (pz - c[2])) / det;
			const float l2 = 1.0f - l0 - l1;
			if (l0 < 0.0f || l1 < 0.0f || l2 < 0.0f) continue;
			const float h = l0 * a[1] + l1 * b[1] + l2 * c[1];
			float& cell = m_cells[static_cast<size_t>(iz) * m_size + ix];
			cell = (std::max)(cell, h);
		}
	}
}

float TerrainHeight::CellAt(int ix, int iz) const
{
	ix = (std::min)(m_size - 1, (std::max)(0, ix));
	iz = (std::min)(m_size - 1, (std::max)(0, iz));
	return m_cells[static_cast<size_t>(iz) * m_size + ix];
}

float TerrainHeight::HeightAt(float worldX, float worldZ) const
{
	if (m_cells.empty()) return 0.0f;
	const float gx = (worldX - m_minX) / m_cellSize - 0.5f;   // マスの中心を基準にした位置
	const float gz = (worldZ - m_minZ) / m_cellSize - 0.5f;
	if (gx < -1.0f || gz < -1.0f || gx > m_size || gz > m_size) return 0.0f;   // 表の外
	const int ix = static_cast<int>(std::floor(gx));
	const int iz = static_cast<int>(std::floor(gz));
	const float fx = gx - ix, fz = gz - iz;
	const float h0 = CellAt(ix, iz) * (1.0f - fx) + CellAt(ix + 1, iz) * fx;
	const float h1 = CellAt(ix, iz + 1) * (1.0f - fx) + CellAt(ix + 1, iz + 1) * fx;
	return (std::max)(0.0f, h0 * (1.0f - fz) + h1 * fz);
}
