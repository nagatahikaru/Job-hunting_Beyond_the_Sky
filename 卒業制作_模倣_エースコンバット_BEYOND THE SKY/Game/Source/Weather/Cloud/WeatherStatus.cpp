#include "stdafx.h"
#include "WeatherStatus.h"
#include "../../Object/Altitude.h"

void WeatherStatus::Update(float dt, float cloudDensity, float altitude)
{
	density = cloudDensity;
	const bool inCloud = density > IN_CLOUD_MIN;

	// 着氷：凍らずに残った水滴の多い高さ（6000〜8500 m）の雲の中だけ。低い雲・高い雲・雲の外では溶ける
	const bool inIcingBand = altitude >= altitude::CLOUD_ICE_MIN && altitude <= altitude::CLOUD_ICE_MAX;
	if (inCloud && inIcingBand) icing += density * ICING_RATE * dt;
	else                        icing -= ICING_DECAY * dt;
	icing = Clamp01(icing);

	// 高い雲（氷の粒）：続けている時間を数える。外に出ると、だんだん 0 に戻る
	m_inHighCloud = inCloud && altitude > altitude::CLOUD_ICE_MAX;
	if (m_inHighCloud) highCloudTime += dt;
	else               highCloudTime -= HIGH_CLOUD_RECOVER * dt;
	if (highCloudTime < 0.0f) highCloudTime = 0.0f;

	// 揺れ：雲の濃さと、着氷の進み具合で強くなる（雲の外では揺れない）
	vibration = inCloud ? Clamp01(0.25f * density + 0.6f * icing) : 0.0f;
}

int WeatherStatus::Stage() const
{
	if (icing < 0.25f) return 0;
	if (icing < 0.50f) return 1;
	if (icing < 0.75f) return 2;
	return 3;
}
