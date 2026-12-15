//K2EngineLow/graphics/RenderingEngine.cpp(新規ファイル)
#include "k2EngineLowPreCompile.h"//←エンジン側のcppは必ずこれが1行目
#include "RenderingEngine.h"

namespace nsK2EngineLow {

	void RenderingEngine::StartRenderTarget()
	{
		float clearColor[4] = { 1.0f, 1.0f, 1.0f, 1.0f };   // クリア色は白（＝影ナシの意味にする）
		m_shadowMap.Create(
			1024, 1024,                   // 解像度（下の「サイズはどれくらい？」参照）
			1, 1,                         // ミップマップ数、配列数（1でよい）
			DXGI_FORMAT_R32G32_FLOAT,		  // カラーのフォーマット
			DXGI_FORMAT_D32_FLOAT,        // 深度バッファのフォーマット
			clearColor);
		m_shadowBlur.Init(&m_shadowMap.GetRenderTargetTexture());

		m_mainRenderTarget.Create(FRAME_BUFFER_W, FRAME_BUFFER_H, 1, 1,
			DXGI_FORMAT_R16G16B16A16_FLOAT,
			DXGI_FORMAT_D32_FLOAT);

		const DXGI_FORMAT hdr = DXGI_FORMAT_R16G16B16A16_FLOAT;

		// ---- RT ----
		m_luminanceRT.Create(FRAME_BUFFER_W, FRAME_BUFFER_H, 1, 1, hdr, DXGI_FORMAT_UNKNOWN);
		m_dofRT.Create(FRAME_BUFFER_W, FRAME_BUFFER_H, 1, 1, hdr, DXGI_FORMAT_UNKNOWN);

		// ---- ★DualBlur の初期化（RT を作った後。スプライトより先）----
		m_bloomBlur.Init(&m_luminanceRT.GetRenderTargetTexture());     // 輝度抽出の後の絵
		m_dofBlur.Init(&m_mainRenderTarget.GetRenderTargetTexture());  // mainRT を直接

		// ---- コピー用スプライト（そのまま版：mainRT → 画面）----
		SpriteInitData spriteInitData;
		spriteInitData.m_width = FRAME_BUFFER_W;
		spriteInitData.m_height = FRAME_BUFFER_H;
		spriteInitData.m_fxFilePath = "Assets/shader/sprite.fx";
		spriteInitData.m_psEntryPoinFunc = "PSMainToneMap";   // final copy: tone mapping
		spriteInitData.m_textures[0] = &m_mainRenderTarget.GetRenderTargetTexture();
		m_copyToFrameBufferSprite.Init(spriteInitData);

		// ---- コピー用スプライト（画面ブラー版）----
		m_screenBlur.Init(&m_mainRenderTarget.GetRenderTargetTexture());
		SpriteInitData blurSpriteInitData;
		blurSpriteInitData.m_width = FRAME_BUFFER_W;
		blurSpriteInitData.m_height = FRAME_BUFFER_H;
		blurSpriteInitData.m_fxFilePath = "Assets/shader/sprite.fx";
		blurSpriteInitData.m_psEntryPoinFunc = "PSMainToneMap";   // final copy: tone mapping
		blurSpriteInitData.m_textures[0] = &m_screenBlur.GetBokeTexture();
		m_copyBlurToFrameBufferSprite.Init(blurSpriteInitData);

		// ---- コピー用スプライト（DoF 版：dofRT → 画面）----
		SpriteInitData copyDofInit;
		copyDofInit.m_width = FRAME_BUFFER_W;
		copyDofInit.m_height = FRAME_BUFFER_H;
		copyDofInit.m_fxFilePath = "Assets/shader/sprite.fx";
		copyDofInit.m_psEntryPoinFunc = "PSMainToneMap";   // final copy: tone mapping
		copyDofInit.m_textures[0] = &m_dofRT.GetRenderTargetTexture();
		m_copyDofToFrameBufferSprite.Init(copyDofInit);

		// ---- 着氷エフェクト（最後に画面へ重ねる。テクスチャは要らないが、スプライトは1枚必要なので mainRT を仮に渡す）----
		m_icingCb.aspect = static_cast<float>(FRAME_BUFFER_W) / static_cast<float>(FRAME_BUFFER_H);
		SpriteInitData icingInit;
		icingInit.m_width = FRAME_BUFFER_W;
		icingInit.m_height = FRAME_BUFFER_H;
		icingInit.m_fxFilePath = "Assets/shader/icingOverlay.fx";
		icingInit.m_textures[0] = &m_mainRenderTarget.GetRenderTargetTexture();
		icingInit.m_alphaBlendMode = AlphaBlendMode_Trans;
		icingInit.m_expandConstantBuffer = &m_icingCb;
		icingInit.m_expandConstantBufferSize = sizeof(m_icingCb);
		m_icingSprite.Init(icingInit);

		// ---- 雨エフェクト（着氷と同じ作り。テクスチャは仮）----
		m_rainCb.aspect = static_cast<float>(FRAME_BUFFER_W) / static_cast<float>(FRAME_BUFFER_H);
		SpriteInitData rainInit;
		rainInit.m_width = FRAME_BUFFER_W;
		rainInit.m_height = FRAME_BUFFER_H;
		rainInit.m_fxFilePath = "Assets/shader/rainOverlay.fx";
		rainInit.m_textures[0] = &m_mainRenderTarget.GetRenderTargetTexture();
		rainInit.m_alphaBlendMode = AlphaBlendMode_Trans;
		rainInit.m_expandConstantBuffer = &m_rainCb;
		rainInit.m_expandConstantBufferSize = sizeof(m_rainCb);
		m_rainSprite.Init(rainInit);

		// ---- DoF 合成（mainRT + ボケ版 → dofRT）----
		SpriteInitData dofInit;
		dofInit.m_width = FRAME_BUFFER_W;
		dofInit.m_height = FRAME_BUFFER_H;
		dofInit.m_fxFilePath = "Assets/shader/dof.fx";
		dofInit.m_textures[0] = &m_mainRenderTarget.GetRenderTargetTexture();
		dofInit.m_textures[1] = &m_dofBlur.GetResultTexture();
		dofInit.m_colorBufferFormat[0] = hdr;
		dofInit.m_expandConstantBuffer = &m_dofCb;
		dofInit.m_expandConstantBufferSize = sizeof(m_dofCb);
		m_dofSprite.Init(dofInit);

		// ---- 輝度抽出（mainRT → luminanceRT）----
		SpriteInitData lumInit;
		lumInit.m_width = FRAME_BUFFER_W;
		lumInit.m_height = FRAME_BUFFER_H;
		lumInit.m_fxFilePath = "Assets/shader/samplingLuminance.fx";
		lumInit.m_textures[0] = &m_mainRenderTarget.GetRenderTargetTexture();
		lumInit.m_colorBufferFormat[0] = hdr;
		lumInit.m_expandConstantBuffer = &m_bloomCb;
		lumInit.m_expandConstantBufferSize = sizeof(m_bloomCb);
		m_luminanceSprite.Init(lumInit);

		// ---- ブルーム加算（DualBlur の結果 → finalRT に足す）----
		SpriteInitData addInit;
		addInit.m_width = FRAME_BUFFER_W;
		addInit.m_height = FRAME_BUFFER_H;
		addInit.m_fxFilePath = "Assets/shader/sprite.fx";
		addInit.m_textures[0] = &m_bloomBlur.GetResultTexture();
		addInit.m_colorBufferFormat[0] = hdr;
		addInit.m_alphaBlendMode = AlphaBlendMode_Add;
		m_bloomAddSprite.Init(addInit);
	}

