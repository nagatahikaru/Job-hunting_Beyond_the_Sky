#pragma once
#include <array>
#include <vector>
#include <algorithm>
#include "CloudField.h"

/// <summary>
/// 雲の見た目。CloudField の球ひとつひとつを、ふわっとした半透明の球として描く。
/// カメラに近い順に MAX_PUFFS 個まで描く（モデルを使い回して、重くならないように）。
/// </summary>
// 雲の見た目。CloudField の球ひとつひとつを、ふわっとした半透明の球として描く。
//  - 球のモデルは、空の sky.tkm を使い回す（形は球なら何でもいい。大きさはシェーダーで決める）
//  - 描く数は、カメラに近い順に MAX_PUFFS 個まで（モデルを使い回して、重くならないように）
//  - 半透明なので「遠い → 近い」の順に描く。描く先は RenderingEngine の半透明リスト
class CloudRenderer
{
public:
	static constexpr int   MAX_PUFFS = 80;
	static constexpr float VIEW_RANGE = 16000.0f;   // これより遠い雲は描かない（霧の向こう）
	static constexpr float OPACITY = 0.5f;          // 球1個の濃さ（表と裏の2枚が重なる）
	static constexpr float FADE_IN_BAND = 0.3f;     // 見え始める距離の手前、この割合の幅で、雲を少しずつ濃くする（急に出てこないように）

	/// <summary>描画用のモデルを作る。雲のデータ（CloudField::Generate）ができたあとに 1 回呼ぶ。</summary>
	void Init();

	// camPos : カメラ位置、toSun : 太陽へ向かう向き（正規化済み）
	/// <summary>描く雲を選んで、置く。近い順に MAX_PUFFS 個を選び、遠い順に並べる。毎フレーム 1 回。</summary>
	/// <param name="camPos">カメラの位置。</param>
	/// <param name="toSun">太陽へ向かう向き（正規化済み）。</param>
	/// <param name="sunColor">太陽光の色。</param>
	/// <param name="ambient">環境光の色（雲の影の色になる）。</param>
	void Update(const Vector3& camPos, const Vector3& toSun, const Vector3& sunColor, const Vector3& ambient);

	/// <summary>描画を予約する（半透明リストに積む）。毎フレーム 1 回。</summary>
	void Draw(RenderContext& /*rc*/);

	/// <summary>いま描いている雲の個数（デバッグ表示用）。</summary>
	int GetDrawCount() const { return m_count; }   // デバッグ表示用

private:
	struct Cb {                 // cloudPuff.fx の CloudCb と同じ並び（合計64バイト。float3 の後ろに float を詰める）
		float toSun[3];  float opacity;
		float sunColor[3]; float radius;
		float ambient[3];  float pad0;
		float camPos[3];   float fadeFar;
	};
	struct Item { float d2; CloudVolume v; };   // 球をそのまま持つ（マスの雲は、置いた雲の一覧の中にないため）

	std::array<Model, MAX_PUFFS> m_model;
	std::array<Cb, MAX_PUFFS>    m_cb = {};
	std::vector<Item>            m_work;
	int  m_count = 0;
	bool m_inited = false;
};
