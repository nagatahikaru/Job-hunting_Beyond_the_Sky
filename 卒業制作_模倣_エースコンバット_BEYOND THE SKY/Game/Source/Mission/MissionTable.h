#pragma once
#include <string>
#include "../Object/Terrain/TerrainType.h"
#include "../Object/Base/BaseKind.h"

// ミッションの表。天候の「段階ごとの効果表」（WeatherStatus）と同じ考えで、
// 中身は表（MissionTable.cpp）にまとめ、ここには型と窓口だけを置く。
//
//   ミッション = 内容（MissionContent）x 地形（TerrainType）の組み合わせ
//   FixedTerrain  : 内容と地形が固定。 内容 x 地形 の数だけ用意する
//   RandomContent : 地形は固定で、出撃するたびに内容（敵の数・強さ、味方）が変わる。 地形の数だけ用意する
//                   （前は「内容は固定、地形がランダム」だった。地形を選べるほうが、どこで戦うか分かって遊びやすいので入れ替えた）

/// ミッションの種類（大きく 2 つ）
enum class MissionCategory
{
	FixedTerrain,    // 地形も内容も固定
	RandomContent,   // 地形は固定、内容は出撃のたびに変わる
	Tutorial,        // チュートリアル（1 つだけ）。操作を 1 つずつ試してから、練習相手と戦う。番号は記録の保存に使うので、最後に足した
};

/// 敵・味方 AI の強さ（AIParams の Easy / Normal / Hard に対応）
enum class EnemyLevel { Easy, Normal, Hard };

/// ミッションの内容（地形には関係しない部分）
struct MissionContent
{
	const wchar_t* name;     // ミッション名（英語）
	const wchar_t* nameJa;   // ミッション名（日本語）。画面に出すときは missions::Name を使う
	const wchar_t* brief;    // 一行の説明
	int enemyCount;          // 敵の数
	EnemyLevel enemyLevel;   // 敵の強さ
	int allyCount;           // 味方の数（自機は含まない）
	EnemyLevel allyLevel;    // 味方の強さ
	const wchar_t* briefJp;  // 日本語の短い説明（作業表 No.12。ミッション選択とブリーフィングで、英語の説明の下に出す）
	float timeLimit;         // 制限時間（秒。作業表 No.17）。0 なら制限なし。0 になったらミッション失敗
	int shipCount = 0;       // 敵の船の数（作業表 No.42）。海の上に出す。近くに海が無い地形（内陸）では、代わりに戦闘機を出す
};

/// 表から選んだ 1 つのミッション
struct Mission
{
	MissionCategory category = MissionCategory::FixedTerrain;
	int contentIndex = 0;                      // 内容の番号（RandomContent では、出撃するまで決まらない）
	TerrainType terrain = TerrainType::Sea;    // 地形（どちらの種類でも決まっている）
};

/// 出撃の記録。選択画面が決めて GameLoop が覚え、Game が読む（内容と地形は、ここで確定した値）
struct Sortie
{
	MissionCategory category = MissionCategory::FixedTerrain;
	int index = 0;                             // その種類の中での番号
	TerrainType terrain = TerrainType::Sea;    // 地形
	int contentIndex = 0;                      // 出撃時に確定した内容の番号（RandomContent はここで抽選）
	BaseKind base = BaseKind::Sea;             // 離陸する基地（出撃ごとに抽選。やり直しは同じ基地）
};

namespace missions
{
	const wchar_t* Name(const MissionContent& content);      // ミッション名。いまの言語で
	int CategoryCount();
	const wchar_t* CategoryName(MissionCategory category);
	int Count(MissionCategory category);                     // その種類のミッションの数
	Mission Get(MissionCategory category, int index);        // 範囲外は端に丸める
	const MissionContent& Content(const Mission& mission);   // RandomContent では、まだ決まっていない（使わない）
	const MissionContent& Content(const Sortie& sortie);     // 出撃で確定した内容
	bool IsContentRandom(MissionCategory category);          // 内容が出撃のたびに変わる種類か
	bool IsTutorial(MissionCategory category);               // チュートリアルか
	int ResolveContent(const Mission& mission);              // 内容を確定する（RandomContent はここで抽選）
	const wchar_t* TerrainName(TerrainType terrain);
	const wchar_t* LevelName(EnemyLevel level);
	std::wstring ObjectiveText(const Sortie& sortie);        // 目標（勝ちの条件）の 1 行。いまの言語で（ブリーフィングとポーズで同じ文）
	std::wstring FailText(const Sortie& sortie);             // 失敗の条件の 1 行。いまの言語で
}
