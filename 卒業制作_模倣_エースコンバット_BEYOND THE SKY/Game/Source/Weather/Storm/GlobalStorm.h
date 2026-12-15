#pragma once
#include <cstddef>

/// <summary>
/// 全域ストーム。ステージ全体を覆う巨大な嵐で、出撃ごとに低い確率（5%）で発生する。
/// StormField（小さな嵐の円）とは別に管理する。雨の強さは、両方の強いほうを採る（VisualManager::UpdateWeather）。
/// 現実の嵐と同じく、発達（だんだん強まる）→ 最盛期 → 衰退（だんだん弱まる）と進み、風と自前の流れで動く。
/// 発生すると、ステージ全体に雨雲（CloudField の雲）を置く。収まると、その雲を消す。
/// </summary>
/// <example>
/// GlobalStorm::Get().Reset();                                     // 出撃の開始時
/// GlobalStorm::Get().Start(Vector3::Zero, seed);                  // 発生させる（確率の判定は VisualManager）
/// GlobalStorm::Get().Update(dt, windX, windZ);                    // 毎フレーム（VisualManager が呼ぶ）
/// float rain = strength * GlobalStorm::Get().CoverageAt(camPos);  // いまの雨の割合
/// </example>
class GlobalStorm
{
public:
	/// <summary>段階（Idle = 起きていない）。</summary>
	enum class Phase { Idle, Forming, Mature, Dissipating };

	/// <summary>唯一のインスタンスを取得する。</summary>
	static GlobalStorm& Get();

	/// <summary>起きていない状態に戻す。雲のデータを作り直したあと（出撃の開始時）に呼ぶ。雲は消さない。</summary>
	void Reset() { m_phase = Phase::Idle; m_strength = 0.0f; m_time = 0.0f; }

	/// <summary>嵐を発生させる。すでに起きていれば何もしない。ステージ全体に雨雲を置く。</summary>
	/// <param name="center">嵐の中心の初期位置（x, z を使う）。</param>
	/// <param name="seed">雨雲の配置の乱数の種。</param>
	void Start(const Vector3& center, unsigned seed);

	/// <summary>段階を進め、嵐を流す。毎フレーム 1 回。</summary>
	/// <param name="dt">経過秒。</param>
	/// <param name="windX">風の X 方向の速さ。</param>
	/// <param name="windZ">風の Z 方向の速さ。</param>
	void Update(float dt, float windX, float windZ);

	/// <summary>ある位置の雨の割合（0〜1）。嵐の強さ × 中心からの距離による強弱（縁でも一定以上は降る）。</summary>
	float CoverageAt(const Vector3& p) const;

	/// <summary>嵐の強さ（0〜1）。</summary>
	float Strength() const { return m_strength; }

	/// <summary>嵐が起きているか。</summary>
	bool IsActive() const { return m_phase != Phase::Idle; }

	/// <summary>いまの段階。</summary>
	Phase GetPhase() const { return m_phase; }

private:
	GlobalStorm() {}

	// 段階を次へ進める（時間のカウントを 0 に戻す）
	void NextPhase();

	Phase  m_phase = Phase::Idle;
	float  m_time = 0.0f;           // いまの段階に入ってからの秒
	float  m_strength = 0.0f;
	Vector3 m_center = Vector3::Zero;
	std::size_t m_cloudBase = 0;    // 発生前の雲の数（収まったら、ここまで戻す）
};
