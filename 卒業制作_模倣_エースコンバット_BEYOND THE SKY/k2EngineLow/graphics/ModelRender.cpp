//K2EngineLow/graphics/ModelRender.cpp(新規ファイル)
#include "k2EngineLowPreCompile.h"//←エンジン側のcppは必ずこれが1行目
#include "ModelRender.h"

namespace nsK2EngineLow {
	void ModelRender::Init(const char* tkmFilePath, 
		 AnimationClip* animationClips, 
		const int numAnimationClips,
		const EnModelUpAxis enModelUpAxis,
		const bool castShadow,
		const bool receiveShadow)
	{
		//(1)スケルトン:tkmと同じ場所にある同名の.tksを読む
		//例：Assets/modelData/unityChan.tkm → Assets/modelData/unityChan.tks

		std::string skeletonFilePath = tkmFilePath;
		skeletonFilePath.replace(skeletonFilePath.length()-3,3,"tks");
		m_skeleton.Init(skeletonFilePath.c_str());

		//(2)Modelにスケルトンを渡す（これで骨の行列がt3に送られるようになる）
		ModelInitData initData;
		ModelInitData shadowInitData;
		initData.m_tkmFilePath = tkmFilePath;
		initData.m_fxFilePath = "Assets/shader/model.fx";
		initData.m_skeleton = &m_skeleton;// ★これが配線の1行
		initData.m_expandConstantBuffer = &SceneLight::GetInstance().GetLightData();
		initData.m_expandConstantBufferSize = sizeof(SceneLight::GetInstance().GetLightData());
		initData.m_colorBufferFormat[0] = DXGI_FORMAT_R16G16B16A16_FLOAT;
		initData.m_modelUpAxis = enModelUpAxis;
		m_castShadow = castShadow;
		m_receiveShadow = receiveShadow;			

		// ModelRender::Init 内（m_isShadowCaster == true のとき）
		if (castShadow==true)
		{			
			shadowInitData.m_tkmFilePath = tkmFilePath;						//形は同じ
			shadowInitData.m_fxFilePath = "Assets/shader/drawShadowMap.fx";	//描き方だけ違う
			// ModelRender の影用モデルの初期化にも1行追加
			// （描画パイプラインは「描き込み先のフォーマット」を知っている必要があるため。
			//   合っていないと D3D12 が実行時エラーを出します）
			shadowInitData.m_colorBufferFormat[0] = DXGI_FORMAT_R32G32_FLOAT;
			shadowInitData.m_vsSkinEntryPointFunc= "VSMainSkin";
			shadowInitData.m_modelUpAxis = enModelUpAxis;
			// (3) 影用モデルにも「同じスケルトン」を渡す（Phase 2 で作った方）
			//     ★これを忘れると本体は動くのに影だけTポーズになる！
			shadowInitData.m_skeleton = &m_skeleton;
			m_shadowModel.Init(shadowInitData);
		}
		// ModelRender::Init 内（m_isShadowReceiver == true のとき）
		if (receiveShadow==true)
		{
			initData.m_fxFilePath = "Assets/shader/model.fx";// 影サンプリングを足したmodel.fx
			initData.m_psEntryPointFunc = "PSMainShadowReciever";
			initData.m_expandShaderResoruceView[0] =
				&RenderingEngine::GetInstance().GetShadowMapTexture();// →t10に届く
			// LVP行列はSceneLightの構造体(b1)にメンバを足して渡すのが楽
			
		}



		// (4) アニメーション（クリップが渡されたときだけ）
		if (animationClips != nullptr)
		{
			m_animation.Init(m_skeleton, animationClips, numAnimationClips);
			m_isAnimated = true;
			initData.m_vsSkinEntryPointFunc = "VSMainSkin";
			
		}
		m_model.Init(initData);
	}
}

