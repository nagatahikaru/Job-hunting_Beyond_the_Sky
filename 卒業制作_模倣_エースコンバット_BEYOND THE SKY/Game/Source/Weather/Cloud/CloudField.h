#pragma once
#include <vector>
#include <cmath>
#include <cstdint>
#include <unordered_map>

/// <summary>雲の 1 個（球）。ふわっとした雲は、これをいくつも重ねて作る。</summary>
struct CloudVolume
{
	Vector3 center;
	float   radius;
};

/// <summary>
/// 空に浮かぶ雲の集まり。「ある位置の雲の濃さ」を答えるのが仕事。
/// 見た目（CloudRenderer）と当たり判定（着氷・ロックオン）は、同じ球のデータを使うので、ずれない。
///
/// 雲は 2 種類ある。
///  1. 置いた雲（m_volumes）：嵐の雨雲・タイトル画面の雲など、Add / Generate で置いたもの。範囲 ±areaHalf の中で風に流れる。
///  2. マスの雲（EnableCells で有効にする）：マップを CELL_SIZE 四方のマスに分け、マスごとに決まった雲を、近くで必要になったときだけ作る。
///     マスの番号から乱数を決めるので、同じ場所には、いつ来ても同じ雲がある（地図に固定された空）。
///     作るのは近くのマスだけ、しばらく使わないマスは捨てるので、マップ全体に雲を置いても重くならない。
///     マスの雲は、空気ごと風に流れる（マスの座標を、風で流れた分だけずらして考える）。
/// </summary>
class CloudField
{
public:
	// ---- マスの雲の調整値（ここを変えるだけで、空の様子が変わる）----
	static constexpr float CELL_SIZE = 8000.0f;          // マスの一辺（m）。大きな雲の広がり（約 5 km）より大きくする
	static constexpr int   CELL_CLUSTERS_MAX = 4;        // 1 マスの、普通の雲の塊の最大数（雲の多い地域で）
	static constexpr float BIG_CLOUD_CHANCE = 0.3f;      // 1 マスに大きな雲が出る確率（雲の多い地域で）
	static constexpr float HIGH_CLOUD_CHANCE = 0.25f;    // 1 マスに、高い所の薄い氷の雲が出る確率
	static constexpr float HIGH_CLOUD_MIN = 9500.0f;     // 高い所の雲の高さ（Altitude.h の CLOUD_ICE_MAX より上。長く居ると機体が傷む）
	static constexpr float HIGH_CLOUD_MAX = 11500.0f;
	static constexpr int   REGION_CELLS = 5;             // 雲の多い地域・晴れた地域の大きさ（マス何個分か）
	static constexpr float START_CLEAR_RADIUS = 10000.0f; // 開始地点からこの距離の中は、雲を減らす（戦い始めの視界を確保）
	static constexpr float START_CLEAR_MUL = 0.35f;      // その中の、雲の量の倍率
	static constexpr float CELL_KEEP_TIME = 8.0f;        // この秒数使われなかったマスは、捨てる（また近づけば同じ雲を作り直す）

	/// <summary>雲の唯一のインスタンスを取得する（どこからでも CloudField::Get() で使える）。</summary>
	static CloudField& Get();

	/// <summary>雲をすべて消す（マスの雲も止める）。</summary>
	void Clear();

	/// <summary>マスの雲を有効にする。seed が同じなら、マップのどこでも毎回同じ空になる。</summary>
	void EnableCells(unsigned seed);
	/// <summary>マスの雲が有効か。</summary>
	bool IsCellsEnabled() const { return m_cellsEnabled; }

	/// <summary>風で雲を流す（水平だけ）。置いた雲は ±areaHalf を出ると反対側から入る。マスの雲は空気ごと流れる。使わないマスの片付けもここで行う。</summary>
	/// <param name="vx">風の X 方向の速さ。</param>
	/// <param name="vz">風の Z 方向の速さ。</param>
	/// <param name="dt">経過秒。</param>
	void Drift(float vx, float vz, float dt);
	/// <summary>雲の球を 1 個置く（置いた雲）。</summary>
	void Add(const Vector3& center, float radius) { m_volumes.push_back({ center, radius }); }

	/// <summary>
	/// 位置 p から range 以内にあるかもしれない雲の球を、1 個ずつ f(const CloudVolume&) に渡す。
	/// 置いた雲はすべて、マスの雲は近くのマスの分だけ渡す（遠い球も混ざるので、距離は f の側で調べる）。
	/// </summary>
	template <class F>
	void ForEachVolumeNear(const Vector3& p, float range, F f) const
	{
		for (const CloudVolume& v : m_volumes) f(v);
		if (!m_cellsEnabled) return;
		// マスの雲は「空気の座標」（風で流れた分を引いた座標）で決まっている
		const float ax = p.x - m_windX;
		const float az = p.z - m_windZ;
		const int cx = CellIndex(ax), cz = CellIndex(az);
		const int r = static_cast<int>(std::ceil(range / CELL_SIZE));   // 範囲の外まで広がった雲も拾うため、1 マス余分に見る
		for (int iz = cz - r; iz <= cz + r; iz++) {
			for (int ix = cx - r; ix <= cx + r; ix++) {
				const std::vector<CloudVolume>& vols = GetCell(ix, iz);
				for (const CloudVolume& v : vols) {
					CloudVolume w = v;
					w.center.x += m_windX;
					w.center.z += m_windZ;
					f(w);
				}
			}
		}
	}

