#pragma once

/// <summary>出撃する基地の種類。作戦を選んだとき（MissionSelect::Depart）に抽選する。</summary>
enum class BaseKind
{
	Sea,        // 海の上の人工島
	Mountain,   // 山なみに囲まれた内陸の盆地
	City,       // 街の中の公園
	Count,
};
