#include "stdafx.h"
#include "GroundField.h"
#include "TerrainHeight.h"
#include <algorithm>

namespace {
	const int   LOOKAHEAD_STEPS = 6;      // 先を調べる回数（0 秒後から）
	const float LOOKAHEAD_STEP_SEC = 1.0f; // 調べる間隔（秒）
}

GroundField& GroundField::Get()
{
	static GroundField s_instance;
	return s_instance;
}

void GroundField::ClearSource(const TerrainHeight* source)
{
	m_sources.erase(std::remove_if(m_sources.begin(), m_sources.end(),
		[source](const Source& s) { return s.height == source; }), m_sources.end());
}

float GroundField::HeightAt(float x, float z) const
{
	if (InBaseZone(x, z)) return BoxHeightAt(x, z);   // 基地の区域：島と建物だけ（まわりは海）
	float h = m_floor;   // 海面（内陸では、地図の外も陸）
	for (const Source& s : m_sources) h = (std::max)(h, s.height->HeightAt(x - s.dx, z - s.dz));
	return (std::max)(h, BoxHeightAt(x, z));
}

float GroundField::BoxHeightAt(float x, float z) const
{
	float h = 0.0f;
	for (const Box& b : m_boxes) {
		if (x >= b.minX && x <= b.maxX && z >= b.minZ && z <= b.maxZ) h = (std::max)(h, b.top);
	}
	return h;
}

float GroundField::MinClearanceAhead(const Vector3& pos, const Vector3& forward, float speed) const
{
	float minClearance = pos.y - HeightAt(pos.x, pos.z);
	for (int i = 1; i < LOOKAHEAD_STEPS; i++) {
		const Vector3 q = pos + forward * (speed * LOOKAHEAD_STEP_SEC * static_cast<float>(i));
		minClearance = (std::min)(minClearance, q.y - HeightAt(q.x, q.z));
	}
	return minClearance;
}

float GroundField::MaxHeightAround(float x, float z, float radius, float step) const
{
	if (m_sources.empty() && m_boxes.empty()) return m_floor;   // 海だけ
	if (step < 1.0f) step = 1.0f;
	float best = HeightAt(x, z);
	for (float dz = -radius; dz <= radius; dz += step) {
		for (float dx = -radius; dx <= radius; dx += step) {
			if (dx * dx + dz * dz > radius * radius) continue;   // 円の中だけ
			best = (std::max)(best, HeightAt(x + dx, z + dz));
		}
	}
	return best;
}

float GroundField::MaxHeightAlong(const Vector3& pos, const Vector3& dir, float distance, float step) const
{
	if (m_sources.empty() && m_boxes.empty()) return m_floor;
	if (step < 1.0f) step = 1.0f;
	Vector3 flat(dir.x, 0.0f, dir.z);            // 水平の向き
	if (flat.Length() < 0.01f) return HeightAt(pos.x, pos.z);   // 真上・真下を向いている：足元だけ
	flat.Normalize();
	float best = HeightAt(pos.x, pos.z);
	for (float d = step; d <= distance; d += step) {
		best = (std::max)(best, HeightAt(pos.x + flat.x * d, pos.z + flat.z * d));
	}
	return best;
}
