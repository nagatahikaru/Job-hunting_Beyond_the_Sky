#pragma once
#include <vector>
#include "MissionTable.h"
#include "../Object/Wreck/WreckFate.h"

class Aircraft;
struct DownedRecord;

/// <summary>負けた理由。リザルトの背景と、理由の文字を選ぶのに使う。</summary>
enum class LoseCause
{
	None,       // 勝った（または、理由が分からない）
	ShotDown,   // 撃たれて落ちた
	Crashed,    // 地面・海にぶつかって落ちた
	LeftArea,   // 作戦空域から出て、時間内に戻らなかった
	TimeUp,     // 制限時間切れ
};

/// <summary>
/// 戦闘 1 回ぶんの結果。Game が作って GameLoop に渡し、リザルト画面（ResultUI）が読む。
/// </summary>
struct BattleResult
{
	bool  won = false;        // 勝ったか
	float time = 0.0f;        // 戦闘の時間（秒。ポーズ中は数えない）
	int   playerKills = 0;    // 自機が落とした敵の数
	int   allyKills = 0;      // 味方 AI が落とした敵の数
	int   enemyTotal = 0;     // 敵の数（ミッションの表の値）
	float hp = 0.0f;          // 終わったときの自機の耐久（落ちたら 0）
	int   score = 0;          // スコア（ScoreTable.cpp の表で計算）
	bool  hasBest = false;    // このミッションのベストタイムがあるか
	float best = 0.0f;        // ベストタイム（今回の分を含めた、いちばん速い時間）
	bool  newRecord = false;  // 今回でベストタイムを更新したか
	bool  leftArea = false;   // 作戦空域から出て、時間内に戻らずに失敗したか
	LoseCause cause = LoseCause::None;   // 負けた理由（勝ったときは None）
	WreckFate fate = WreckFate::None;    // 自機が落ちたときの最期（空中で爆散・陸・海）。リザルトの背景が変わる
	Vector3 fallPos = Vector3::Zero;     // 落ちた場所（ワールド）
};

/// <summary>
/// 戦闘中の記録係。時間と撃墜を数えて、最後に BattleResult にまとめる。
/// 自分からは何も見に行かない：Game が時間（Tick）と撃墜の記録（OnDowned）を渡す。
/// </summary>
/// <example>
/// m_record.Reset();                                   // 戦闘の始め
/// m_record.Tick(dt);                                  // 戦闘中（PlayingFlow）だけ
/// for (auto& d : Aircraft::TakeDowned()) m_record.OnDowned(d, m_player);
/// BattleResult r = m_record.Finish(won, hp, content); // 終わったとき
/// </example>
class BattleRecord
{
public:
	/// <summary>記録を空にする。戦闘の始めに呼ぶ。</summary>
	void Reset();
	/// <summary>時間を進める。戦闘中（ポーズ・勝敗の後を除く）だけ呼ぶ。</summary>
	void Tick(float dt) { m_time += dt; }
	/// <summary>いままでの戦闘の時間（秒）。</summary>
	float Time() const { return m_time; }
	/// <summary>撃墜を 1 件数える。敵が落ちたときだけ、落とした機体で自機と味方に分ける。</summary>
	/// <param name="rec">機体が消えるときに積んだ記録。</param>
	/// <param name="player">自機（比べるだけに使う）。</param>
	void OnDowned(const DownedRecord& rec, const Aircraft* player);
	/// <summary>結果にまとめて、スコアを計算する（ベストタイムの欄は、呼んだ側が埋める）。</summary>
	BattleResult Finish(bool won, float hp, const MissionContent& content) const;

private:
	float m_time = 0.0f;
	int m_playerKills = 0;
	int m_allyKills = 0;
};
