#include "stdafx.h"
#include "SeaSurface.h"
#include "../PauseFlag.h"

void SeaSurface::Init(float scale)
{
	m_scale = Vector3(scale, scale, scale);

	ModelInitData initData;
	initData.m_tkmFilePath = "Assets/modelData/Sea.tkm";
	initData.m_fxFilePath = "Assets/shader/sea.fx";
	initData.m_modelUpAxis = enModelUpAxisZ;
	initData.m_colorBufferFormat[0] = DXGI_FORMAT_R16G16B16A16_FLOAT;   // ModelRender と同じ描き込み先
	// b1：光・霧・時間（SceneLight の表をそのまま見る。毎フレームの値が描画のときに届く）
	initData.m_expandConstantBuffer = &SceneLight::GetInstance().GetLightData();
	initData.m_expandConstantBufferSize = sizeof(SceneLight::GetInstance().GetLightData());
	// t10：影（機体の影を海に落とす）
	initData.m_expandShaderResoruceView[0] = &RenderingEngine::GetInstance().GetShadowMapTexture();
	m_model.Init(initData);
	m_model.UpdateWorldMatrix(Vector3::Zero, Quaternion::Identity, m_scale);
	m_inited = true;
}

void SeaSurface::Update(float dt)
{
	if (!m_inited) return;
	if (!pauseflag::IsPaused()) SceneLight::GetInstance().GetLightData().time += dt;   // ポーズ中は波も止める
	m_model.UpdateWorldMatrix(Vector3::Zero, Quaternion::Identity, m_scale);
}

void SeaSurface::Draw()
{
	if (!m_inited) return;
	RenderingEngine::GetInstance().AddModel(m_model);
}