	/// <summary>ある位置の雲の濃さを返す。球が重なったら、濃いほうを採る。表面はふわっと薄い（smoothstep）。</summary>
	/// <param name="p">調べたい位置（ワールド座標）。</param>
	/// <returns>0 = 雲なし、1 = 雲の中心。着氷・ロックオンの判定に使う。</returns>
	float DensityAt(const Vector3& p) const;

	/// <summary>いちばん近い雲の、表面までの距離と方向を返す（AI が雲から出るとき・デバッグ表示に使う）。</summary>
	/// <param name="p">基準の位置。</param>
	/// <param name="outDistance">雲の表面までの距離（出力）。雲の中ならマイナス。</param>
	/// <param name="outDir">その雲の中心の方向（出力。正規化済み）。</param>
	/// <returns>近くに雲が 1 つもなければ false。</returns>
	bool Nearest(const Vector3& p, float& outDistance, Vector3& outDir) const;

	/// <summary>嵐の上に、雨雲の塊を置く。雲は風で流れる嵐と同じ速さで流れるので、雨雲と雨の場所はずれない。</summary>
	/// <param name="center">塊の中心（高さも指定する）。</param>
	/// <param name="spread">横に広がる範囲。嵐の半径の 6 割くらいが目安。</param>
	/// <param name="puffs">球の数。</param>
	/// <param name="seed">乱数の種。同じなら同じ形になる。</param>
	void AddStormCloud(const Vector3& center, float spread, int puffs, unsigned seed);

	/// <summary>雲を ±areaHalf の範囲にランダムに置く（置いた雲。タイトル画面などで使う）。seed が同じなら、毎回同じ配置になる。</summary>
	void Generate(unsigned seed, int numClusters = 24, float areaHalf = 12000.0f);

	/// <summary>大きな雲を、ランダムな位置に count 個置く（置いた雲）。seed が同じなら、毎回同じ配置。</summary>
	void AddBigClouds(unsigned seed, int count, float areaHalf);

	/// <summary>置いた雲の球の数（マスの雲は数えない）。</summary>
	size_t Count() const { return m_volumes.size(); }

	/// <summary>置いた雲の球を、n 個になるまで後ろから消す（全域ストームが収まったとき、雨雲だけを消すのに使う）。</summary>
	void Truncate(size_t n) { if (n < m_volumes.size()) m_volumes.erase(m_volumes.begin() + n, m_volumes.end()); }

	/// <summary>いま作ってあるマスの数（デバッグ表示用）。</summary>
	size_t CellCount() const { return m_cells.size(); }

private:
	CloudField() {}

	// 自前の乱数（毎回同じ結果にするため。rand() は環境で変わる）
	struct Rng
	{
		unsigned s;
		float Next01() { s = s * 1664525u + 1013904223u; return static_cast<float>((s >> 8) & 0xFFFF) / 65535.0f; }
		float Range(float a, float b) { return a + (b - a) * Next01(); }
	};

	// 作ったマス 1 つ分（球は「空気の座標」で持つ）
	struct Cell
	{
		std::vector<CloudVolume> volumes;
		float lastUsed = 0.0f;   // 最後に使われた時刻（片付けに使う）
	};

	// 中心 c のまわりに、半径がばらばらの球を n 個ばらまいて、ひとかたまりの雲にする（out に足す）
	static void AppendCluster(std::vector<CloudVolume>& out, const Vector3& c, int n, float spread, float rMin, float rMax, Rng& rng);
	void AddCluster(const Vector3& c, int n, float spread, float rMin, float rMax, Rng& rng) { AppendCluster(m_volumes, c, n, spread, rMin, rMax, rng); }

	// ---- マスの雲 ----
	static int CellIndex(float coord) { return static_cast<int>(std::floor(coord / CELL_SIZE)); }
	static int64_t CellKey(int ix, int iz) { return (static_cast<int64_t>(ix) << 32) ^ static_cast<uint32_t>(iz); }
	unsigned CellSeed(int ix, int iz, unsigned salt) const;   // マスの番号から決まる乱数の種
	float Cloudiness(int ix, int iz) const;                   // そのマスの雲の多さ（0 = 晴れ、1 = 曇り）。地域ごとになめらかに変わる
	void BuildCell(int ix, int iz, std::vector<CloudVolume>& out) const;
	const std::vector<CloudVolume>& GetCell(int ix, int iz) const;   // なければ作る（const でも中身を作れるよう、m_cells は mutable）

	static constexpr float DEFAULT_AREA_HALF = 12000.0f;   // 置いた雲の範囲の初期値（Game の嵐 StormField と同じ）
	std::vector<CloudVolume> m_volumes;   // 置いた雲
	float m_areaHalf = DEFAULT_AREA_HALF; // 置いた雲の範囲（Drift で出入りさせる境目）

	bool m_cellsEnabled = false;
	unsigned m_seed = 0;
	float m_windX = 0.0f, m_windZ = 0.0f; // マスの雲が風で流れた量（空気の座標 → ワールドの座標）
	float m_time = 0.0f;
	float m_sweepTimer = 0.0f;
	mutable std::unordered_map<int64_t, Cell> m_cells;
};
