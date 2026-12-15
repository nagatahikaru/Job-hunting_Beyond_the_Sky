#pragma once

/// <summary>
/// 機体ごとの「天候の影響」の状態。
/// 着氷（icing）：Altitude.h の CLOUD_ICE_MIN〜CLOUD_ICE_MAX（6000〜8500 m）の雲の中にいる時間で溜まり、それ以外では少しずつ溶ける。
///   着氷が進むほど、機体の性能が落ちる（速度・旋回・ロックオン）。
/// 高い雲（CLOUD_ICE_MAX より上）：雲は凍りきった氷の粒なので着氷はしないが、長くいると氷の粒で機体が少しずつ傷む。
/// </summary>
// ※ 過去の DebuffStage（段階ごとの効果表）と同じ考え方。段階は Stage() で取れる。
struct WeatherStatus
{
	/// <summary>いま居る場所の雲の濃さ（0 = 雲なし、1 = 雲の中心）。</summary>
	float density = 0.0f;
	/// <summary>着氷の量（0〜1）。1 に近いほど、性能が落ちる。画面の霜にも使う。</summary>
	float icing = 0.0f;
	/// <summary>揺れの強さ（0〜1）。カメラのシェイクとパッドの振動に使う。雲の外では 0。</summary>
	float vibration = 0.0f;
	/// <summary>高い雲（CLOUD_ICE_MAX より上）の中に、続けている時間（秒）。外に出ると、だんだん 0 に戻る。</summary>
	float highCloudTime = 0.0f;

	// 調整しやすいように、数字はここにまとめる
	static constexpr float ICING_RATE = 0.12f;    // 濃さ 1 の雲の中で、1 秒に溜まる量（約 8 秒で最大）
	static constexpr float ICING_DECAY = 0.05f;   // 着氷しない所で、1 秒に溶ける量（約 20 秒で消える）
	static constexpr float IN_CLOUD_MIN = 0.05f;  // これ以上なら「雲の中」とみなす
	static constexpr float HIGH_CLOUD_DAMAGE_DELAY = 6.0f;   // 高い雲の中に、これだけ続けて居ると、傷みはじめる（秒）
	static constexpr float HIGH_CLOUD_DAMAGE_RATE = 0.6f;    // 傷みの速さ（1 秒に減る耐久。耐久は 100）
	static constexpr float HIGH_CLOUD_RECOVER = 2.0f;        // 雲の外で、続けている時間が戻る速さ（1 秒あたり）

	/// <summary>着氷・揺れ・高い雲の時間を更新する。毎フレーム、機体の位置の雲の濃さと高さを渡す。</summary>
	/// <param name="dt">経過秒。</param>
	/// <param name="cloudDensity">機体の位置の雲の濃さ（CloudField::DensityAt の値）。</param>
	/// <param name="altitude">機体の高さ（m）。</param>
	void Update(float dt, float cloudDensity, float altitude);

	/// <summary>雲の中にいるか。</summary>
	bool InCloud() const { return density > IN_CLOUD_MIN; }
	/// <summary>高い雲（氷の粒の雲）の中にいるか。</summary>
	bool InHighCloud() const { return m_inHighCloud; }
	/// <summary>高い雲で、機体が傷んでいるか。</summary>
	bool IsHighCloudDamaging() const { return HighCloudDamagePerSecond() > 0.0f; }
	/// <summary>高い雲による傷み（1 秒あたりに減る耐久）。傷んでいなければ 0。</summary>
	float HighCloudDamagePerSecond() const
	{
		return (m_inHighCloud && highCloudTime >= HIGH_CLOUD_DAMAGE_DELAY) ? HIGH_CLOUD_DAMAGE_RATE : 0.0f;
	}

	/// <summary>着氷の段階。UI の表示や、段階ごとの警告に使う。</summary>
	/// <returns>0 = なし、1 = 軽い、2 = 中、3 = 重い（icing 0.25 / 0.5 / 0.75 が境目）。</returns>
	int Stage() const;

	// ---- 効果（1.0 = 影響なし）----
	/// <summary>旋回速度にかける倍率。着氷で鈍る（最大 -40%）。1.0 = 影響なし。</summary>
	float TurnMultiplier() const { return 1.0f - 0.4f * icing; }
	/// <summary>最高速度にかける倍率。着氷で落ちる（最大 -30%）。1.0 = 影響なし。</summary>
	float SpeedMultiplier() const { return 1.0f - 0.3f * icing; }
	/// <summary>ロックオンにかかる時間にかける倍率。着氷で長くなる（最大 3 倍）。1.0 = 影響なし。</summary>
	float LockTimeMultiplier() const { return 1.0f + 2.0f * icing; }

private:
	bool m_inHighCloud = false;
	static float Clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }
};
