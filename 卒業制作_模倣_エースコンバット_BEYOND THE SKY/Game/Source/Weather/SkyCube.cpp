#include "stdafx.h"
#include "SkyCube.h"

void SkyCube::Init()
{
	// 3枚のキューブマップ（昼・朝焼け/夕焼け・夜）。ほかの絵にしたいときは、ここのファイル名だけ変える
	m_day.InitFromDDSFile(L"Assets/modelData/preset/skyCubeMapDay_Toon_03.dds");
	m_sunrise.InitFromDDSFile(L"Assets/modelData/preset/skyCubeMapSunrise_Toon.dds");
	m_night.InitFromDDSFile(L"Assets/modelData/preset/skyCubeMapNight_Toon.dds");

	ModelInitData init;
	init.m_tkmFilePath = "Assets/modelData/preset/sky.tkm";
	init.m_fxFilePath = "Assets/shader/skyCubeMap.fx";
	init.m_expandConstantBuffer = &m_cb;                    // メンバなので、ポインタ先が消えない
	init.m_expandConstantBufferSize = sizeof(m_cb);
	init.m_expandShaderResoruceView[0] = &m_day;            // t10
	init.m_expandShaderResoruceView[1] = &m_sunrise;        // t11
	init.m_expandShaderResoruceView[2] = &m_night;          // t12
	init.m_colorBufferFormat[0] = DXGI_FORMAT_R16G16B16A16_FLOAT;   // メイン RT に合わせる
	init.m_modelUpAxis = enModelUpAxisY;                    // 空が横倒しに見えたら enModelUpAxisZ に
	init.m_cullMode = D3D12_CULL_MODE_NONE;                 // ドームの内側から見るので、裏表どちらも描く
	init.m_isDepthWrite = false;                            // 空は深度を汚さない
	m_model.Init(init);
}

void SkyCube::Update(const Vector3& camPos, const weather::SkyWeights& w)
{
	m_cb.wDay = w.day;
	m_cb.wSunrise = w.sunrise;
	m_cb.wNight = w.night;
	m_model.UpdateWorldMatrix(camPos, Quaternion::Identity, Vector3(m_scale, m_scale, m_scale));
}
