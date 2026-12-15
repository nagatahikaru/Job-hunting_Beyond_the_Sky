#pragma once
#include "SkyModel.h"

// 空（スカイキューブ）。中身は SkyCube.cpp。
// 使い方：Init() を一度 → 毎フレーム Update(カメラ位置, 時刻から出した割合) → Draw(rc)
class SkyCube
{
public:
	void Init();

	// camPos : ドームの中心をカメラに合わせる（空はどこまで飛んでも近づかない）
	void Update(const Vector3& camPos, const weather::SkyWeights& w);

	void Draw(RenderContext& /*rc*/)
	{
		RenderingEngine::GetInstance().AddModel(m_model);
	}

	void SetExposure(float e) { m_cb.exposure = e; }

private:
	struct Cb {                 // シェーダーの SkyCb と同じ並び（合計16バイト）
		float wDay = 1.0f;
		float wSunrise = 0.0f;
		float wNight = 0.0f;
		float exposure = 1.0f;
	};

	Texture m_day, m_sunrise, m_night;
	Model   m_model;
	Cb      m_cb;
	float   m_scale = 1000.0f;  // ドームの大きさ（カメラが中に入っていれば何でもいい）
};