	void RenderingEngine::SetLightCamera()
	{
		const Vector3 dir = SceneLight::GetInstance().GetLightData().direction;   // 光が進む向き（正規化済み）
		m_lightCamera.SetPosition(m_shadowFocus - dir * 1000.0f);   // 光の向きの逆側に置く
		m_lightCamera.SetTarget(m_shadowFocus);                      // プレイヤーのいるあたりを見る

		// Up は、光の向きと平行にならない軸を選ぶ（平行だとビュー行列が壊れる）
		// 時間帯で光の向きが変わるので、固定の (1,0,0) だと朝・夕方にほぼ平行になってしまう
		if (fabsf(dir.y) < 0.9f) {
			m_lightCamera.SetUp({ 0.0f, 1.0f, 0.0f });
		}
		else {
			m_lightCamera.SetUp({ 1.0f, 0.0f, 0.0f });
		}

		m_lightCamera.SetUpdateProjMatrixFunc(Camera::enUpdateProjMatrixFunc_Ortho);  // 平行投影
		m_lightCamera.SetWidth(m_shadowArea);                   // 影を写す範囲（＝この外に影は出ない）
		m_lightCamera.SetHeight(m_shadowArea);
		m_lightCamera.Update();
		SceneLight::GetInstance().SetLightViewProjection(m_lightCamera.GetViewProjectionMatrix());
	}

