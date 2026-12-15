#include "stdafx.h"
#include "FlightModel.h"
#include <algorithm>
#include <cmath>
#include "../Altitude.h"

namespace flightmodel
{
	namespace {
		// 国際標準大気の近似（対流圏：気温が 1 km ごとに 6.5℃下がる。11000 m から上：気温一定）
		const float TROPOPAUSE_ALT = 11000.0f;       // 対流圏の上端（m）
		const float TROPO_K = 2.25577e-5f;           // 対流圏の密度の式の係数（1/m）
		const float TROPO_EXP = 4.2559f;             // 対流圏の密度の式の指数
		const float DENSITY_AT_TROPOPAUSE = 0.2971f; // 11000 m の空気の濃さ（海面 = 1）
		const float STRATO_SCALE = 6341.6f;          // 11000 m より上で、濃さが 1/e になる高さ（m）

		float Clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }
	}

	float AirDensityRatio(float altitude)
	{
		const float h = (std::max)(altitude, 0.0f);
		if (h <= TROPOPAUSE_ALT) return std::pow(1.0f - TROPO_K * h, TROPO_EXP);
		return DENSITY_AT_TROPOPAUSE * std::exp(-(h - TROPOPAUSE_ALT) / STRATO_SCALE);
	}

	float ThinAir(float altitude)
	{
		if (altitude <= altitude::THIN_AIR_START) return 1.0f;
		return AirDensityRatio(altitude) / AirDensityRatio(altitude::THIN_AIR_START);   // 6000 m で 1、11000 m で約 0.55、15000 m で約 0.29
	}

	float ThrustMultiplier(float altitude)     { return std::pow(ThinAir(altitude), THRUST_EXP); }
	float ControlMultiplier(float altitude)    { return std::pow(ThinAir(altitude), CONTROL_EXP); }
	float StallSpeedMultiplier(float altitude) { return std::pow(ThinAir(altitude), -STALL_SPEED_EXP); }

	float SinkRate(float speed, float altitude)
	{
		const float glide = GlideSpeedAt(altitude);
		if (speed >= glide) return 0.0f;
		const float t = 1.0f - (std::max)(speed, 0.0f) / glide;   // 遅いほど 1 に近い
		return SINK_MAX * t * t;                                    // 2 乗：滑空速度の近くはゆるやかに、遅くなるほど急に沈む
	}

	float ControlFactor(float speed, float altitude)
	{
		const float stall = StallSpeedAt(altitude);
		if (speed >= stall) return 1.0f;
		const float t = Clamp01((std::max)(speed, 0.0f) / stall);   // 0 から 1
		return STALL_CONTROL_MIN + (1.0f - STALL_CONTROL_MIN) * t;
	}

	float StallPitch(float speed, float altitude)
	{
		const float stall = StallSpeedAt(altitude);
		if (speed >= stall) return 0.0f;
		const float t = 1.0f - Clamp01((std::max)(speed, 0.0f) / stall);   // 遅いほど 1 に近い
		return STALL_PITCH_DOWN * t;
	}

	float AccelMultiplier(float speed, float altitude)
	{
		return IsStalling(speed, altitude) ? RECOVER_ACCEL_MUL : 1.0f;
	}
}
