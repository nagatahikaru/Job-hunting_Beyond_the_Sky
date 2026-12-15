#pragma once
#include <vector>
#include <cmath>
#include <random>
#include <algorithm>

/// <summary>嵐の 1 個（水平な円）。この円の中だけ雨が降る。高さは関係ない。</summary>
struct StormCell {
	/// <summary>円の中心（x, z を使う。y は使わない）。</summary>
	Vector3 center = Vector3::Zero;
	/// <summary>円の半径。</summary>
	float radius = 3000.0f;
};

/// <summary>
/// 嵐の場所。「ある位置が、どれくらい嵐の中か」を答えるのが仕事（CloudField の雨版）。
/// 雨の強さ = 嵐の強さ × CoverageAt(位置)。嵐の外では 0、円の縁からだんだん強くなり、中ほどで 1。
/// 嵐は風で流れるので、飛んでいる間に雨雲が近づいたり離れたりする。
/// </summary>
/// <example>
/// StormField::Get().Generate(777, 4, 12000.0f);                          // 開始時に配置
/// StormField::Get().Drift(windX, windZ, dt);                             // 毎フレーム、風で流す
/// float rain = strength * StormField::Get().CoverageAt(cameraPos);       // いまの雨の強さ
/// </example>
class StormField {
public:
	/// <summary>唯一のインスタンスを取得する。</summary>
	static StormField& Get();

	/// <summary>嵐をすべて消す。</summary>
	void Clear() { m_cells.clear(); }

	/// <summary>嵐を 1 個足す。</summary>
	/// <param name="x">中心の X。</param>
	/// <param name="z">中心の Z。</param>
	/// <param name="radius">半径。</param>
	void Add(float x, float z, float radius);

	/// <summary>
	/// 嵐をランダムに配置する。seed が同じなら、毎回同じ配置になる。
	/// 動作確認用に、スタート地点から少し離れた場所に、必ず 1 つ置く（飛んでいくと入れる）。
	/// </summary>
	/// <param name="seed">乱数の種。</param>
	/// <param name="numCells">嵐の数（確認用の 1 つを含む）。</param>
	/// <param name="areaHalf">配置する範囲の半分の広さ（±areaHalf）。風で流れて出た嵐は、反対側から入ってくる。</param>
	void Generate(unsigned int seed, int numCells, float areaHalf);

	/// <summary>風で嵐を流す（水平だけ）。範囲（±areaHalf）を出た嵐は、反対側から入ってくる。</summary>
	/// <param name="vx">風の X 方向の速さ。</param>
	/// <param name="vz">風の Z 方向の速さ。</param>
	/// <param name="dt">経過秒。</param>
	void Drift(float vx, float vz, float dt);

	/// <summary>ある位置が、どれくらい嵐の中か。</summary>
	/// <param name="p">調べたい位置（高さは無視）。</param>
	/// <returns>0 = 嵐の外、1 = 嵐の中。縁（半径の外側 35%）でなだらかに 0 から 1 へ変わる。複数に入っていれば、強いほうを採る。</returns>
	float CoverageAt(const Vector3& p) const;

	/// <summary>いちばん近い嵐の縁までの距離を返す（デバッグ表示用）。</summary>
	/// <param name="p">基準の位置。</param>
	/// <param name="outEdgeDistance">嵐の縁までの距離（出力）。嵐の中ならマイナス。</param>
	/// <returns>嵐が 1 つもなければ false。</returns>
	bool NearestEdgeDistance(const Vector3& p, float& outEdgeDistance) const;

	/// <summary>嵐の一覧を取得する。</summary>
	const std::vector<StormCell>& GetCells() const { return m_cells; }

private:
	std::vector<StormCell> m_cells;
	float m_areaHalf = 12000.0f;
};