	void RenderingEngine::Execute(RenderContext& rc)
	{
		SceneLight::GetInstance().SetEyePos(g_camera3D->GetPosition()); // ライトの方向に応じて影の出方が変わるので、ライトの方向とカメラの位置を渡す
		RenderingEngine::GetInstance().SetLightCamera();

		// 時間と数を記録する（FPS の調査）。リストは最後に空にするので、先に数える
		auto now = []() { LARGE_INTEGER t; QueryPerformanceCounter(&t); return t.QuadPart; };
		m_stats = RenderStats();
		m_stats.shadowCasters = static_cast<int>(m_shadowCasters.size());
		m_stats.models = static_cast<int>(m_models.size());
		m_stats.transModels = static_cast<int>(m_transModels.size());
		for (auto& tm : m_transModels) m_stats.transInstances += tm.numInstance;
		m_stats.uiDraws = static_cast<int>(m_uiDraws.size());
		const long long t0 = now();

		// ---- パス1 : シャドウマップパス ----
		rc.WaitUntilToPossibleSetRenderTarget(m_shadowMap); // 描き込める状態になるまで待つ
		rc.SetRenderTargetAndViewport(m_shadowMap);         // 描き先をシャドウマップに切り替え
		rc.ClearRenderTargetView(m_shadowMap);              // 白でクリア（Create で渡したクリア色）

		for (auto* model : m_shadowCasters) {
			model->Draw(rc, m_lightCamera);                 // ★ライトカメラで描く（Draw は第2引数にカメラを渡せる）
		}
		m_shadowCasters.clear();
		rc.WaitUntilFinishDrawingToRenderTarget(m_shadowMap); // 描き終わるまで待つ → 以後テクスチャとして読める		
		m_shadowBlur.ExecuteOnGPU(rc,0.5f);
		const long long t1 = now();
		m_stats.ticks[RenderStats::Shadow] = t1 - t0;

		// ---- フォワードパス（描き先が画面 → m_mainRenderTarget に変わる）----
		rc.WaitUntilToPossibleSetRenderTarget(m_mainRenderTarget);
		rc.SetRenderTargetAndViewport(m_mainRenderTarget);
		// 空の色でクリア（深度は別にクリアする）
		rc.ClearRenderTargetView(m_mainRenderTarget.GetRTVCpuDescriptorHandle(), m_skyColor);
		rc.ClearDepthStencilView(m_mainRenderTarget.GetDSVCpuDescriptorHandle(), 1.0f);
		for (auto* model : m_models) { model->Draw(rc); }
		const long long t2 = now();
		m_stats.ticks[RenderStats::Opaque] = t2 - t1;
		// 半透明は、不透明をぜんぶ描いてから（深度テストはするが、深度は書かない）
		for (auto& tm : m_transModels) { tm.model->Draw(rc, tm.numInstance); }
		rc.WaitUntilFinishDrawingToRenderTarget(m_mainRenderTarget);
		const long long t3 = now();
		m_stats.ticks[RenderStats::Trans] = t3 - t2;

		m_bloomCb.threshold = m_bloomSettings.bloomThreshold;
		m_dofCb.focusDistance = m_dofSettings.focusDistance;
		m_dofCb.focusRange = m_dofSettings.focusRange;

		// ---- DoF：mainRT をぼかして、距離でブレンド → m_dofRT ----
		RenderTarget* finalRT = &m_mainRenderTarget;     // 以降、加工結果が入る RT
		if (m_dofSettings.isEnable) {
			m_dofBlur.ExecuteOnGPU(rc);
			rc.WaitUntilToPossibleSetRenderTarget(m_dofRT);
			rc.SetRenderTargetAndViewport(m_dofRT);
			m_dofSprite.Update(Vector3::Zero, Quaternion::Identity, Vector3::One);
			m_dofSprite.Draw(rc);
			rc.WaitUntilFinishDrawingToRenderTarget(m_dofRT);
			finalRT = &m_dofRT;
		}

		// ---- ブルーム：輝度抽出 → DualBlur → finalRT に加算 ----
		if (m_bloomSettings.isEnableBloom) {
			rc.WaitUntilToPossibleSetRenderTarget(m_luminanceRT);
			rc.SetRenderTargetAndViewport(m_luminanceRT);
			rc.ClearRenderTargetView(m_luminanceRT);
			m_luminanceSprite.Draw(rc);
			rc.WaitUntilFinishDrawingToRenderTarget(m_luminanceRT);

			m_bloomBlur.ExecuteOnGPU(rc);

			m_bloomAddSprite.SetMulColor({ m_bloomSettings.bloomIntensity,
										   m_bloomSettings.bloomIntensity,
										   m_bloomSettings.bloomIntensity, 1.0f });
			m_bloomAddSprite.Update(Vector3::Zero, Quaternion::Identity, Vector3::One);
			rc.WaitUntilToPossibleSetRenderTarget(*finalRT);
			rc.SetRenderTargetAndViewport(*finalRT);
			m_bloomAddSprite.Draw(rc);
			rc.WaitUntilFinishDrawingToRenderTarget(*finalRT);
		}

		// ---- 画面ブラー（DoF OFF のときだけ有効）----
		Sprite* copySprite = &m_copyToFrameBufferSprite;
		if (m_dofSettings.isEnable) {
			copySprite = &m_copyDofToFrameBufferSprite;
		}
		else if (m_screenBlurPower > 0.0f) {
			m_screenBlur.ExecuteOnGPU(rc, m_screenBlurPower);
			copySprite = &m_copyBlurToFrameBufferSprite;
		}
		// ---- 計算が終わったので、ビューポートを画面サイズに戻す ----
		rc.SetViewportAndScissor(g_graphicsEngine->GetFrameBufferViewport());

		// ---- コピーパス：加工が終わった絵を画面へ ----
		g_graphicsEngine->ChangeRenderTargetToFrameBuffer(rc);
		copySprite->Update(Vector3::Zero, Quaternion::Identity, Vector3::One);
		copySprite->Draw(rc);


		// ---- 着氷：トーンマップ後の画面に重ねる ----
		if (m_icingCb.icing > 0.001f) {
			m_icingSprite.Update(Vector3::Zero, Quaternion::Identity, Vector3::One);
			m_icingSprite.Draw(rc);
		}

		// ---- 雨：着氷の上に重ねる ----
		m_rainCb.time += g_gameTime->GetFrameDeltaTime();
		if (m_rainCb.intensity > 0.001f) {
			m_rainSprite.Update(Vector3::Zero, Quaternion::Identity, Vector3::One);
			m_rainSprite.Draw(rc);
		}

		// ---- UI：予約された描画を、画面の一番上に ----
		const long long t4 = now();
		m_stats.ticks[RenderStats::Post] = t4 - t3;
		for (auto& func : m_uiDraws) { func(rc); }
		m_stats.ticks[RenderStats::UI] = now() - t4;
		m_uiDraws.clear();

		// ---- 2D パス（スプライト・フォント・imgui はこの後＝加工の影響を受けない）----
		




		m_transModels.clear();
		m_models.clear(); //★毎フレーム空にする（これが大事。）
	}
}