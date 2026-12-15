#pragma once
#include "MissionTable.h"

struct BattleResult;

// スコアの計算。点数の表と定数は ScoreTable.cpp にまとめ、ここには窓口だけを置く（MissionTable と同じ形）。
//   勝ち：撃墜の点 + クリアボーナス + タイムボーナス + 残りの耐久の点
//   負け：撃墜の点だけ
namespace score
{
	/// <summary>結果からスコアを計算する。</summary>
	/// <param name="r">戦闘の結果（score の欄は読まない）。</param>
	/// <param name="enemyLevel">敵の強さ（強いほど、1 機の点が高い）。</param>
	int Calc(const BattleResult& r, EnemyLevel enemyLevel);
}
