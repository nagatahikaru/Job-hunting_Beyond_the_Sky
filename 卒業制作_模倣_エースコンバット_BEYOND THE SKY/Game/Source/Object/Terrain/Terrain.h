#pragma once
#include "TerrainType.h"
#include "TerrainHeight.h"
#include "SeaSurface.h"
#include <vector>

/// 地面（高さ 0 m = 海面）。海は常に敷き、その上に種類ごとのモデルを置く。
/// Game から Init / Update / Draw / CrashAircraft を呼ぶだけ。地形の中身は、ここに閉じ込める。
class Terrain
{
public:
	~Terrain();
	void Init(TerrainType type);
	/// ミッション選択の背景用：見た目だけ用意する（当たり判定の表は作らず、GroundField にも登録しない。軽い）。
	void InitPreview(TerrainType type);
	/// <summary>
	/// 見た目だけ（InitPreview と同じ）で、陸のモデルの真ん中を center（ワールド）に置く。基地のまわりの陸に使う。
	/// ふつうの Init は「出撃位置が原点」になるように陸をずらすが、こちらはそのずれを使わない。
	/// turnAround = true なら、陸を 180 度回して置く（北と南が逆になる）。
	/// 海は敷かない（作戦の地形が敷いた広い海をそのまま使う。2 枚重ねると、ちらつき、波も 2 倍の速さになる）。
	/// </summary>
	void InitPreviewAt(TerrainType type, const Vector3& center, bool turnAround);
	/// <summary>陸を描くか（海は描く）。基地にいる間は、作戦の陸を隠す。</summary>
	void SetLandVisible(bool visible) { m_landVisible = visible; }
	/// 陸の真ん中（ワールドの x, z。y は 0）。海だけなら原点。
	Vector3 LandCenter() const { return m_center; }
	/// 陸の広さの半分（m）。海だけなら、見せたい範囲の目安。
	float LandHalfSize() const { return m_halfSize; }
	void Update();
	void Draw(RenderContext& rc);
	TerrainType GetType() const { return m_type; }

	/// ワールドの (x, z) の地面の高さ（海の上は 0）。陸を何枚も並べたときは、いちばん高い所。
	float HeightAt(float x, float z) const;

	/// (x, z) から radius の範囲にかかる地面の三角形を集める（ワールドの位置で、3 つずつ）。InitPreview でも使える。
	/// 高さの表（HeightAt）は 1 マス 約 80 m で粗く、地面に物を置くと浮いたり埋まったりするので、正確な高さが要るときに使う。
	/// モデルの三角形を全部見るので重い。準備のときに 1 回だけ呼ぶ。
	void CollectTriangles(float x, float z, float radius, std::vector<Vector3>& out) const;

	/// 地面か海に触れた機体を墜落させる（爆発して消え、自機ならミッション失敗になる）。毎フレーム呼ぶ。
	void CrashAircraft();

private:
	void InitCommon(TerrainType type, bool withHeight, const Vector3& shift = Vector3::Zero, bool withSea = true);
	bool m_landVisible = true;
	bool m_turnAround = false;   // 陸を 180 度回して置いたか（InitPreviewAt だけ）
	TerrainType m_type = TerrainType::Sea;
	SeaSurface  m_sea;     // 海面（y=0）。山の裾が海面下に沈むので、どの種類でも敷く

	// 陸：モデルを置く（今はどの種類も 1 枚。海岸・内陸は、専用の 1 枚の地形モデル。何枚も並べる仕組みは残してある）
	static const int MAX_TILES = 9;    // 並べる陸の数の上限
	static const int MODEL_KINDS = 5;  // 陸のモデルの種類（山・町・山の谷の町・海岸・内陸）
	struct Tile { int model; float dx, dz; };   // どのモデルを、ワールドのどこ（モデルの真ん中）に置くか
	ModelRender m_lands[MAX_TILES];
	Tile m_tiles[MAX_TILES] = {};
	int  m_tileCount = 0;
	TerrainHeight m_heights[MODEL_KINDS];   // 当たり判定用の高さの表（モデルごとに 1 つ作って、並べた場所の数だけずらして使う）
	bool m_hasLand = false;
	Vector3 m_center = Vector3::Zero;   // 陸の真ん中
	float m_halfSize = 8000.0f;         // 陸の広さの半分（m）
};
