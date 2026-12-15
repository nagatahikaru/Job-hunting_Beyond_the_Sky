#pragma once

namespace nsK2EngineLow {

	struct PointLight {
		Vector3 position = { 0.0f, 0.0f, 0.0f };	// 点光源の位置
		float range = 500.0f;		// 点光源の影響範囲
		Vector3 color = { 1.0f, 1.0f, 1.0f };		// 点光源の色
		float pad;			// 16バイト区切り合わせ
	};

	struct SpotLight {
		Vector3 position = { 0.0f, 0.0f, 0.0f };	// スポットライトの位置
		float range = 500.0f;		// スポットライトの影響範囲
		Vector3 direction = { 0.0f, -1.0f, 0.0f };	// スポットライトの方向
		float spotAngle = 30.0f;	// スポットライトの角度（度数法）
		Vector3 color = { 1.0f, 1.0f, 1.0f };		// スポットライトの色
		float pad;			// 16バイト区切り合わせ
	};
	// ライトの情報を格納する構造体
	struct LightData
	{
		Vector3 ambientLight={0.3f, 0.3f, 0.3f};	//環境光の強さ
		float pad0;				//16バイト区切り合わせ(コラムの「アライメントの罠」参照)
		Vector3 direction={1.0f,-0.5f,1.0f};	//追加：光が進む向き
		float pad1;
		Vector3 ligColor={1.0f,1.0f,1.0f};		//追加：光の色
		float pad2;
		Vector3 eyePos={0.0f, 0.0f, 0.0f};			//カメラの位置
		float specPow=100.0f;			//ハイライトの鋭さ(paddingの位置にちょうど入る)]
		Matrix mLVP;				//追加：ライトのViewProjection行列
		float shadowBias=0.000001f;		//追加：シャドウバイアス
		float pad3;				//16バイト区切り合わせ
		float pad4;				//16バイト区切り合わせ
		float pad5;				//16バイト区切り合わせ
		PointLight ptLights[4];		//追加：点光源の情報
		int numPtLights = 0;	// 点光源の数
		float pad6;				//16バイト区切り合わせ
		float pad7;				//16バイト区切り合わせ
		float pad8;				//16バイト区切り合わせ
		SpotLight spLights[4];		//追加：スポットライトの情報
		int numSpLights = 0;	// スポットライトの数
		float pad9;				//16バイト区切り合わせ
		float pad10;				//16バイト区切り合わせ
		float pad11;				//16バイト区切り合わせ
		Vector3 fogColor = { 0.6f, 0.7f, 0.85f };	// 霧の色（空の色と同じにする）
		float fogDensity = 0.0f;	// 霧の濃さ（0で霧なし）
		float time = 0.0f;		// 経過時間（秒）。海の波など、時間で動くシェーダーが使う（Game が毎フレーム進める）
		float pad12;				//16バイト区切り合わせ
		float pad13;
		float pad14;

	};

	class SceneLight
	{
	public:
		// どこからでもSceneLight::GetInstance()で「唯一の1個」にアクセスできる
		static SceneLight& GetInstance()
		{
			static SceneLight instance;// 最初に呼ばれた時１回だけ作られる
			return instance;
		}

		// 光の向きを設定する
		void SetDirection(const Vector3& dir);

		// 光の色を設定する
		void SetColor(const Vector3& color);

		// 環境光の強さを設定する
		void SetAmbientLight(const Vector3& ambient);

		// カメラの位置を設定する
		void SetEyePos(const Vector3& eyePos) { m_lightData.eyePos = eyePos; }
		
		// ハイライトの鋭さを設定する
		void SetSpecPow(float specPow) { m_lightData.specPow = specPow; }

		// ライトのViewProjection行列を設定する
		void SetLightViewProjection(const Matrix& mLVP) { m_lightData.mLVP = mLVP; }
		
		// シャドウバイアスを設定する
		void SetShadowBias(float shadowBias) { m_lightData.shadowBias = shadowBias; }

		// 霧（色と濃さ）を設定する
		void SetFog(const Vector3& color, float density) { m_lightData.fogColor = color; m_lightData.fogDensity = density; }

		// 点光源の情報を設定する
		void SetPointLight(int numPtLights, const PointLight& pointLight);

		// 点光源の数を設定する
		void SetNumPointLights(int numPtLights);

		// スポットライトの情報を設定する
		void SetSpotLight(int numSpLights, const SpotLight& spotLight);

		// スポットライトの数を設定する
		void SetNumSpotLights(int numSpLights);

		// ライトの情報を取得する
		LightData& GetLightData() { return m_lightData; }

	private:
		SceneLight() {}
		LightData m_lightData;
	};
}

