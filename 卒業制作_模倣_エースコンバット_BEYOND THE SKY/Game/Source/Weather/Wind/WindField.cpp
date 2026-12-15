#include "stdafx.h"
#include "WindField.h"
#include "../../Object/Altitude.h"
#include <cmath>

WindField& WindField::Get()
{
	static WindField instance;
	return instance;
}

void WindField::BaseVelocity(float& outX, float& outZ) const
{
	const float rad = headingDeg * 3.14159265f / 180.0f;
	outX = std::sin(rad) * speed;
	outZ = std::cos(rad) * speed;
}

void WindField::VelocityAt(float x, float y, float z, float& outX, float& outY, float& outZ) const
{
	const float rad = headingDeg * 3.14159265f / 180.0f;
	const float dirX = std::sin(rad);
	const float dirZ = std::cos(rad);

	// 高いほど強い（地面近く 0.6 倍 → 高度 WIND_FULL（12000 m）で 1.2 倍）
	float h = (y - altitude::GROUND) / altitude::WIND_FULL;
	h = h < 0.0f ? 0.0f : (h > 1.0f ? 1.0f : h);
	const float heightMul = 0.6f + 0.6f * h;

	// 突風：場所ごとに位相をずらして、同じ時刻でも場所によって違う風にする
	const float phase = (x + z) * 0.0003f;
	const float g = 0.5f * std::sin(m_time * 0.7f + phase)
	              + 0.3f * std::sin(m_time * 1.9f + phase * 1.7f + 1.3f)
	              + 0.2f * std::sin(m_time * 3.1f + phase * 2.3f + 2.1f);   // おおよそ -1〜1
	const float strength = speed * heightMul * (1.0f + gust * g);

	outX = dirX * strength;
	outZ = dirZ * strength;
	outY = speed * gust * 0.15f * std::sin(m_time * 2.3f + phase * 1.3f);  // 上下の乱れ（小さめ）
}
