#include "stdafx.h"
#include "SkyModel.h"

namespace weather
{
	namespace detail
	{
		Vector3 Sample(const Key* keys, int n, float hour)
		{
			for (int i = 0; i + 1 < n; i++) {
				if (hour >= keys[i].hour && hour <= keys[i + 1].hour) {
					const float t = (hour - keys[i].hour) / (keys[i + 1].hour - keys[i].hour);
					return Vector3(
						keys[i].r + (keys[i + 1].r - keys[i].r) * t,
						keys[i].g + (keys[i + 1].g - keys[i].g) * t,
						keys[i].b + (keys[i + 1].b - keys[i].b) * t);
				}
			}
			return Vector3(keys[n - 1].r, keys[n - 1].g, keys[n - 1].b);
		}
	}

	SkyWeights EvaluateSkyWeights(float hour)
	{
		hour = std::fmod(hour, 24.0f);
		if (hour < 0.0f) hour += 24.0f;

		// 区間 [a,b] の間を 0→1 にする
		auto ramp = [](float h, float a, float b) {
			float t = (h - a) / (b - a);
			return t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
		};

		SkyWeights w;
		if (hour < 4.5f)       { w.night = 1.0f; }
		else if (hour < 6.5f)  { const float t = ramp(hour, 4.5f, 6.5f);  w.night = 1.0f - t; w.sunrise = t; }
		else if (hour < 8.5f)  { const float t = ramp(hour, 6.5f, 8.5f);  w.sunrise = 1.0f - t; w.day = t; }
		else if (hour < 16.0f) { w.day = 1.0f; }
		else if (hour < 18.0f) { const float t = ramp(hour, 16.0f, 18.0f); w.day = 1.0f - t; w.sunrise = t; }
		else if (hour < 20.0f) { const float t = ramp(hour, 18.0f, 20.0f); w.sunrise = 1.0f - t; w.night = t; }
		else                   { w.night = 1.0f; }
		return w;
	}

	SkyState EvaluateSky(float hour)
	{
		using detail::Key;
		// 0 時と 24 時は同じ色にして、ぐるっとつなぐ
		static const Key sky[] = {
			{  0.0f, 0.02f, 0.03f, 0.08f },   // 深夜
			{  5.0f, 0.08f, 0.09f, 0.20f },   // 夜明け前
			{  6.5f, 0.85f, 0.50f, 0.32f },   // 朝焼け
			{  8.5f, 0.50f, 0.68f, 0.92f },   // 朝
			{ 12.0f, 0.42f, 0.62f, 0.95f },   // 昼
			{ 16.0f, 0.52f, 0.68f, 0.90f },   // 午後
			{ 18.0f, 0.95f, 0.48f, 0.25f },   // 夕焼け
			{ 19.5f, 0.12f, 0.10f, 0.22f },   // 日没後
			{ 24.0f, 0.02f, 0.03f, 0.08f },
		};
		static const Key sun[] = {
			{  0.0f, 0.06f, 0.07f, 0.14f },   // 月明かり
			{  5.0f, 0.06f, 0.07f, 0.14f },
			{  6.5f, 1.00f, 0.60f, 0.40f },
			{  8.5f, 1.00f, 0.95f, 0.88f },
			{ 16.0f, 1.00f, 0.95f, 0.88f },
			{ 18.0f, 1.00f, 0.55f, 0.30f },
			{ 19.5f, 0.06f, 0.07f, 0.14f },
			{ 24.0f, 0.06f, 0.07f, 0.14f },
		};
		static const Key amb[] = {
			{  0.0f, 0.04f, 0.05f, 0.09f },
			{  5.0f, 0.05f, 0.06f, 0.11f },
			{  6.5f, 0.28f, 0.22f, 0.22f },
			{  8.5f, 0.34f, 0.36f, 0.40f },
			{ 16.0f, 0.34f, 0.36f, 0.40f },
			{ 18.0f, 0.30f, 0.22f, 0.20f },
			{ 19.5f, 0.05f, 0.06f, 0.11f },
			{ 24.0f, 0.04f, 0.05f, 0.09f },
		};

		hour = std::fmod(hour, 24.0f);
		if (hour < 0.0f) hour += 24.0f;

		SkyState s;
		s.skyColor = detail::Sample(sky, (int)(sizeof(sky) / sizeof(sky[0])), hour);
		s.sunColor = detail::Sample(sun, (int)(sizeof(sun) / sizeof(sun[0])), hour);
		s.ambient  = detail::Sample(amb, (int)(sizeof(amb) / sizeof(amb[0])), hour);

		// 太陽の位置：6 時に東の地平線、12 時に真上、18 時に西の地平線
		const float a = (hour - 6.0f) / 12.0f * 3.14159265f;
		float px = std::cos(a);
		float py = std::sin(a);
		if (py < 0.15f) py = 0.15f;       // 夜は月が低い位置にある扱い（真下から照らさない）
		const float pz = 0.3f;
		const float len = std::sqrt(px * px + py * py + pz * pz);
		s.lightDir = Vector3(-px / len, -py / len, -pz / len);   // 太陽の位置の逆 = 光の進む向き
		return s;
	}
}
