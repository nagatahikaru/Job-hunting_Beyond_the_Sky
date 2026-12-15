#include "stdafx.h"
#include "StormField.h"
#include <cmath>
#include <random>
#include <algorithm>

StormField& StormField::Get()
{ static StormField s; return s; }

void StormField::Add(float x, float z, float radius)
{
	StormCell c;
	c.center = Vector3(x, 0.0f, z);
	c.radius = radius;
	m_cells.push_back(c);
}

void StormField::Generate(unsigned int seed, int numCells, float areaHalf)
{
	m_cells.clear();
	m_areaHalf = areaHalf;
	std::mt19937 rng(seed);
	std::uniform_real_distribution<float> pos(-areaHalf, areaHalf);
	std::uniform_real_distribution<float> rad(2500.0f, 4500.0f);
	Add(4000.0f, 2500.0f, 3500.0f);
	for (int i = 1; i < numCells; i++) Add(pos(rng), pos(rng), rad(rng));
}

void StormField::Drift(float vx, float vz, float dt)
{
	for (StormCell& c : m_cells) {
		c.center.x += vx * dt;
		c.center.z += vz * dt;
		if (c.center.x > m_areaHalf)  c.center.x -= 2.0f * m_areaHalf;
		if (c.center.x < -m_areaHalf) c.center.x += 2.0f * m_areaHalf;
		if (c.center.z > m_areaHalf)  c.center.z -= 2.0f * m_areaHalf;
		if (c.center.z < -m_areaHalf) c.center.z += 2.0f * m_areaHalf;
	}
}

float StormField::CoverageAt(const Vector3& p) const
{
	float best = 0.0f;
	for (const StormCell& c : m_cells) {
		const float dx = p.x - c.center.x;
		const float dz = p.z - c.center.z;
		const float d = std::sqrt(dx * dx + dz * dz);
		if (d >= c.radius) continue;
		float t = (1.0f - d / c.radius) / 0.35f;      // 縁から 35% 内側で 1 になる
		t = (std::min)(1.0f, t);
		const float s = t * t * (3.0f - 2.0f * t);    // なめらかに
		best = (std::max)(best, s);
	}
	return best;
}

bool StormField::NearestEdgeDistance(const Vector3& p, float& outEdgeDistance) const
{
	if (m_cells.empty()) return false;
	float best = 1.0e30f;
	for (const StormCell& c : m_cells) {
		const float dx = p.x - c.center.x;
		const float dz = p.z - c.center.z;
		best = (std::min)(best, std::sqrt(dx * dx + dz * dz) - c.radius);
	}
	outEdgeDistance = best;
	return true;
}
