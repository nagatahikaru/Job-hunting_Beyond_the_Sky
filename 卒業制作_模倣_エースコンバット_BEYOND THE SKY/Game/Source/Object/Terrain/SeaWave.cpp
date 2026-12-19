#include "stdafx.h"
#include "SeaWave.h"
#include <cmath>

namespace {
	// ---- sea.fx と同じ値 ----
	struct Wave { float dx, dz, length, steep; };
	const Wave WAVES[] = {
		{  1.00f,  0.30f, 1400.0f, 0.10f }, { -0.40f,  1.00f, 620.0f, 0.10f }, {  0.80f, -0.60f, 260.0f, 0.09f },
		{ -0.90f, -0.30f,  110.0f, 0.08f }, {  0.20f,  0.95f,  45.0f, 0.07f }, {  0.60f,  0.80f,  18.0f, 0.06f },
	};
	const float GROUP_SCALE = 6.0f, GROUP_MIN = 0.35f, GROUP_DRIFT = 0.015f;
	const float WARP_SCALE = 3.0f, WARP_AMOUNT = 0.35f;
	const float SPEED_JITTER = 0.08f;
	const float GRAVITY = 9.8f;
	const float PI2 = 6.2831853f;

	const float BOB_LENGTH_MAX = 120.0f;   // 上下に使うのは、これより短い波だけ（長い波まで足すと、平らな板から大きく離れる）

	float Frac(float v) { return v - std::floor(v); }
	float Mix(float a, float b, float t) { return a + (b - a) * t; }
	float Hash2(float x, float y)
	{
		x = Frac(x * 0.1031f);
		y = Frac(y * 0.1030f);
		const float d = x * (y + 33.33f) + y * (x + 33.33f);
		x += d;
		y += d;
		return Frac((x + y) * x);
	}
	float Noise2(float x, float y)
	{
		const float ix = std::floor(x), iy = std::floor(y);
		float fx = x - ix, fy = y - iy;
		fx = fx * fx * (3.0f - 2.0f * fx);
		fy = fy * fy * (3.0f - 2.0f * fy);
		return Mix(Mix(Hash2(ix, iy), Hash2(ix + 1.0f, iy), fx), Mix(Hash2(ix, iy + 1.0f), Hash2(ix + 1.0f, iy + 1.0f), fx), fy);
	}
}

seawave::Sample seawave::At(float x, float z, float time)
{
	Sample out;
	int i = 0;
	for (const Wave& w : WAVES) {
		const float len = std::sqrt(w.dx * w.dx + w.dz * w.dz);
		const float dx = w.dx / len, dz = w.dz / len;
		const float freq = std::sqrt(GRAVITY / (PI2 * w.length)) * (1.0f + SPEED_JITTER * std::sin(i * 2.399f));
		const float sx = i * 17.3f, sz = i * 9.1f;
		const float drift = time * GROUP_DRIFT;
		const float group = Mix(GROUP_MIN, 1.0f, Noise2(x / (w.length * GROUP_SCALE) + sx + dx * drift, z / (w.length * GROUP_SCALE) + sz + dz * drift));
		const float warp = (Noise2(x / (w.length * WARP_SCALE) + sz, z / (w.length * WARP_SCALE) + sx) - 0.5f) * WARP_AMOUNT;
		const float phase = (Frac((dx * x + dz * z) / w.length) - Frac(time * freq) + warp) * PI2;
		const float slope = w.steep * group * std::cos(phase);
		out.slopeX += dx * slope;
		out.slopeZ += dz * slope;
		if (w.length <= BOB_LENGTH_MAX) out.bob += w.steep * group * w.length / PI2 * std::sin(phase);
		i++;
	}
	return out;
}
