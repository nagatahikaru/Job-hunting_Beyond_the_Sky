#pragma once

/// <summary>
/// 機体の飛び方（滑空・失速・高い所の薄い空気）を決める、小さな関数と数値の表。
/// Aircraft の中に数式を散らさず、ここに集める（数値を変えるだけで、飛び方を調整できる）。
/// 速度の単位は m/s。目安：最高 640（≒ 2300 km/h）。滑空速度を下回ると、高度が落ちはじめ、失速速度を下回ると、操舵が効かなくなって機首が下がる。
/// （機体を本物の大きさ 19 m にしたとき、速さの数字をすべて前の 0.2 倍にした）
///
/// 高い所（Altitude.h の THIN_AIR_START より上）では、空気が薄くなる（国際標準大気の近似）。
///   - 推力が落ちる（最高速度・加速）
///   - 舵が効きにくくなる（旋回・ロール）
///   - 翼の揚力が減るので、もっと速く飛ばないと失速する（滑空速度・失速速度が上がる）
/// 推力で出せる速さと、失速しない速さが重なる所が、水平に飛び続けられる限界（上昇限度、約 16400 m。Altitude.h の THIN_AIR_START で決まる）になる。
/// </summary>
namespace flightmodel
{
	/// <summary>これより遅いと、揚力が足りず、高度が落ちはじめる（滑空）。THIN_AIR_START より下の値。</summary>
	constexpr float GLIDE_SPEED = 300.0f;
	/// <summary>これより遅いと、失速。操舵が効かず、機首が勝手に下がる。THIN_AIR_START より下の値。</summary>
	constexpr float STALL_SPEED = 120.0f;
	/// <summary>速度 0 のときの、降下の速さ（m/s）。</summary>
	constexpr float SINK_MAX = 300.0f;
	/// <summary>速度 0 のときの、操舵の効き（1 = 通常）。</summary>
	constexpr float STALL_CONTROL_MIN = 0.3f;
	/// <summary>速度 0 のときの、機首が勝手に下がる量（操縦入力で言うと、この値だけ押し下げた状態）。</summary>
	constexpr float STALL_PITCH_DOWN = 0.6f;
	/// <summary>滑空中の、加速の倍率（遅いと、加速で立て直せるように）。</summary>
	constexpr float RECOVER_ACCEL_MUL = 2.0f;

	// ---- 薄い空気の効き方（ThinAir = 基準の高さの空気を 1 とした、空気の濃さ）----
	/// <summary>推力の落ち方。推力の倍率 = ThinAir ^ この値。</summary>
	constexpr float THRUST_EXP = 0.3f;
	/// <summary>舵の効きの落ち方。旋回・ロールの倍率 = ThinAir ^ この値。</summary>
	constexpr float CONTROL_EXP = 0.5f;
	/// <summary>失速しやすくなる度合い。滑空速度・失速速度の倍率 = ThinAir ^ (−この値)。</summary>
	constexpr float STALL_SPEED_EXP = 0.3f;

	/// <summary>海面を 1 とした、空気の濃さ（国際標準大気の近似。11000 m までは気温が下がり、そこから上は気温一定）。</summary>
	float AirDensityRatio(float altitude);
	/// <summary>基準の高さ（THIN_AIR_START）を 1 とした空気の濃さ。基準より下は 1（性能は上がらない）。</summary>
	float ThinAir(float altitude);
	/// <summary>高さによる推力の倍率（1 = 影響なし）。最高速度と加速にかける。</summary>
	float ThrustMultiplier(float altitude);
	/// <summary>高さによる舵の効きの倍率（1 = 影響なし）。旋回・ロールにかける。</summary>
	float ControlMultiplier(float altitude);
	/// <summary>高さによる、滑空速度・失速速度の倍率（1 = 影響なし。高いほど大きい）。</summary>
	float StallSpeedMultiplier(float altitude);

	/// <summary>この高さで、高度が落ちはじめる速さ。</summary>
	inline float GlideSpeedAt(float altitude) { return GLIDE_SPEED * StallSpeedMultiplier(altitude); }
	/// <summary>この高さで、失速する速さ。</summary>
	inline float StallSpeedAt(float altitude) { return STALL_SPEED * StallSpeedMultiplier(altitude); }
	/// <summary>滑空速度を下回っているか（HUD の STALL 警告に使う）。</summary>
	inline bool IsStalling(float speed, float altitude) { return speed < GlideSpeedAt(altitude); }

	/// <summary>速度と高さから、降下の速さ（m/s）を求める。滑空速度以上なら 0。</summary>
	float SinkRate(float speed, float altitude);
	/// <summary>速度と高さから、失速による操舵の効き（STALL_CONTROL_MIN から 1）を求める。</summary>
	float ControlFactor(float speed, float altitude);
	/// <summary>速度と高さから、機首が勝手に下がる量（0 から STALL_PITCH_DOWN）を求める。</summary>
	float StallPitch(float speed, float altitude);
	/// <summary>速度と高さから、加速の倍率（1 または RECOVER_ACCEL_MUL）を求める。</summary>
	float AccelMultiplier(float speed, float altitude);
}
