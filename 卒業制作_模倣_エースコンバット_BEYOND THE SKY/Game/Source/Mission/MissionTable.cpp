#include "stdafx.h"
#include "MissionTable.h"
#include <random>
#include <cwchar>
#include "../UI/Lang.h"

namespace {
	// ---- ミッションの内容の表。新しいミッションは、ここに 1 行足すだけ ----
	const MissionContent CONTENTS[] = {
		//  名前（英語・日本語）                  説明                           敵  敵の強さ          味方 味方の強さ          日本語の説明                                制限時間（秒）
		{ L"SCRAMBLE",       L"緊急発進",   L"INTERCEPT A LONE BANDIT",    1, EnemyLevel::Normal, 1, EnemyLevel::Normal, L"近づいてくる敵 1 機を迎え撃つ",             300.0f },
		{ L"SQUADRON SWEEP", L"編隊撃滅",   L"DESTROY AN ENEMY FLIGHT",    3, EnemyLevel::Normal, 2, EnemyLevel::Normal, L"敵の編隊 3 機を、味方と一緒に全機落とす",   480.0f },
		{ L"ACE HUNTER",     L"エース狩り", L"A LONE ACE. NO WINGMEN",     1, EnemyLevel::Hard,   0, EnemyLevel::Normal, L"よく動く強い敵 1 機と、味方なしで戦う",     420.0f },
		// 対艦戦（作業表 No.42）：敵の艦隊 3 隻（対空ミサイルを撃ってくる）と、護衛の戦闘機 2 機。最後の数字が船の数
		{ L"FLEET STRIKE",   L"艦隊攻撃",   L"SINK THE ENEMY FLEET",       2, EnemyLevel::Normal, 2, EnemyLevel::Normal, L"敵の艦隊 3 隻と護衛 2 機を、味方と一緒に全部落とす", 540.0f, 3 },
	};
	const int CONTENT_COUNT = static_cast<int>(sizeof(CONTENTS) / sizeof(CONTENTS[0]));

	// チュートリアルの内容。敵は最初は出さない（練習相手は、操作を全部試したあとに Tutorial が出す）
	const MissionContent TUTORIAL_CONTENT =
		{ L"TUTORIAL", L"訓練", L"TRY EVERY CONTROL, THEN FIGHT A TRAINEE", 0, EnemyLevel::Easy, 0, EnemyLevel::Easy,
		  L"操作を 1 つずつ試してから、撃ってこない練習相手と戦う", 0.0f };   // チュートリアルは時間の制限なし

	// ---- 地形の表 ----
	// 海岸・内陸（作業表 No.43）を足して、6 種類のうち 5 種類が陸の上で戦える（海だけは OCEAN の 1 つ）
	const TerrainType TERRAINS[] = { TerrainType::Sea, TerrainType::Mountain, TerrainType::City, TerrainType::MountainCity, TerrainType::Coast, TerrainType::Inland };
	const int TERRAIN_COUNT = static_cast<int>(sizeof(TERRAINS) / sizeof(TERRAINS[0]));

	int Clamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
}

const wchar_t* missions::Name(const MissionContent& content) { return lang::T(content.name, content.nameJa); }

int missions::CategoryCount() { return 3; }

const wchar_t* missions::CategoryName(MissionCategory category)
{
	switch (category) {
	case MissionCategory::FixedTerrain:  return lang::T(L"MISSIONS", L"通常任務");
	case MissionCategory::RandomContent: return lang::T(L"RANDOM", L"遭遇戦");
	default:                             return lang::T(L"TUTORIAL", L"訓練");
	}
}

int missions::Count(MissionCategory category)
{
	// 固定：内容 x 地形。ランダム：地形の数だけ（内容は出撃のときに決まる）。チュートリアル：1 つ
	switch (category) {
	case MissionCategory::FixedTerrain:  return CONTENT_COUNT * TERRAIN_COUNT;
	case MissionCategory::RandomContent: return TERRAIN_COUNT;
	default:                             return 1;
	}
}

bool missions::IsTutorial(MissionCategory category)
{
	return category == MissionCategory::Tutorial;
}

