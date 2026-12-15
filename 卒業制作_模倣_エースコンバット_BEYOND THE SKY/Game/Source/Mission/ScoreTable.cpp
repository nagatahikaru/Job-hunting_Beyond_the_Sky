#include "stdafx.h"
#include "ScoreTable.h"
#include "BattleRecord.h"

namespace {
	// ---- 1 機を落としたときの点（敵の強さの順：EASY / NORMAL / HARD）----
	const int KILL_POINT[] = { 800, 1000, 1500 };

	const int   CLEAR_BONUS = 3000;          // 勝ったときの点
	const int   TIME_BONUS_MAX = 5000;       // 0 秒で勝ったときのタイムボーナス
	const float TIME_BONUS_LIMIT = 300.0f;   // この秒数で、タイムボーナスが 0 になる（そこまで直線的に減る）
	const int   HP_POINT = 20;               // 残りの耐久 1 につき

	int KillPoint(EnemyLevel level)
	{
		const int i = static_cast<int>(level);
		return KILL_POINT[(i < 0 || i > 2) ? 1 : i];
	}

	int TimeBonus(float time)
	{
		if (time >= TIME_BONUS_LIMIT) return 0;
		const float t = (time > 0.0f) ? time : 0.0f;
		return static_cast<int>(TIME_BONUS_MAX * (1.0f - t / TIME_BONUS_LIMIT));
	}
}

int score::Calc(const BattleResult& r, EnemyLevel enemyLevel)
{
	int total = r.playerKills * KillPoint(enemyLevel);   // 味方 AI の撃墜は、点にしない
	if (!r.won) return total;
	total += CLEAR_BONUS;
	total += TimeBonus(r.time);
	total += static_cast<int>(r.hp) * HP_POINT;
	return total;
}
