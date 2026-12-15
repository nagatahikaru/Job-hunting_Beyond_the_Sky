#include "k2EngineLowPreCompile.h"
#include "SceneLight.h"

namespace nsK2EngineLow {
	void SceneLight::SetDirection(const Vector3& dir)
	{
		m_lightData.direction = dir;
		m_lightData.direction.Normalize();
	}
	void SceneLight::SetColor(const Vector3& color)
	{
		m_lightData.ligColor = color;
	}

	void SceneLight::SetAmbientLight(const Vector3& ambient)
	{
		m_lightData.ambientLight = ambient;
	}

	void SceneLight::SetPointLight(int numPtLights, const PointLight& pointLight) {
		if (numPtLights >= 0 && numPtLights < 4) {
			m_lightData.ptLights[numPtLights] = pointLight;
		}
	}

	// 点光源の数を設定する
	void SceneLight::SetNumPointLights(int numPtLights) {
		if (numPtLights >= 0 && numPtLights <= 4) {
			m_lightData.numPtLights = numPtLights;
		}
	}

	// スポットライトの情報を設定する
	void SceneLight::SetSpotLight(int numSpLights, const SpotLight& spotLight) {
		if (numSpLights >= 0 && numSpLights < 4) {
			m_lightData.spLights[numSpLights] = spotLight;
		}
	}

	// スポットライトの数を設定する
	void SceneLight::SetNumSpotLights(int numSpLights) {
		if (numSpLights >= 0 && numSpLights <= 4) {
			m_lightData.numSpLights = numSpLights;
		}
	}
}