Mission missions::Get(MissionCategory category, int index)
{
	index = Clamp(index, 0, Count(category) - 1);
	Mission m;
	m.category = category;
	if (IsTutorial(category)) {
		m.terrain = TerrainType::Sea;                  // 海の上（ぶつかる山が無く、操作に集中できる）
		m.contentIndex = 0;
	}
	else if (category == MissionCategory::FixedTerrain) {
		m.terrain = TERRAINS[index / CONTENT_COUNT];   // 地形ごとに、内容が並ぶ
		m.contentIndex = index % CONTENT_COUNT;
	}
	else {
		m.terrain = TERRAINS[index];                   // 地形は、選んだ行で決まる
		m.contentIndex = 0;                            // 内容は、出撃のとき ResolveContent で決まる
	}
	return m;
}

const MissionContent& missions::Content(const Mission& mission)
{
	if (IsTutorial(mission.category)) return TUTORIAL_CONTENT;
	return CONTENTS[Clamp(mission.contentIndex, 0, CONTENT_COUNT - 1)];
}

const MissionContent& missions::Content(const Sortie& sortie)
{
	if (IsTutorial(sortie.category)) return TUTORIAL_CONTENT;
	return CONTENTS[Clamp(sortie.contentIndex, 0, CONTENT_COUNT - 1)];
}

bool missions::IsContentRandom(MissionCategory category)
{
	return category == MissionCategory::RandomContent;
}

int missions::ResolveContent(const Mission& mission)
{
	if (!IsContentRandom(mission.category)) return mission.contentIndex;
	static std::mt19937 rng{ std::random_device{}() };
	return std::uniform_int_distribution<int>(0, CONTENT_COUNT - 1)(rng);
}

const wchar_t* missions::TerrainName(TerrainType terrain)
{
	switch (terrain) {
	case TerrainType::Sea:          return lang::T(L"OCEAN", L"海");
	case TerrainType::Mountain:     return lang::T(L"MOUNTAINS", L"山岳");
	case TerrainType::City:         return lang::T(L"CITY", L"市街");
	case TerrainType::MountainCity: return lang::T(L"MOUNTAIN CITY", L"山あいの町");
	case TerrainType::Coast:        return lang::T(L"COASTLINE", L"海岸");
	case TerrainType::Inland:       return lang::T(L"INLAND", L"内陸");
	}
	return L"";
}

const wchar_t* missions::LevelName(EnemyLevel level)
{
	switch (level) {
	case EnemyLevel::Easy: return lang::T(L"EASY", L"弱い");
	case EnemyLevel::Hard: return lang::T(L"HARD", L"強い");
	default:               return lang::T(L"NORMAL", L"普通");
	}
}

// 目標（Game の PlayingFlow の勝ちの判定と同じ内容）。前は LoadingUI の中にあったものを、ポーズでも使えるようにここへ移した
std::wstring missions::ObjectiveText(const Sortie& sortie)
{
	if (IsTutorial(sortie.category)) return lang::T(L"TRY EACH CONTROL ONCE, THEN SHOOT DOWN THE TRAINEE", L"操作を 1 つずつ試して、最後に練習相手を撃ち落とす");
	const MissionContent& c = Content(sortie);
	wchar_t buf[160];
	if (c.shipCount > 0) swprintf_s(buf, lang::T(L"DESTROY ALL %d ENEMY AIRCRAFT AND %d SHIPS", L"敵機 %d 機と、敵の船 %d 隻をすべて倒す"), c.enemyCount, c.shipCount);   // 対艦戦（作業表 No.42）
	else                 swprintf_s(buf, lang::T(L"DESTROY ALL %d ENEMY AIRCRAFT", L"敵機 %d 機をすべて撃墜する"), c.enemyCount);
	return buf;
}

// 失敗の条件（Game の PlayingFlow の負けの判定と同じ内容）
std::wstring missions::FailText(const Sortie& sortie)
{
	const MissionContent& c = Content(sortie);
	if (c.timeLimit <= 0.0f) return lang::T(L"YOU ARE SHOT DOWN, OR HIT THE GROUND / SEA", L"撃墜される、または地面・海にぶつかる");
	// 制限時間のあるミッション（作業表 No.17）
	const int min = static_cast<int>(c.timeLimit) / 60, sec = static_cast<int>(c.timeLimit) % 60;
	wchar_t buf[160];
	swprintf_s(buf, lang::T(L"YOU ARE SHOT DOWN, HIT THE GROUND / SEA, OR TIME RUNS OUT (%d:%02d)", L"撃墜される、地面・海にぶつかる、または %d 分 %02d 秒以内に倒せない"), min, sec);
	return buf;
}