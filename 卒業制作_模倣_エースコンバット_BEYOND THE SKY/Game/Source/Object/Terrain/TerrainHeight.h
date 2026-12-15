#pragma once
#include <vector>

/// <summary>
/// 地形の高さの表。tkm（Z-up）の三角形を、上から見た格子に敷きつめて作る。
/// 地面・山・建物に機体が触れたかどうかを、HeightAt で調べるために使う。モデルを描くのとは別物。
/// </summary>
class TerrainHeight
{
public:
	/// <summary>tkm から高さの表を作る。hScale は横（X・Z）、vScale は高さの倍率で、見た目と同じ値を渡す。offsetX/Z は地形をワールドで動かした量。</summary>
	bool Build(const char* tkmPath, float hScale, float vScale, float offsetX, float offsetZ);

	/// <summary>表を空にする（高さ 0 = 海面だけになる）。</summary>
	void Clear();

	/// <summary>ワールドの (x, z) の地面の高さ（m）。表の外と、何も無い所は 0。</summary>
	float HeightAt(float worldX, float worldZ) const;

private:
	float CellAt(int ix, int iz) const;
	void Rasterize(const float* a, const float* b, const float* c);

private:
	std::vector<float> m_cells;
	int   m_size = 0;        // 格子の一辺の数
	float m_minX = 0.0f;
	float m_minZ = 0.0f;
	float m_cellSize = 1.0f;
};
