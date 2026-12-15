#include "stdafx.h"
#include "GlobalStorm.h"
#include <cmath>
#include <algorithm>
#include "../Cloud/CloudField.h"
#include "../../Object/Altitude.h"

namespace {
	// 各段階の長さ（秒）。Phase の並び（Idle, Forming, Mature, Dissipating）と同じ順
	const float PHASE_TIME[] = { 0.0f, 40.0f, 120.0f, 40.0f };

	const float RADIUS = 40000.0f;       // 嵐の半径（ステージ全体を覆う大きさ）
	const float EDGE_MIN = 0.6f;         // 嵐の縁での雨の割合（中心は 1。縁でも降り続ける）
	const float OWN_SPEED = 40.0f;       // 風とは別の、嵐自身の流れの速さ
	const float OWN_HEADING_DEG = 45.0f; // 嵐自身の流れの向き（0 = +Z、90 = +X）

	// 発生時に置く雨雲：ステージ全体に、格子状に置く
	const int   CLOUD_GRID = 3;          // 一辺の数（3 × 3 = 9 か所）
	const float CLOUD_AREA = 10000.0f;   // 置く範囲（±）
	const float CLOUD_SPREAD = 3000.0f;  // 1 か所の雲の広がり
	const int   CLOUD_PUFFS = 8;         // 1 か所の雲の球の数
}

GlobalStorm& GlobalStorm::Get()
{
	static GlobalStorm s;
	return s;
}

void GlobalStorm::Start(const Vector3& center, unsigned seed)
{
	if (IsActive()) return;

	m_center = center;
	m_cloudBase = CloudField::Get().Count();
	for (int ix = 0; ix < CLOUD_GRID; ix++) {
		for (int iz = 0; iz < CLOUD_GRID; iz++) {
			const float fx = CLOUD_GRID > 1 ? static_cast<float>(ix) / (CLOUD_GRID - 1) * 2.0f - 1.0f : 0.0f;
			const float fz = CLOUD_GRID > 1 ? static_cast<float>(iz) / (CLOUD_GRID - 1) * 2.0f - 1.0f : 0.0f;
			const Vector3 c(fx * CLOUD_AREA, altitude::STORM_CLOUD, fz * CLOUD_AREA);
			CloudField::Get().AddStormCloud(c, CLOUD_SPREAD, CLOUD_PUFFS, seed + static_cast<unsigned>(ix * CLOUD_GRID + iz));
		}
	}

	m_phase = Phase::Forming;
	m_time = 0.0f;
	m_strength = 0.0f;
}

void GlobalStorm::NextPhase()
{
	m_time = 0.0f;
	if (m_phase == Phase::Forming)         m_phase = Phase::Mature;
	else if (m_phase == Phase::Mature)     m_phase = Phase::Dissipating;
	else if (m_phase == Phase::Dissipating) {
		// 収まった：雨雲を消して、普段の天気に戻す
		CloudField::Get().Truncate(m_cloudBase);
		m_phase = Phase::Idle;
		m_strength = 0.0f;
	}
}

void GlobalStorm::Update(float dt, float windX, float windZ)
{
	if (!IsActive()) return;

	// 嵐を流す：風 + 嵐自身の流れ
	const float rad = OWN_HEADING_DEG * 3.14159265f / 180.0f;
	m_center.x += (windX + std::sin(rad) * OWN_SPEED) * dt;
	m_center.z += (windZ + std::cos(rad) * OWN_SPEED) * dt;

	// 段階を進める。強さは、発達でなめらかに 0 → 1、最盛期は 1、衰退で 1 → 0
	m_time += dt;
	const float length = PHASE_TIME[static_cast<int>(m_phase)];
	const float t = (std::min)(1.0f, m_time / length);
	const float smooth = t * t * (3.0f - 2.0f * t);
	if (m_phase == Phase::Forming)          m_strength = smooth;
	else if (m_phase == Phase::Mature)      m_strength = 1.0f;
	else if (m_phase == Phase::Dissipating) m_strength = 1.0f - smooth;

	if (m_time >= length) NextPhase();
}

float GlobalStorm::CoverageAt(const Vector3& p) const
{
	if (!IsActive()) return 0.0f;
	const float dx = p.x - m_center.x;
	const float dz = p.z - m_center.z;
	const float k = (std::min)(1.0f, std::sqrt(dx * dx + dz * dz) / RADIUS);   // 中心 0、縁 1
	return m_strength * (1.0f - (1.0f - EDGE_MIN) * k);
}
