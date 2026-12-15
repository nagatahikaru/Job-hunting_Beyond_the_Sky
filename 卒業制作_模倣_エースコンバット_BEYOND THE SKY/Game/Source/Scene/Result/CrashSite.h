#pragma once
#include "../../Effect/ParticleSystem.h"

struct ModelProfile;
class VisualManager;

/// <summary>
/// リザルトの後ろの 3D：墜落現場（地面・海にぶつかって負けたとき）。
///   ・地面（crashsite.tkm。草地・土・焦げた穴・岩・木・破片。make_result_scenes.ps1 で作った自作のモデル）に、
///     自機のモデルを、機首から斜めに地面へ刺さった形で置く。
///   ・残骸から黒い煙の柱が上がり、根元に火がちらつく（パーティクル。この場面だけの ParticleSystem を持つ）。
///   ・カメラは、少し離れた低い所から、煙の柱を見上げる向きで、ゆっくり近づく。
///   ・空と雲は VisualManager（タイトルと同じ作り方）。
/// 作る・片付けるのは GameLoop の ResultScene（片付けは、DeleteGO の前に Cleanup を呼ぶ）。
/// </summary>
class CrashSite : public IGameObject
{
public:
	bool Start() override;
	void Update() override;
	void Render(RenderContext& rc) override;

	/// <summary>空・雲・カメラの近い遠いを片付ける。DeleteGO の前に 1 回呼ぶ。</summary>
	void Cleanup();

private:
	void SetupSky();                  // 光・雲・空
	void SetupSmoke();                // 煙と火の出し方
	void UpdateCamera(float dt);      // 煙の方を見ながら、ゆっくり近づく

	VisualManager* m_visual = nullptr;
	ModelRender m_ground;                      // 墜落現場の地面
	ModelRender m_wreck;                       // 地面に刺さった自機
	const ModelProfile* m_profile = nullptr;   // 機体の大きさと向きの補正
	ParticleSystem m_particles;                // この場面だけの煙と火
	ParticleEmitter m_smoke;                   // 残骸の真ん中から上がる、太い黒い煙
	ParticleEmitter m_tailSmoke;               // 後ろのエンジンから上がる、細い煙
	ParticleEmitter m_fire;                    // 根元の火
	float m_time = 0.0f;                       // 場面が始まってからの秒
	float m_savedNear = 0.0f;                  // 来たときのカメラの近い・遠い（Cleanup で戻す）
	float m_savedFar = 0.0f;
	bool  m_saved = false;
};
