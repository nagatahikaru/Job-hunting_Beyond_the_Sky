#include "stdafx.h"
#include "CloudRenderer.h"
#include "../../Debug/FrameProfiler.h"
#include <array>
#include <algorithm>
#include <cmath>

void CloudRenderer::Init()
{
	for (int i = 0; i < MAX_PUFFS; i++) {
		ModelInitData init;
		init.m_tkmFilePath = "Assets/modelData/preset/sky.tkm";
		init.m_fxFilePath = "Assets/shader/cloudPuff.fx";
		init.m_expandConstantBuffer = &m_cb[i];              // 配列なので、ポインタ先が消えない
		init.m_expandConstantBufferSize = sizeof(Cb);
		init.m_colorBufferFormat[0] = DXGI_FORMAT_R16G16B16A16_FLOAT;   // メイン RT に合わせる
		init.m_modelUpAxis = enModelUpAxisY;
		init.m_cullMode = D3D12_CULL_MODE_NONE;              // 雲の中に入ったときも見えるように、裏も描く
		init.m_alphaBlendMode = AlphaBlendMode_Trans;        // 半透明
		init.m_isDepthWrite = false;                         // 雲は深度を汚さない（雲どうしが隠し合わない）
		m_model[i].Init(init);
	}
	m_inited = true;
}

void CloudRenderer::Update(const Vector3& camPos, const Vector3& toSun, const Vector3& sunColor, const Vector3& ambient)
{
	ProfScope ps(prof::Id::Clouds);   // 描く雲を選ぶ時間を測る（FPS の調査）
	m_count = 0;
	if (!m_inited) return;

	// 1) 範囲内の雲を集める（置いた雲と、近くのマスの雲）
	m_work.clear();
	const float range = VIEW_RANGE;   // static constexpr を参照で渡さないよう、いったんコピーする
	CloudField::Get().ForEachVolumeNear(camPos, range, [&](const CloudVolume& v) {
		const float dx = v.center.x - camPos.x;
		const float dy = v.center.y - camPos.y;
		const float dz = v.center.z - camPos.z;
		const float d2 = dx * dx + dy * dy + dz * dz;
		if (d2 < range * range) m_work.push_back({ d2, v });
	});

	// 2) 近い順に MAX_PUFFS 個を選んで、描く順（遠い → 近い）に並べる
	const int maxPuffs = MAX_PUFFS;   // static constexpr を参照渡しにすると、C++14 ではリンクエラーになるので、いったんコピーする
	const int n = (std::min)(static_cast<int>(m_work.size()), maxPuffs);
	std::partial_sort(m_work.begin(), m_work.begin() + n, m_work.end(),
		[](const Item& a, const Item& b) { return a.d2 < b.d2; });

	// 雲が見え始める距離（作業表 No.15）：ふつうは VIEW_RANGE。数が MAX_PUFFS を超えたときは、選ばれたいちばん遠い雲の距離。
	// この距離の手前 FADE_IN_BAND の割合で、雲の中心の距離に合わせて少しずつ濃くする（急に出てこないように）。
	// シェーダーの fadeFar は画素ごとの距離なので、大きな雲は中心が範囲に入った瞬間に手前側が濃く出てしまう。それを、ここで防ぐ
	float cutoff = range;
	if (n > 0 && static_cast<int>(m_work.size()) > n) cutoff = (std::min)(range, std::sqrt(m_work[n - 1].d2));
	const float fadeStart = cutoff * (1.0f - FADE_IN_BAND);
	std::sort(m_work.begin(), m_work.begin() + n,
		[](const Item& a, const Item& b) { return a.d2 > b.d2; });

	// 3) モデルを置いて、シェーダーに渡す値を入れる
	for (int k = 0; k < n; k++) {
		const CloudVolume& v = m_work[k].v;
		Cb& cb = m_cb[k];
		cb.toSun[0] = toSun.x;       cb.toSun[1] = toSun.y;       cb.toSun[2] = toSun.z;
		const float centerDist = std::sqrt(m_work[k].d2);
		float t = (cutoff > fadeStart) ? (centerDist - fadeStart) / (cutoff - fadeStart) : 0.0f;   // 0 = 手前（濃い）、1 = 見え始め（透明）
		t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
		t = t * t * (3.0f - 2.0f * t);   // なめらかに
		cb.opacity = OPACITY * (1.0f - t);
		cb.sunColor[0] = sunColor.x; cb.sunColor[1] = sunColor.y; cb.sunColor[2] = sunColor.z;
		cb.radius = v.radius;
		cb.ambient[0] = ambient.x;   cb.ambient[1] = ambient.y;   cb.ambient[2] = ambient.z;
		cb.pad0 = 0.0f;
		cb.camPos[0] = camPos.x;     cb.camPos[1] = camPos.y;     cb.camPos[2] = camPos.z;
		cb.fadeFar = VIEW_RANGE;
		m_model[k].UpdateWorldMatrix(v.center, Quaternion::Identity, Vector3::One);
	}
	m_count = n;
}

void CloudRenderer::Draw(RenderContext& /*rc*/)
{
	for (int k = 0; k < m_count; k++) {
		RenderingEngine::GetInstance().AddTransparentModel(m_model[k]);
	}
}
