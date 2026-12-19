#pragma once
#include "BaseKind.h"
#include "../Terrain/Terrain.h"

/// <summary>
/// 味方の基地（滑走路のある島・盆地・公園）。作戦の場所から遠く離れた「基地の世界」（BASE_WORLD）に置く。
/// 種類（海・山・街）ごとに、まわりの地形も持つ。出撃の離陸と、勝ったときの帰還のリザルトで使う。
/// 滑走路は南北で、離陸は +Z（北）へ向かう。
/// 戦闘では、島と建物を GroundField に足し、基地の区域を決めて、ぶつかるようにする。
/// </summary>
class AirBase
{
public:
	/// <summary>戦闘用：まわりの地形を置き、滑走路の高さを測って、ぶつかる形と区域を足す。</summary>
	void InitForBattle(BaseKind kind);
	/// <summary>見た目だけ（リザルト用）。</summary>
	void InitForView(BaseKind kind);
	/// <summary>ぶつかる形と区域を消す。作戦の空へ移ったときと、戦闘の片付けで呼ぶ。</summary>
	void Release();

	/// <summary>まわりの地形（あれば）の更新。毎フレーム。</summary>
	void Update();
	/// <summary>まわりの地形と基地を描く。</summary>
	void Draw(RenderContext& rc);

	bool IsInited() const { return m_inited; }
	/// <summary>基地の中の場所（滑走路の真ん中が原点、地面が高さ 0）を、ワールドの場所にする。</summary>
	Vector3 At(float x, float height, float z) const { return Vector3(m_center.x + x, m_center.y + height, m_center.z + z); }
	float DeckY() const { return m_center.y; }
	/// <summary>ワールドの (x, z) が基地の島の上なら、その地面の高さ。外なら 0。</summary>
	float HeightAt(float x, float z) const;
	/// <summary>滑走路の北の端（ワールドの z）。</summary>
	float RunwayEndZ() const;

private:
	void InitLand(BaseKind kind);
	void InitModels();

	static const int PARKED = 3;      // 駐機している機体の数
	bool m_inited = false;
	Vector3 m_center = Vector3::Zero;
	Terrain m_land;                   // まわりの地形（海の基地では使わない。海は作戦の地形の海を使う）
	bool m_hasLand = false;
	ModelRender m_model;
	ModelRender m_parked[PARKED];
	ModelRender m_parkedGear[PARKED];
};
