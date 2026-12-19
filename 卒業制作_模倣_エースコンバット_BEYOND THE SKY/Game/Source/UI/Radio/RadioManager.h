#pragma once
#include "../UIManager.h"

class Aircraft;

/// <summary>
/// 無線（作業表 No.35）。戦闘中に、司令部の指示や味方（僚機）の声を流し、画面の下にセリフの字幕を出す。
///   ・流すのは同時に 1 つだけ。話している間に次のセリフが来たら、1 つだけ待たせる（古いものは捨てる。ミサイルの警告は優先）
///   ・何を言うかは、戦闘の様子を見て自分で決める（開戦・敵を見つけた・ミサイル・被弾・傷み・残り 1 機・時間切れ間近・全機撃墜）。
///     撃墜だけは Game から教えてもらう（OnEnemyDowned）
///   ・味方がいるミッションでは、僚機の声も使う。いないときは、司令部が代わりに言う
///   ・音声は Windows の読み上げ（司令部 = Ichiro、僚機 = Ayumi）で作り、無線らしく加工した Assets/sound/voice_*.wav
/// Game が持ち、Render の中で毎フレーム Update と Draw を呼ぶ。チュートリアルでは使わない。
/// </summary>
/// <example>
/// m_radio.Init(content.allyCount > 0);                          // ロードのとき
/// m_radio.Update(m_player, timeLimit, elapsed, playing, dt);   // 毎フレーム（playing = 戦闘中でポーズしていない）
/// m_radio.OnEnemyDowned(byPlayer);                              // 敵が落ちたとき
/// m_radio.Draw();
/// </example>
class RadioManager
{
public:
	/// <summary>セリフの種類。</summary>
	enum class Line { Start, Contact, Missile, Hit, LowHp, Kill, AllyKill, LastOne, TimeLow, Complete, AreaWarn, AreaOut, AreaFail,
		TowerTaxi, TowerClear, TowerRotate, TowerGo,   // 管制塔（離陸の演出。TakeoffDirector が頼む）
		LastDown,                                      // 最後の敵機を落とした（Game が頼む。このあと Complete は言わない）
		COUNT };

	/// <summary>字幕の部品を作る。ロードのときに 1 回。</summary>
	/// <param name="hasWingmen">味方（僚機）がいるミッションか。</param>
	void Init(bool hasWingmen);

	/// <summary>戦闘の様子を見て、セリフを決め、流す。毎フレーム 1 回。</summary>
	/// <param name="player">自機。</param>
	/// <param name="timeLimit">制限時間（秒。0 なら制限なし）。</param>
	/// <param name="elapsed">戦闘の経過時間（秒）。</param>
	/// <param name="playing">戦闘中でポーズしていないか（false の間は、時間を止めて字幕を隠す）。</param>
	/// <param name="dt">経過秒。</param>
	void Update(const Aircraft* player, float timeLimit, float elapsed, bool playing, float dt);

	/// <summary>敵が落ちた（Game が撃墜の記録を受け取ったときに呼ぶ）。</summary>
	/// <param name="byPlayer">自機が落としたか。</param>
	void OnEnemyDowned(bool byPlayer);

	/// <summary>Game から頼まれたセリフを流す（作戦空域の警告など）。</summary>
	/// <param name="line">セリフ。</param>
	/// <param name="now">true なら、話している最中でも、いますぐ流す（急ぎの知らせ）。</param>
	void Announce(Line line, bool now);

	/// <summary>字幕を描く。</summary>
	void Draw() { m_ui.Draw(); }

private:
	void Say(Line line);                 // 流す（話している最中なら、待たせる）
	void Start(Line line);               // いますぐ流す
	bool Has(Line line) const;           // このミッションで言えるセリフか（味方のいない僚機のセリフは、代わりの司令部のセリフ）

	ui::UIManager m_ui;
	ui::UIRect* m_back = nullptr;        // 字幕の後ろの帯
	ui::UIText* m_speaker = nullptr;     // 「司令部」「僚機」「管制塔」
	ui::UIText* m_text = nullptr;        // セリフ

	bool  m_inited = false;
	bool  m_hasWingmen = false;
	Line  m_current = Line::COUNT;       // いま話しているセリフ（COUNT = 話していない）
	float m_remain = 0.0f;               // いまのセリフの残りの秒
	Line  m_queued = Line::COUNT;        // 次に話すセリフ（COUNT = なし）
	float m_queuedAge = 0.0f;            // 待たせている秒（古くなったら捨てる）
	float m_gap = 0.0f;                  // セリフとセリフの間の秒
	float m_cooldown[static_cast<int>(Line::COUNT)] = {};   // 同じセリフを、続けて言わないための待ち
	bool  m_said[static_cast<int>(Line::COUNT)] = {};       // 1 回だけ言うセリフを、もう言ったか

	// 見張り（前のフレームの様子）
	bool  m_started = false;             // 開戦のセリフを言ったか
	float m_startWait = 0.0f;            // 戦闘が始まってから、開戦のセリフまでの待ち
	int   m_lastHits = 0;
	bool  m_hitsSeen = false;
	bool  m_missileIncoming = false;     // 前のフレームで、自分を追うミサイルがあったか
	int   m_maxEnemies = 0;              // 見えた中でいちばん多い敵の数（全機撃墜の判定に使う）
};