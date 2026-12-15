//K2EngineLow/graphics/RenderingEngine.h
#pragma once

namespace nsK2EngineLow {

	// imgui・ON/OFF 用（CPU 側だけで使う）
	struct BloomSettings
	{
		bool  isEnableBloom = true;
		float bloomThreshold = 1.0f;    // 「1.0 超＝HDR 領域だけ光る」が良い初期値
		float bloomIntensity = 1.0f;
	};

	// GPU（シェーダの cbuffer b1）に渡す用。合計16バイト
	struct BloomCb
	{
		float threshold = 1.0f;
		float pad[3] = {};
	};

	// 着氷の画面エフェクト用（GPU 用・16バイト）
	struct IcingCb {
		float icing = 0.0f;      // 着氷（0～1）
		float aspect = 1.0f;     // 画面の横÷縦
		float pad[2] = {};
	};

	// 雨の画面エフェクト用（GPU 用・16バイト）
	struct RainCb {
		float intensity = 0.0f;   // 雨の強さ（0～1）
		float time = 0.0f;        // 経過時間（すじを落とすため）
		float aspect = 1.0f;      // 画面の横÷縦
		float pad = 0.0f;
	};

	struct DofSettings {                // imgui 用
		bool  isEnable = false;
		float focusDistance = 500.0f;
		float focusRange = 300.0f;
	};
	struct DofCb {                      // GPU 用（16バイト）
		float focusDistance = 500.0f;
		float focusRange = 300.0f;
		float pad[2] = {};
	};

	



	// 直前の Execute の記録（FPS の調査）。パスごとの時間（QueryPerformanceCounter の数）と、描いた数
	struct RenderStats
	{
		enum Pass { Shadow, Opaque, Trans, Post, UI, PassCount };
		long long ticks[PassCount] = {};
		int shadowCasters = 0;    // 影を落とすモデルの数
		int models = 0;           // 不透明のモデルの数（機体・地形・海・空）
		int transModels = 0;      // 半透明のモデルの数（雲・粒）
		int transInstances = 0;   // 半透明の、インスタンスの合計（粒は 1 モデルで何個も描く）
		int uiDraws = 0;          // UI の描画の予約の数
	};

	class RenderingEngine
	{
	public:
		static RenderingEngine& GetInstance()
		{
			static RenderingEngine instance;
			return instance;
		}

		//ModelRender::Drawから呼ばれる。「今フレーム描くリスト」に積むだけ。
		void AddModel(Model& model) { m_models.push_back(&model); }
		// 半透明のモデル（雲など）。不透明なモデルをぜんぶ描いたあとに、積んだ順で描く
		void AddTransparentModel(Model& model, int numInstance = 1) { m_transModels.push_back({ &model, numInstance }); }   // numInstance : インスタンス描画の数（パーティクル用）
		// UI（スプライト・文字）の描画を、最後の 2D パスまで預かる。
		// Render() の中でスプライトを直接描くと、あとのコピーパスで上書きされてしまうため
		void AddUIDraw(std::function<void(RenderContext&)> func) { m_uiDraws.push_back(std::move(func)); }
		//フレームの最後に一回呼ぶ。パス順に書いて、リストを空にする。
		void Execute(RenderContext& rc);

		void AddShadowCaster(Model& model) { m_shadowCasters.push_back(&model); }
		Camera& GetLightCamera() { return m_lightCamera; }

		//「影を受けたい人」向けの窓口。RenderTargetをどう持っているかは教えない
		Texture& GetShadowMapTexture() { return m_shadowBlur.GetBokeTexture(); }

		// imgui からブルームの設定を触るための窓口
		BloomSettings& GetBloomSettings() { return m_bloomSettings; }

		void StartRenderTarget();

		void SetLightCamera();

		// public
		DofSettings& GetDofSettings() { return m_dofSettings; }
		// 直前の Execute の、パスごとの時間と描いた数（FPS の調査。Game の FrameProfiler が読む）
		const RenderStats& GetStats() const { return m_stats; }

		// 空の色（メインRTのクリア色）。霧の色と同じ値を渡す
		void SetSkyColor(const Vector3& c) { m_skyColor[0] = c.x; m_skyColor[1] = c.y; m_skyColor[2] = c.z; }

		// 影を計算する範囲の中心（プレイヤーの位置を渡すと、影が追いかけてくる）
		void SetShadowFocus(const Vector3& p) { m_shadowFocus = p; }
		/// 影を写す範囲（一辺の長さ）。この外には影が出ない。小さいほど影がくっきりする
		void SetShadowArea(float size) { m_shadowArea = size; }

		// 着氷の強さ（0～1）。画面のふちが凍る。0 なら何も描かない
		// 雨の強さ（0～1）。0 なら何も描かない
		void SetRain(float v) { m_rainCb.intensity = v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

		void SetIcing(float v) { m_icingCb.icing = v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }
	private:
		RenderingEngine() {}

		Camera				m_lightCamera;
		GaussianBlur		m_shadowBlur;
		GaussianBlur m_screenBlur;			// スクリーン全体のブラー

		BloomSettings m_bloomSettings;		// imgui と接続
		BloomCb       m_bloomCb;			// シェーダ(b1)に届く値。メンバなのでポインタ先が消えない

		DualBlur     m_bloomBlur;
		DualBlur     m_dofBlur;

		DofSettings  m_dofSettings;

		DofCb        m_dofCb;

		RenderTarget		m_shadowMap;
		RenderTarget m_mainRenderTarget;	// メインのレンダリングターゲット
		RenderTarget m_luminanceRT;			// 輝度抽出の結果（画面サイズ）
		RenderTarget m_dofRT;               // DoF 合成の結果

		Sprite m_copyToFrameBufferSprite;	// mainRT → フレームバッファ
		Sprite m_copyBlurToFrameBufferSprite;   // ボケ版を画面へ運ぶ
		Sprite m_luminanceSprite;			// mainRT → luminanceRT
		Sprite m_bloomAddSprite;
		Sprite       m_icingSprite;         // 着氷の画面エフェクト（画面の上に重ねる）
		IcingCb      m_icingCb;
		Sprite       m_rainSprite;          // 雨の画面エフェクト
		RainCb       m_rainCb;
		Sprite       m_dofSprite;           // mainRT + ボケ版 → dofRT
		Sprite       m_copyDofToFrameBufferSprite;

		std::vector<Model*> m_shadowCasters;
		std::vector<Model*> m_models;
		std::vector<std::function<void(RenderContext&)>> m_uiDraws;   // UI の描画予約（最後に呼ぶ）
		struct TransModel { Model* model; int numInstance; };
		RenderStats m_stats;   // 直前の Execute の記録（FPS の調査）
		std::vector<TransModel> m_transModels;   // 半透明モデルのリスト（不透明の後に描く）

		float m_skyColor[4] = { 0.5f, 0.65f, 0.9f, 60000.0f };	// alpha = camera distance. sky = very far
		Vector3 m_shadowFocus = { 0.0f, 0.0f, 0.0f };
		float m_shadowArea = 2000.0f;

		float m_screenBlurPower = 0.0f;

	};
}