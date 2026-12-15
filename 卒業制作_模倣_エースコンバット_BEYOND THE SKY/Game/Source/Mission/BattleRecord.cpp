#include "stdafx.h"
#include "BattleRecord.h"
#include "ScoreTable.h"
#include "../Object/Actor/Aircraft.h"

void BattleRecord::Reset()
{
	m_time = 0.0f;
	m_playerKills = 0;
	m_allyKills = 0;
}

void BattleRecord::OnDowned(const DownedRecord& rec, const Aircraft* player)
{
	if (rec.team != Team::Enemy) return;        // 戦果は、敵が落ちたときだけ
	if (rec.attacker == nullptr) return;        // 撃たれずに落ちた（誰の戦果でもない）
	if (rec.attacker == player) m_playerKills++;
	else                        m_allyKills++;  // 敵を撃つのは、自機以外なら味方だけ
}

BattleResult BattleRecord::Finish(bool won, float hp, const MissionContent& content) const
{
	BattleResult r;
	r.won = won;
	r.time = m_time;
	r.playerKills = m_playerKills;
	r.allyKills = m_allyKills;
	r.enemyTotal = content.enemyCount + content.shipCount;   // 船も数える（作業表 No.42）
	r.hp = (hp > 0.0f) ? hp : 0.0f;
	r.score = score::Calc(r, content.enemyLevel);
	return r;
}
