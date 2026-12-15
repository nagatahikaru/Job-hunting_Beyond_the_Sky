#pragma once

/// <summary>
/// エンジンのフレームアウト（高い所で起きる、燃焼が止まる現象）。機体ごとに 1 つ持つ。
/// 空気の薄い高さ（Altitude.h の FLAMEOUT_ALT より上）で、失速するほど遅くなると、エンジンに入る空気が足りなくなる。
///   Normal（普通）→ Starving（止まりかけ。出力は落ちない）→ FlamedOut（止まる）→ Relight（かけ直し中）→ Normal
/// 止まったエンジンは、最低 OUT_TIME 秒たち、しかも RELIGHT_ALT より低く降りるまで、かけ直せない（薄い空気では火が付かない）。
/// 出力（Output）は 0 か 1（かけ直し中だけ 0 から 1 へ戻る）。止まっている間、Aircraft はスロットル入力を受け付けず、機体は滑空する。
/// </summary>
class EngineFlameout
{
public:
	// 調整しやすいように、数字はここにまとめる
	static constexpr float STARVE_RATE = 0.35f;    // 止まりかけの間、1 秒に溜まる量（約 3 秒で止まる）
	static constexpr float RECOVER_RATE = 0.5f;    // 条件から外れたとき、1 秒に戻る量
	static constexpr float OUT_TIME = 3.0f;        // 止まってから、かけ直せるようになるまでの最低時間（秒）
	static constexpr float RELIGHT_TIME = 3.0f;    // かけ直しで、出力が 0 から 1 に戻るまでの時間（秒）

	/// <summary>状態を更新する。毎フレーム、機体の高さと速さを渡す。</summary>
	void Update(float dt, float altitude, float speed);

	/// <summary>エンジンの出力（0 = 止まっている、1 = 普通）。</summary>
	float Output() const;

	/// <summary>止まっているか。</summary>
	bool IsFlamedOut() const { return m_stage == Stage::FlamedOut; }
	/// <summary>止まりかけているか（止まる前の警告に使う）。</summary>
	bool IsStarving() const { return m_stage == Stage::Starving; }
	/// <summary>かけ直し中か。</summary>
	bool IsRelighting() const { return m_stage == Stage::Relight; }
	/// <summary>止まっている間で、もう降りればかけ直せる状態か（最低時間が過ぎている）。</summary>
	bool CanRelightIfLower() const { return m_stage == Stage::FlamedOut && m_timer <= 0.0f; }

private:
	enum class Stage { Normal, Starving, FlamedOut, Relight };

	Stage m_stage = Stage::Normal;
	float m_starve = 0.0f;   // 止まりかけの量（0〜1）
	float m_timer = 0.0f;    // FlamedOut の残りの最低時間 / Relight の残り時間
};
