#pragma once
#include <vector>
#include <cmath>
#include <cstdlib>
#include <algorithm>

/// <summary>
/// 雷。雨が強いとき、遠くで雷が光る。
///   光：空と環境光が一瞬白くなる（二度またたいて、消えていく）。雲の色にも反映される。
///   音：光ってから、距離に応じて遅れて雷鳴が聞こえる（音は光より遅い。ゲーム用に速めてある）。
/// 光の強さは Flash() で取り出して、空の色や環境光に足して使う。
/// </summary>
/// <example>
/// // 毎フレーム
/// m_lightning.Update(dt, rain.current, camPos);
/// ambient += Vector3(1,1,1) * (m_lightning.Flash() * 0.9f);
/// // デバッグで、いますぐ落とす
/// m_lightning.Trigger(camPos);
/// </example>
class LightningState {
public:
	/// <summary>false にすると、自動では落ちない（Trigger は有効）。</summary>
	bool  enabled = true;
	/// <summary>この雨の強さ（0〜1）より弱いと、雷は起きない。</summary>
	float rainThreshold = 0.4f;
	/// <summary>雨が最大のときの、雷の間隔の下限（秒）。</summary>
	float minInterval = 5.0f;
	/// <summary>雨がしきい値ぎりぎりのときの、雷の間隔（秒）。</summary>
	float maxInterval = 18.0f;

	/// <summary>時間を進める。毎フレーム 1 回。</summary>
	/// <param name="dt">経過秒。</param>
	/// <param name="rain01">雨の強さ（0〜1）。</param>
	/// <param name="center">雷が落ちる場所の基準（カメラや自機の位置）。この周囲の 2500〜9000 の距離に落ちる。</param>
	void Update(float dt, float rain01, const Vector3& center);

	/// <summary>いますぐ 1 回落とす（デバッグ用にも使える）。</summary>
	/// <param name="center">落ちる場所の基準。</param>
	void Trigger(const Vector3& center);

	/// <summary>いまの光の強さ（0〜1）。空の色や環境光に足して使う。</summary>
	float Flash() const;

	/// <summary>最後に落ちた場所（デバッグ表示用）。</summary>
	const Vector3& LastStrikePosition() const { return m_lastPos; }

private:
	struct Thunder { float delay = 0.0f; float volume = 1.0f; float pitch = 1.0f; };
	static float Rand01() { return static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX); }

	float m_timer = 8.0f;           // 最初の雷までの時間
	float m_flashTime = 100.0f;     // 最後に落ちてからの時間（大きい = 光っていない）
	float m_flashScale = 1.0f;
	Vector3 m_lastPos = Vector3::Zero;
	std::vector<Thunder> m_thunders;
};
