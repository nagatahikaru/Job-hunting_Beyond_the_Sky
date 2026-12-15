#pragma once

struct ModelProfile;

/// <summary>
/// 整備場の 3D（作業表 ⑥）。ミッション選択 → ロード（ブリーフィング）→ 整備場 → 戦闘 の、整備場の部屋と自機を見せる。
///   ・部屋（hangar.tkm。箱を組んだ自作のモデル）は、地面の下の離れた所（HANGAR_ORIGIN）に、閉じた箱として置く。
///     ロード済みの戦闘の世界（空・地形・雲）は Game が戦闘を始めるまで描かないので、箱の中からは何も見えない。
///   ・自機のモデルを部屋の真ん中に置き、カメラはそのまわりをゆっくり回る。
///   ・光（向き・色・環境光・点光源）とカメラの近い・遠いは、来たときの値を覚えておき、Cleanup で元に戻す（戦闘に持ち越さない）。
/// 作る・消すのは GameLoop の HangarScene。選ぶ画面（文字と枠）は HangarUI。
/// </summary>
class Hangar : public IGameObject
{
public:
	bool Start() override;
	void Update() override;
	void Render(RenderContext& rc) override;

	/// <summary>光とカメラを、来たときの値に戻す。消す前に 1 回呼ぶ。</summary>
	void Cleanup();

private:
	void UpdateCamera(float dt);

	ModelRender m_room;                    // 整備場の部屋
	ModelRender m_plane;                   // 自機
	const ModelProfile* m_profile = nullptr;
	LightData m_savedLight;                // 来たときの光
	float m_savedNear = 0.0f;
	float m_savedFar = 0.0f;
	bool  m_saved = false;
	float m_angle = 0.0f;                  // カメラが回った角度（度）
};
