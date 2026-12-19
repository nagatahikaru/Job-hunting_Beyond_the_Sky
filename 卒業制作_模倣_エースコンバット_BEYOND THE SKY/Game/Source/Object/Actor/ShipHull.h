#pragma once
#include <cmath>

/// <summary>
/// 船（ship.tkm）の大きさ。全長（LENGTH）だけを決めて、ほかの数字はそこから割合で出す。
/// 大きさを調節するときは LENGTH を変えるだけで、見た目・当たり判定・船の間隔・航跡・沈む演出・カメラが一緒に変わる。
/// </summary>
namespace shiphull
{
	/// 全長（m）。本物の戦艦 263 m → 526 m → 1052 m。カメラは自機のすぐ後ろ（26 m）なので、実寸だと自機より小さく見えた。
	constexpr float LENGTH = 1052.0f;

	constexpr float MODEL_LENGTH = 148.0f;            // モデル（ship.tkm）の全長
	constexpr float SCALE = LENGTH / MODEL_LENGTH;    // モデルの倍率（1052 m のとき、幅 約 112 m、マストの上まで 約 236 m）

	// ---- 当たり判定：船体の真ん中を通る、前後の線と太さ（機関砲とミサイルが使う） ----
	constexpr float HULL_HALF = LENGTH * 0.456f;      // 線の、中心から舳先・船尾までの長さ（端の丸みの分、少し短く。480 m）
	constexpr float HULL_RADIUS = LENGTH * 0.061f;    // 太さ（幅の半分より少し大きく。艦橋に撃ち込んでも当たるように。64 m）
	constexpr float HULL_Y = LENGTH * 0.0342f;        // 線の、水面からの高さ（36 m）

	constexpr float SPACING = LENGTH * 1.9f;          // 船の前後の間隔（約 2000 m）
	constexpr float WAKE_BACK = LENGTH * 0.513f;      // 航跡を出す位置（中心から後ろへ。540 m）
	constexpr float LAUNCH_HEIGHT = LENGTH * 0.0456f; // 対空ミサイルを発射する高さ（甲板の上。48 m）
	constexpr float EVADE_OFFSET = LENGTH * 0.855f;   // よけられたミサイルが落ちる場所（中心から横へ。船体の外。900 m）

	/// <summary>
	/// 飛ぶ物の線（from から dir の向きに range まで）と、船体の線との、いちばん近い距離。HULL_RADIUS より近ければ当たり。
	/// </summary>
	/// <param name="dir">飛ぶ向き（長さ 1）。</param>
	/// <param name="shipPos">船の位置（水面）。</param>
	/// <param name="shipForward">船の向き（長さ 1）。</param>
	/// <param name="along">当たる所の、from からの距離（返す）。</param>
	inline float DistanceTo(const Vector3& from, const Vector3& dir, float range, const Vector3& shipPos, const Vector3& shipForward, float& along)
	{
		auto clamp = [](float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); };
		const Vector3 center = shipPos + Vector3(0.0f, HULL_Y, 0.0f);
		const Vector3 r = from - center;
		const float b = dir.Dot(shipForward), c = dir.Dot(r), f = shipForward.Dot(r);
		const float denom = 1.0f - b * b;                       // 0 に近い = 2 本の線が平行
		float t = (denom > 1.0e-4f) ? clamp((b * f - c) / denom, 0.0f, range) : 0.0f;
		float s = clamp(f + b * t, -HULL_HALF, HULL_HALF);      // 船体の線の上の、いちばん近い点（舳先・船尾で止める）
		t = clamp(b * s - c, 0.0f, range);                      // その点に、いちばん近い所をもう一度
		along = t;
		return (from + dir * t - (center + shipForward * s)).Length();
	}
}
