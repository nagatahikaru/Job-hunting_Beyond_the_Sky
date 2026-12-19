#pragma once
#include "../../Effect/ParticleSystem.h"
#include "../../Object/Terrain/Terrain.h"
#include "../../Object/Base/AirBase.h"

class VisualManager;

/// <summary>
/// 勝ったときのリザルトの後ろの 3D：基地への帰還。操縦はすべて自動（決まった道の上を動かす）。
///   近づく → 接地 → 減速 → 格納庫の前で止まる、の 4 カット。最後は、止まった機体のまわりをゆっくり回り続ける。
/// 基地は、出撃した基地（海・山・街）。空は夕方。作る・片付けるのは GameLoop の ResultScene（DeleteGO の前に Cleanup を呼ぶ）。
/// </summary>
class ReturnToBase : public IGameObject
{
public:
	/// <summary>帰る基地（出撃した基地）を決める。NewGO のすぐあとに呼ぶ。</summary>
	void Setup(BaseKind base) { m_kind = base; }
	bool Start() override;
	void Update() override;
	void Render(RenderContext& rc) override;
	void Cleanup();

private:
	void SetupSky();
	void PlacePlane(const Vector3& basePos, float yawDeg, float pitchDeg);
	void LookAtPlane(const Vector3& eye, float lookUp);

	BaseKind m_kind = BaseKind::Sea;
	VisualManager* m_visual = nullptr;
	Terrain m_terrain;
	AirBase m_base;
	ModelRender m_plane, m_gear;
	ParticleSystem m_particles;
	Vector3 m_planePos = Vector3::Zero;
	float m_time = 0.0f;
	bool  m_touched = false;        // 接地の煙を出したか
	bool  m_spoke = false;          // 管制塔の声を流したか
	float m_savedNear = 0.0f, m_savedFar = 0.0f;
	bool  m_saved = false;
};
