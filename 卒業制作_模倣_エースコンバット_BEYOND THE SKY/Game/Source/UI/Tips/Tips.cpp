#include "stdafx.h"
#include "Tips.h"
#include <random>
#include "../Lang.h"

namespace {
	// ---- コツの表（短く、1 行に収まる長さで）----
	const wchar_t* const TIPS[] = {
		L"TIPS：ミサイルは、近づいてから急旋回（RT+LT+スティック）か、フレアでかわせる",
		L"TIPS：画面の上に LOCKED が出たら、すぐにミサイルが来る。よける準備を",
		L"TIPS：赤い矢印は、ミサイルや撃ってきた敵のいる方向",
		L"TIPS：敵の後ろにつくと、ロックしやすく、よけられにくい",
		L"TIPS：急旋回は速度が落ちる。遅くなりすぎたら、加速（RT）で立て直す",
		L"TIPS：雲の中では、ミサイルがあまり曲がれない。逃げ込むのも手",
		L"TIPS：X でミサイルの種類を変えられる。近くの敵には HMM（高機動ミサイル）が強い",
		L"TIPS：高く上がりすぎると空気が薄く、エンジンが止まることがある",
		L"TIPS：地面や海に近づくと PULL UP。すぐに機首を上げる",
		L"TIPS：画面の外の敵は、縁の赤い矢印でその方向が分かる",
	};
	// 英語のときのコツ（上の表と同じ順に並べる）
	const wchar_t* const TIPS_EN[] = {
		L"TIPS: Dodge a missile with a high-G turn (RT+LT+STICK) when it gets close, or drop flares",
		L"TIPS: When LOCKED appears at the top, a missile is coming. Get ready to evade",
		L"TIPS: Red arrows point to incoming missiles and the enemies that fired them",
		L"TIPS: Get behind an enemy to lock on easily and keep it from dodging",
		L"TIPS: A high-G turn costs speed. If you get too slow, accelerate (RT)",
		L"TIPS: Missiles turn poorly inside clouds. Hiding in one can save you",
		L"TIPS: Press X to switch missiles. HMM (high-mobility) is strong against close enemies",
		L"TIPS: The air is thin up high, and your engine may stall",
		L"TIPS: PULL UP means the ground or sea is close. Raise the nose at once",
		L"TIPS: Red arrows on the screen edge show where off-screen enemies are",
	};
	const int TIP_COUNT = static_cast<int>(sizeof(TIPS) / sizeof(TIPS[0]));
	static_assert(sizeof(TIPS) == sizeof(TIPS_EN), "TIPS と TIPS_EN の数をそろえる");
}

const wchar_t* tips::Random()
{
	static std::mt19937 rng(std::random_device{}());
	static int last = -1;
	std::uniform_int_distribution<int> dist(0, TIP_COUNT - 1);
	int i = dist(rng);
	if (i == last) i = (i + 1) % TIP_COUNT;   // 同じコツが 2 回続かないように
	last = i;
	return lang::T(TIPS_EN[i], TIPS[i]);   // いまの言語のほう
}
