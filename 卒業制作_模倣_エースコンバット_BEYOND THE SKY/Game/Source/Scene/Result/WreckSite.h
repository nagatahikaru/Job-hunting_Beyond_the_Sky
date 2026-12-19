#pragma once
#include "../../Effect/ParticleSystem.h"
#include "../../Object/Terrain/Terrain.h"

#include <vector>

class VisualManager;

/// <summary>
/// 自機が落ちて負けたときのリザルトの後ろの 3D。戦闘で、実際に落ちた場所を映す。
///   陸：焦げた地面に破片が散らばり、煙と炎が上がる。
///   海：翼や尾翼が波にゆれて浮かび、まわりに油の膜と、薄い煙。
/// 作る・片付けるのは GameLoop の ResultScene（DeleteGO の前に Cleanup を呼ぶ）。
/// </summary>
class WreckSite : public IGameObject
{
public:
	/// <summary>地形と、落ちた場所を決める。NewGO のすぐあとに呼ぶ。</summary>
	void Setup(TerrainType terrain, const Vector3& fallPos, bool sea) { m_type = terrain; m_center = fallPos; m_sea = sea; }
	bool Start() override;
	void Update() override;
	void Render(RenderContext& rc) override;
	void Cleanup();

private:
	struct Debris
	{
		ModelRender model;
		Vector3 pos;
		Quaternion rot;        // 置いたときの向き（波の傾きは、これに足す）
		float sink = 0.0f;     // 海：どれだけ沈んでいるか（m）
	};
	float GroundAt(float x, float z) const;                       // 地面の正確な高さ（海なら 0）
	Quaternion SlopeRot(float x, float z, float span) const;      // 地面の傾きに合わせる回転
	void SetupSky();
	void SetupLand();
	void SetupSea();
	void SetupSmoke();
	void ChooseCamera();          // 地形に隠れない向きを選ぶ
	void UpdateFloat();           // 海：波に合わせて揺らす
	void UpdateCamera();

	static const int DEBRIS_MAX = 18;
	TerrainType m_type = TerrainType::Sea;
	bool m_sea = false;
	Vector3 m_center = Vector3::Zero;      // 落ちた場所（y は地面の高さ）
	VisualManager* m_visual = nullptr;
	Terrain m_terrain;

	Debris m_debris[DEBRIS_MAX];
	int m_debrisCount = 0;
	ModelRender m_stain[3];                // 焦げ跡、または油の膜
	int m_stainCount = 0;
	std::vector<Vector3> m_ground;         // 陸：落ちた場所のまわりの、地面の三角形（3 つずつ）
	ParticleSystem m_particles;
	ParticleEmitter m_smoke, m_fire[3];
	Vector3 m_firePos[3];
	float m_viewAngle = 0.0f;
	float m_time = 0.0f;
	float m_savedNear = 0.0f, m_savedFar = 0.0f;
	bool  m_saved = false;
};
