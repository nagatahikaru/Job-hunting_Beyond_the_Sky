#pragma once

/// <summary>
/// 雨の状態。「いま降らせたい強さ（target）」に向かって、なめらかに強さ（current）が変わる。
/// 強いほど、視界が悪く（霧が濃く）、暗く、空がくすむ。画面には雨のすじを重ねる。
/// </summary>
// 雨の状態。「いま降らせたい強さ（target）」に向かって、なめらかに強さ（current）が変わる。
// 雨が強いほど、視界が悪く（霧が濃く）、暗く、空がくすむ。画面には雨のすじを重ねる。
// ※ ゲーム側が target を決める（今は ImGui のスライダー。あとで「嵐のエリア」などから決めてもいい）
struct RainState
{
	/// <summary>降らせたい強さ（0〜1）。ここを書き換えれば、current がなめらかに追いかける。</summary>
	float target = 0.0f;    // 降らせたい強さ（0〜1）
	/// <summary>いまの強さ（0〜1）。効果の計算や画面への反映には、こちらを使う。</summary>
	float current = 0.0f;   // いまの強さ（0〜1）。急に変わると不自然なので、ゆっくり追いかける

	static constexpr float CHANGE_SPEED = 0.4f;   // 1 秒に変わる量（0 → 1 まで約 2.5 秒）

	/// <summary>current を target へ近づける。毎フレーム 1 回。</summary>
	/// <param name="dt">経過秒。</param>
	void Update(float dt);

	// ---- 効果（雨が 0 のときは、どれも「影響なし」）----
	/// <summary>霧の濃さにかける倍率。雨が強いほど濃い（最大 4 倍）。</summary>
	float FogMultiplier() const { return 1.0f + 3.0f * current; }    // 霧が濃くなる（最大 4 倍）
	/// <summary>太陽光の強さにかける倍率（最大 -50%）。</summary>
	float LightMultiplier() const { return 1.0f - 0.5f * current; }  // 太陽光が弱まる（最大 -50%）
	/// <summary>環境光の強さにかける倍率（最大 -25%）。</summary>
	float AmbientMultiplier() const { return 1.0f - 0.25f * current; } // 環境光も少し暗く
	/// <summary>空の色を灰色に寄せる割合（最大 0.7）。</summary>
	float SkyGrayBlend() const { return 0.7f * current; }            // 空が灰色に寄る割合
};
