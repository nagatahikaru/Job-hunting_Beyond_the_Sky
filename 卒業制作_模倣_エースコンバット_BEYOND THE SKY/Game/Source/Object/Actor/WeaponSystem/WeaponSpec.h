#pragma once
#include "../../../UI/Lang.h"

/// <summary>
/// ミサイルの種類。Y ボタンで順に切り替える（AI は Standard だけを使う）。
/// 新しい種類を足すときは、ここに 1 つ足して、WeaponSpec.cpp の表に 1 行足すだけ。
/// </summary>
enum class WeaponType
{
	Standard,    // 通常ミサイル
	HighManeuver, // HMM（高機動ミサイル）：近距離用。よく曲がり、相手の後ろに食らいつく
	MultiLock4,  // MLM（多目標ミサイル）：最大 4 機を同時にロックして、1 機に 1 発ずつ撃つ
	LongRange,   // LRM（長距離ミサイル）：長射程。ロックに時間がかかり、あまり曲がらない。2 発ずつ撃つ
	COUNT
};

/// <summary>撃ったミサイル 1 発の性能（Missile が持つ）。</summary>
struct MissileSpec
{
	float speed;            // 飛ぶ速さ（m/s。機体の最高は 640）
	float maxTurnRate;      // 1 秒に曲がれる最大の角度（ラジアン）。大きいほど、よく曲がる
	float seekerLimitDeg;   // 目標が、進む向きからこれより外れたら見失う（度）
	float lifetime;         // 飛んでいられる時間（秒）。届く距離 ≒ 速さ × これ
	float damage;           // 威力（機体の耐久は 100）
	float hitRadius;        // この距離まで近づいたら命中（近接信管）
};

/// <summary>武器 1 種類の性能（WeaponSystem が持つ）。</summary>
struct WeaponSpec
{
	const wchar_t* hudName;   // HUD に出す名前
	int   ammo;               // 最初の弾数（発数）
	float lockRange;          // ロックできる距離
	float lockHalfAngleDeg;   // 正面から何度までロックできるか
	float lockTime;           // ロックが完了するまでの秒数
	int   maxTargets;         // 同時にロックできる数（1 なら普通、4 なら MLM）
	int   missilesPerTarget;  // 1 機にまとめて撃つ数（LRM は 2）
	float fireInterval;       // 撃ってから、次を撃てるまでの秒数
	MissileSpec missile;      // 撃つミサイルの性能
	const wchar_t* jpDesc;    // 日本語の短い説明（作業表 No.12。武器を切り替えたとき、照準の下に名前と一緒に出す）
	const wchar_t* enDesc;    // 英語の短い説明（英語のとき。作業表 No.23）
	/// <summary>いまの言語の説明。</summary>
	const wchar_t* Desc() const { return lang::T(enDesc, jpDesc); }
};

namespace weapons
{
	/// <summary>種類ごとの性能の表を引く。</summary>
	const WeaponSpec& Spec(WeaponType type);
	/// <summary>同時にロックできる数の、全種類の中の最大（ロック枠の配列の大きさ）。</summary>
	constexpr int MAX_LOCKS = 4;
}
