#include "stdafx.h"
#include "LightningState.h"
#include "../../Object/Altitude.h"
#include "../../SoundManager/SoundManager.h"
#include <cstdlib>

void LightningState::Update(float dt, float rain01, const Vector3& center)
{
	// 光：落ちてからの時間を進める
	m_flashTime += dt;

	// 雷鳴：遅れて鳴らす
	for (size_t i = 0; i < m_thunders.size();) {
		m_thunders[i].delay -= dt;
		if (m_thunders[i].delay <= 0.0f) {
			SoundManager::Get().PlaySE(snd::Id::SeThunder, m_thunders[i].volume, m_thunders[i].pitch);
			m_thunders.erase(m_thunders.begin() + i);
		}
		else ++i;
	}

	// 次の雷：雨が強いほど、間隔が短い
	if (!enabled || rain01 < rainThreshold) return;
	m_timer -= dt;
	if (m_timer <= 0.0f) {
		const float t = (rain01 - rainThreshold) / (1.0f - rainThreshold);      // 0〜1
		const float base = maxInterval + (minInterval - maxInterval) * t;
		m_timer = base * (0.6f + 0.8f * Rand01());                              // ばらつきを付ける
		Trigger(center);
	}
}

void LightningState::Trigger(const Vector3& center)
{
	const float PI2 = 6.2831853f;
	const float angle = Rand01() * PI2;
	const float dist = 2500.0f + Rand01() * 6500.0f;
	m_lastPos = center + Vector3(std::cos(angle) * dist, 0.0f, std::sin(angle) * dist);
	m_lastPos.y = altitude::GROUND;                                                 // 雷は地面に落ちる（高さ 0 m）
	m_flashScale = (std::min)(1.0f, (std::max)(0.3f, 1.2f - dist / 9000.0f));      // 近いほど強く光る
	m_flashTime = 0.0f;

	Thunder th;
	th.delay = dist / 1200.0f;                                                      // 実際の音速（340）だと遅すぎるので速める
	th.volume = 0.4f + 0.6f * m_flashScale;
	th.pitch = 0.85f + 0.15f * Rand01();
	m_thunders.push_back(th);
}

float LightningState::Flash() const
{
	const float t = m_flashTime;
	float f;
	if (t < 0.06f)      f = 1.0f;                                  // 1 回目の光
	else if (t < 0.11f) f = 0.15f;                                 // いったん暗くなる
	else if (t < 0.20f) f = 0.85f;                                 // 2 回目の光
	else if (t < 1.4f)  f = 0.6f * std::exp(-(t - 0.2f) * 6.0f);   // 余韻
	else                f = 0.0f;
	return f * m_flashScale;
}
