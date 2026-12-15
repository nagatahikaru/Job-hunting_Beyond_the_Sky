#include "stdafx.h"
#include "EngineFlameout.h"
#include "FlightModel.h"
#include "../Altitude.h"

void EngineFlameout::Update(float dt, float altitude, float speed)
{
	switch (m_stage) {
	case Stage::Normal:
	case Stage::Starving: {
		// 薄い空気の中で、失速するほど遅い：エンジンに入る空気が足りない
		const bool starving = altitude > altitude::FLAMEOUT_ALT && flightmodel::IsStalling(speed, altitude);
		m_starve += (starving ? STARVE_RATE : -RECOVER_RATE) * dt;
		m_starve = m_starve < 0.0f ? 0.0f : (m_starve > 1.0f ? 1.0f : m_starve);
		m_stage = (m_starve > 0.0f) ? Stage::Starving : Stage::Normal;
		if (m_starve >= 1.0f) { m_stage = Stage::FlamedOut; m_timer = OUT_TIME; m_starve = 0.0f; }   // 止まる
		break;
	}
	case Stage::FlamedOut:
		if (m_timer > 0.0f) m_timer -= dt;
		if (m_timer <= 0.0f && altitude < altitude::RELIGHT_ALT) { m_stage = Stage::Relight; m_timer = RELIGHT_TIME; }   // 空気が濃い所まで降りたら、かけ直す
		break;
	case Stage::Relight:
		m_timer -= dt;
		if (m_timer <= 0.0f) m_stage = Stage::Normal;
		break;
	}
}

float EngineFlameout::Output() const
{
	switch (m_stage) {
	case Stage::Normal:
	case Stage::Starving:  return 1.0f;   // 止まるまでは、普通に出る
	case Stage::FlamedOut: return 0.0f;
	case Stage::Relight:   return 1.0f - m_timer / RELIGHT_TIME;
	}
	return 1.0f;
}
