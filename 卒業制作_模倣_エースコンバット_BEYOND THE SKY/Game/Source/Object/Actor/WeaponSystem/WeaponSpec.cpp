#include "stdafx.h"
#include "WeaponSpec.h"

namespace {
	// ---- 武器の性能の表（WeaponType と同じ順）。数字を変えるだけで、武器の性格が変わる ----
	//                名前      弾数  ロック距離  角度   ロック秒  同時  1機に  間隔   { 速さ   曲がり  見失う  寿命  威力  命中距離 }
	const WeaponSpec SPECS[static_cast<int>(WeaponType::COUNT)] = {
		// 速さは m/s（機体を本物の大きさにしたとき、前の 0.2 倍に）。届く距離（速さ × 寿命）が変わらないよう、寿命は 5 倍に。
		// 命中距離も 0.2 倍（1 フレームで進む距離との比を、前と同じにする）
		// 曲がり（ラジアン/秒）：実寸にして戦いの時間が 5 倍に延び、1.5 では急旋回でも 0% しかよけられなくなったので下げた。
		// 0.4 だと、何もしなければほぼ当たり、近づいてから急旋回すると 3〜5 割、ふつうの旋回で 1〜3 割よけられる（2D の試算）。
		// ほかの種類も、前の比のまま下げた（HMM はよく曲がる、LRM は鈍い）
		{ L"MSL",   8,  12000.0f, 20.0f, 1.0f,   1,    1,     1.0f, { 1200.0f, 0.40f,  75.0f, 30.0f, 50.0f, 30.0f }, L"通常ミサイル：いちばん使いやすい", L"Standard missile: the easiest to use" },
		{ L"HMM",   4,   7000.0f, 35.0f, 0.8f,   1,    1,     1.5f, { 1200.0f, 0.85f, 130.0f, 40.0f, 50.0f, 30.0f }, L"高機動ミサイル（HMM）：近くの敵に。よく曲がる", L"High-mobility missile (HMM): turns hard. For close enemies" },
		{ L"MLM",  16,  10000.0f, 25.0f, 1.2f,   4,    1,     2.0f, { 1200.0f, 0.40f,  75.0f, 30.0f, 50.0f, 30.0f }, L"多目標ミサイル（MLM）：4 機まで同時にロックして撃つ", L"Multi-lock missile (MLM): locks up to 4 targets at once" },
		{ L"LRM",   6,  25000.0f, 12.0f, 2.0f,   1,    2,     2.0f, { 1400.0f, 0.25f,  60.0f, 40.0f, 50.0f, 30.0f }, L"長距離ミサイル（LRM）：遠くから 2 発ずつ。曲がりは鈍い", L"Long-range missile (LRM): fires 2 at a time from far away. Turns slowly" },
	};
}

const WeaponSpec& weapons::Spec(WeaponType type)
{
	int i = static_cast<int>(type);
	if (i < 0 || i >= static_cast<int>(WeaponType::COUNT)) i = 0;
	return SPECS[i];
}
