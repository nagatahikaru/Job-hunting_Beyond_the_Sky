#pragma once
#include <vector>

class TerrainHeight;

/// <summary>
/// 地面（山・町・海）の高さを、どこからでも調べる窓口。CloudField / WindField と同じ作りで、GroundField::Get() で使う。
/// 地形（Terrain）が自分の高さの表を登録するので、使う側は、地形のことを知らなくてよい。
/// 地形が登録されていないときは、海（高さ 0）として答える。
/// </summary>
class GroundField
{
public:
	static GroundField& Get();

	/// <summary>高さの表を 1 つだけ登録する（前の登録は外す）。</summary>
	void SetSource(const TerrainHeight* source) { m_sources.clear(); if (source) m_sources.push_back({ source, 0.0f, 0.0f }); }
	/// <summary>
	/// 高さの表を足す（作業表 No.43：陸のモデルを何枚も並べて、大きな陸を作るとき）。
	/// 同じ表を、ずらして何度も使える（ワールドの (x, z) の高さ = 表の (x - dx, z - dz) の高さ）。重なった所は、高いほう。
	/// </summary>
	void AddSource(const TerrainHeight* source, float dx, float dz) { if (source) m_sources.push_back({ source, dx, dz }); }
	/// <summary>この表の登録を、全部外す。</summary>
	void ClearSource(const TerrainHeight* source);

	/// <summary>
	/// 地面のいちばん低い高さ（m）を決める。表の外（地図の外）も、この高さとして答える。
	/// 内陸（海の無い地形）で、船が地図の外の海に出ないようにするのに使う。owner は決めた人（外すときの目印）。
	/// </summary>
	void SetFloor(float height, const void* owner) { m_floor = height; m_floorOwner = owner; }
	/// <summary>owner が決めた低さを外して、海（高さ 0）に戻す。owner が nullptr なら、だれが決めたかに関係なく外す。</summary>
	void ClearFloor(const void* owner) { if (owner == nullptr || owner == m_floorOwner) { m_floor = 0.0f; m_floorOwner = nullptr; } }

	/// <summary>ワールドの (x, z) の地面の高さ（m）。</summary>
	float HeightAt(float x, float z) const;

	/// <summary>
	/// 今の向きのまま進んだときの、これから数秒の間の「地面までの高さ」の、いちばん低い値（m）。
	/// 地面に近づいているか（引き起こしが要るか）を調べるのに使う。
	/// </summary>
	float MinClearanceAhead(const Vector3& pos, const Vector3& forward, float speed) const;

	/// <summary>(x, z) を中心に、半径 radius の中の、いちばん高い地面の高さ（m）。出撃や巡回の高さを決めるのに使う。</summary>
	/// <param name="step">調べる間隔（m）。小さいほど正確だが、重い。</param>
	float MaxHeightAround(float x, float z, float radius, float step = 1000.0f) const;

	/// <summary>
	/// 水平に、向き dir へ distance 進む間の、いちばん高い地面の高さ（m）。
	/// 上を向いていても下を向いていても、「この先の山」を見落とさないように、水平の道筋で調べる。
	/// </summary>
	float MaxHeightAlong(const Vector3& pos, const Vector3& dir, float distance, float step = 500.0f) const;

	/// <summary>地形の上に置いた四角い物（基地の島・格納庫など）を足す。高さの答えに混ざる。</summary>
	void AddBox(float minX, float maxX, float minZ, float maxZ, float top) { m_boxes.push_back({ minX, maxX, minZ, maxZ, top }); }
	/// <summary>足した四角を全部消す。</summary>
	void ClearBoxes() { m_boxes.clear(); }
	/// <summary>足した四角だけの高さ（無い所は 0）。</summary>
	float BoxHeightAt(float x, float z) const;

	/// <summary>
	/// 基地の区域を決める（中心 (x, z) から half m の四角）。区域の中は、作戦の地形と内陸の床を見ず、
	/// 足した四角（基地の島と建物）だけで高さを答える。基地は作戦から遠く離れた別の場所にあるため。
	/// </summary>
	void SetBaseZone(float x, float z, float half) { m_zoneX = x; m_zoneZ = z; m_zoneHalf = half; }
	void ClearBaseZone() { m_zoneHalf = 0.0f; }
	/// <summary>(x, z) が基地の区域の中か。</summary>
	bool InBaseZone(float x, float z) const { return m_zoneHalf > 0.0f && x > m_zoneX - m_zoneHalf && x < m_zoneX + m_zoneHalf && z > m_zoneZ - m_zoneHalf && z < m_zoneZ + m_zoneHalf; }

private:
	struct Box { float minX, maxX, minZ, maxZ, top; };
	std::vector<Box> m_boxes;
	struct Source { const TerrainHeight* height; float dx, dz; };
	std::vector<Source> m_sources;   // 登録された高さの表（空なら、海だけ）
	float m_floor = 0.0f;            // 地面のいちばん低い高さ（ふつうは海面の 0）
	const void* m_floorOwner = nullptr;
	float m_zoneX = 0.0f, m_zoneZ = 0.0f, m_zoneHalf = 0.0f;   // 基地の区域（half が 0 なら無い）
};
