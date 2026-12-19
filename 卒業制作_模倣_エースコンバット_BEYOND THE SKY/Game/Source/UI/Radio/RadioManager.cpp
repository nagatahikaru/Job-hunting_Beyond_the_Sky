#include "stdafx.h"
#include "RadioManager.h"
#include "../../Object/Actor/Aircraft.h"
#include "../../Object/Actor/WeaponSystem/Missile/Missile.h"
#include "../../SoundManager/SoundManager.h"
#include "../Lang.h"

namespace {
	/// <summary>セリフ 1 つ（話す人・字幕・音声。味方がいないときの、代わりの司令部の音声）。</summary>
	struct LineDef
	{
		bool        wingman;      // true = 僚機が話す（味方がいないときは、cmdVoice の司令部が代わりに話す。無ければ言わない）
		const wchar_t* text;      // 字幕（僚機の言い方）
		snd::Id     voice;        // 音声
		float       seconds;      // 音声の長さ（秒。Assets/sound/voice_*.wav を ffprobe で測った値。字幕を出しておく時間）
		const wchar_t* cmdText;   // 味方がいないときの、司令部の字幕（nullptr なら、そのときは言わない）
		snd::Id     cmdVoice;
		float       cmdSeconds;
		float       cooldown;     // 同じセリフを、また言えるまでの秒（0 なら 1 回だけ）
		const wchar_t* textEn;    // 英語のときの字幕（声は日本語のまま。作業表 No.23）
		const wchar_t* cmdTextEn; // 英語のときの、司令部の字幕
	};

	// ---- セリフの表（RadioManager::Line と同じ順）。言い回しを変えるときは、voice_*.wav も作り直す（scratchpad の make_voices.ps1）----
	const LineDef LINES[] = {
		// Start
		{ false, L"司令部より各機へ。作戦を開始する。敵機をすべて撃墜せよ。", snd::Id::VoiceStart, 6.9f, nullptr, snd::Id::VoiceStart, 0.0f, 0.0f, L"HQ to all units. The operation begins. Shoot down every enemy.", nullptr },
		// Contact（味方がいれば僚機が「交戦に入る」、いなければ司令部が「交戦を許可する」）
		{ true,  L"敵機を確認、交戦に入る！", snd::Id::VoiceEngage, 3.3f, L"レーダーに敵機。交戦を許可する。", snd::Id::VoiceContact, 4.0f, 0.0f, L"Enemy in sight, engaging!", L"Enemies on radar. You are cleared to engage." },
		// Missile
		{ true,  L"ミサイルが来るぞ！ よけろ！", snd::Id::VoiceMissile, 3.1f, L"ミサイル接近。回避しろ。", snd::Id::VoiceMissileCmd, 3.4f, 15.0f, L"Missile incoming! Break!", L"Missile approaching. Evade." },
		// Hit（味方がいないときは言わない）
		{ true,  L"被弾したぞ！ まだ飛べるか！", snd::Id::VoiceHit, 3.2f, nullptr, snd::Id::VoiceHit, 0.0f, 20.0f, L"You're hit! Can you still fly?", nullptr },
		// LowHp
		{ true,  L"煙が出てるぞ！ 無理をするな！", snd::Id::VoiceLowHp, 3.5f, L"機体の損傷が大きい。無理をするな。", snd::Id::VoiceLowHpCmd, 4.1f, 0.0f, L"You're trailing smoke! Don't push it!", L"Heavy damage to your aircraft. Don't push it." },
		// Kill（自機が落とした。味方がいないときは言わない）
		{ true,  L"撃墜確認！ いい腕だ！", snd::Id::VoiceKill, 3.2f, nullptr, snd::Id::VoiceKill, 0.0f, 8.0f, L"Kill confirmed! Nice shooting!", nullptr },
		// AllyKill（味方が落とした）
		{ true,  L"こちらも一機落とした！", snd::Id::VoiceAllyKill, 2.3f, nullptr, snd::Id::VoiceAllyKill, 0.0f, 8.0f, L"I got one too!", nullptr },
		// LastOne
		{ false, L"残りは一機だ。片付けろ。", snd::Id::VoiceLastOne, 3.4f, nullptr, snd::Id::VoiceLastOne, 0.0f, 0.0f, L"One left. Finish it.", nullptr },
		// TimeLow
		{ false, L"時間がない。急げ。", snd::Id::VoiceTimeLow, 2.9f, nullptr, snd::Id::VoiceTimeLow, 0.0f, 0.0f, L"We're out of time. Hurry.", nullptr },
		// Complete
		{ false, L"全機撃墜を確認。よくやった。帰投せよ。", snd::Id::VoiceComplete, 5.4f, nullptr, snd::Id::VoiceComplete, 0.0f, 0.0f, L"All enemies down. Good work. Return to base.", nullptr },
		// AreaWarn（作戦空域の境目に近い。Game が頼む）
		{ false, L"作戦空域の境界に近づいている。引き返せ。", snd::Id::VoiceAreaWarn, 4.9f, nullptr, snd::Id::VoiceAreaWarn, 0.0f, 20.0f, L"You're nearing the mission area border. Turn back.", nullptr },
		// AreaOut（作戦空域の外に出た）
		{ false, L"作戦空域を離脱している。直ちに戻れ。", snd::Id::VoiceAreaOut, 4.6f, nullptr, snd::Id::VoiceAreaOut, 0.0f, 0.0f, L"You are leaving the mission area. Return immediately.", nullptr },
		// AreaFail（戻らなかった：失敗）
		{ false, L"作戦空域を離脱した。作戦は失敗だ。", snd::Id::VoiceAreaFail, 4.8f, nullptr, snd::Id::VoiceAreaFail, 0.0f, 0.0f, L"You have left the mission area. The mission has failed.", nullptr },
		// TowerTaxi / TowerClear / TowerRotate / TowerGo（離陸。管制塔の声）
		{ false, L"管制塔より一番機。滑走路への進入を許可する。", snd::Id::VoiceTowerTaxi, 4.8f, nullptr, snd::Id::VoiceTowerTaxi, 0.0f, 0.0f, L"Tower to lead. You are cleared onto the runway.", nullptr },
		{ false, L"離陸を許可する。ここから操縦を渡す。エンジン全開で加速せよ。", snd::Id::VoiceTowerClear, 6.3f, nullptr, snd::Id::VoiceTowerClear, 0.0f, 0.0f, L"Cleared for takeoff. You have control. Full throttle.", nullptr },
		{ false, L"速度よし。機首を上げろ。", snd::Id::VoiceTowerRotate, 3.1f, nullptr, snd::Id::VoiceTowerRotate, 0.0f, 0.0f, L"Speed is good. Rotate.", nullptr },
		{ false, L"離陸を確認。作戦空域へ向かえ。健闘を祈る。", snd::Id::VoiceTowerGo, 5.4f, nullptr, snd::Id::VoiceTowerGo, 0.0f, 0.0f, L"You're airborne. Proceed to the mission area. Good luck.", nullptr },
		// LastDown（最後の敵機。自機は自動操縦になる）
		{ false, L"最後の敵機の撃墜を確認。自動操縦に切り替える。", snd::Id::VoiceLastDown, 5.4f, nullptr, snd::Id::VoiceLastDown, 0.0f, 0.0f, L"Last enemy down. Switching you to autopilot.", nullptr },
	};
	static_assert(sizeof(LINES) / sizeof(LINES[0]) == static_cast<int>(RadioManager::Line::COUNT), "LINES の行数を RadioManager::Line に合わせる");

	const float START_DELAY = 2.0f;        // 戦闘が始まってから、開戦のセリフまで（MISSION START の表示と重ねすぎない）
	const float CONTACT_RANGE = 12000.0f;  // この距離に敵が入ったら「敵を見つけた」
	const float LOW_HP = 35.0f;            // 耐久がこれより減ったら「傷んでいる」
	const float TIME_LOW = 60.0f;          // 残り時間がこれより少なくなったら「急げ」
	const float GAP = 0.4f;                // セリフとセリフの間
	const float QUEUE_MAX_AGE = 4.0f;      // 待たせたセリフが、これより古くなったら捨てる（遅れて言っても意味がない）
	const float SUB_Y = 0.44f;             // 字幕の帯の高さ（画面の高さに対する割合。上の中央。下の中央は、機体が見えるように空ける）
	const float SUB_W = 900.0f;            // 字幕の帯の幅
	const float SUB_H = 64.0f;             // 字幕の帯の高さ（話す人の名前と、字幕の 2 段）
	const float SUB_PAD = 20.0f;           // 帯の左端から、文字までの間
	const float SPEAKER_SCALE = 0.5f;
	const float TEXT_SCALE = 0.65f;
	const float TEXT_DROP_PER_SCALE = 12.5f; // このフォントは、指定した高さより上に描かれる。大きさ × これだけ下げる
}

void RadioManager::Init(bool hasWingmen)
{
	m_ui.SetProfileId(prof::Id::UiRadio);   // 描画の時間と描いた数を測る（FPS の調査）
	m_ui.SetTextOnTop(true);   // 四角・画像を先に描き、文字は最後に 1 回でまとめて描く（まとめ描きを減らして軽くする）
	const float H = static_cast<float>(FRAME_BUFFER_H);
	const float y = H * SUB_Y;
	m_hasWingmen = hasWingmen;
	m_back = m_ui.AddRect(0.0f, y, SUB_W, SUB_H, Vector4(0.0f, 0.0f, 0.0f, 0.35f));   // 薄い帯
	m_speaker = m_ui.AddText(L"", -SUB_W * 0.5f + SUB_PAD, y + SUB_H * 0.25f - SPEAKER_SCALE * TEXT_DROP_PER_SCALE, SPEAKER_SCALE, Vector4(1.0f, 0.85f, 0.35f, 1.0f));   // 上の段：話す人
	m_speaker->SetPivot(0.0f, 0.5f);
	m_text = m_ui.AddText(L"", -SUB_W * 0.5f + SUB_PAD, y - SUB_H * 0.2f - TEXT_SCALE * TEXT_DROP_PER_SCALE, TEXT_SCALE, Vector4(1.0f, 1.0f, 1.0f, 1.0f));   // 下の段：字幕
	m_text->SetPivot(0.0f, 0.5f);
	m_text->maxWidth = SUB_W - SUB_PAD * 2.0f;   // 帯からはみ出さないように
	for (ui::UIText* t : { m_speaker, m_text }) t->SetShadow(true, 1.5f, Vector4(0.0f, 0.0f, 0.0f, 0.8f));
	m_back->visible = m_speaker->visible = m_text->visible = false;
	m_inited = true;
}

bool RadioManager::Has(Line line) const
{
	const LineDef& d = LINES[static_cast<int>(line)];
	return !d.wingman || m_hasWingmen || d.cmdText != nullptr;
}

void RadioManager::Say(Line line)
{
	const int i = static_cast<int>(line);
	if (!m_inited || !Has(line)) return;
	if (m_cooldown[i] > 0.0f) return;
	const LineDef& d = LINES[i];
	if (d.cooldown <= 0.0f) {                 // 1 回だけ言うセリフ
		if (m_said[i]) return;
		m_said[i] = true;
	}
	else {
		m_cooldown[i] = d.cooldown;
	}

	if (m_current == Line::COUNT && m_gap <= 0.0f) { Start(line); return; }
	// 話している最中：1 つだけ待たせる。ミサイルの警告は、ほかの待ちより優先
	if (m_queued == Line::COUNT || line == Line::Missile || m_queued != Line::Missile) {
		m_queued = line;
		m_queuedAge = 0.0f;
	}
}

void RadioManager::Start(Line line)
{
	const LineDef& d = LINES[static_cast<int>(line)];
	const bool asCmd = d.wingman && !m_hasWingmen;   // 味方がいないので、司令部が代わりに話す
	const bool wing = d.wingman && !asCmd;
	const bool tower = line >= Line::TowerTaxi && line <= Line::TowerGo;
	m_speaker->SetText(wing ? lang::T(L"WINGMAN", L"僚機") : (tower ? lang::T(L"TOWER", L"管制塔") : lang::T(L"HQ", L"司令部")));
	m_speaker->color = wing ? Vector4(0.55f, 0.85f, 1.0f, 1.0f) : Vector4(1.0f, 0.85f, 0.35f, 1.0f);
	if (lang::IsJa()) m_text->SetText(asCmd ? d.cmdText : d.text);
	else              m_text->SetText(asCmd ? (d.cmdTextEn ? d.cmdTextEn : d.cmdText) : d.textEn);
	SoundManager::Get().PlaySE(asCmd ? d.cmdVoice : d.voice);
	m_current = line;
	m_remain = asCmd ? d.cmdSeconds : d.seconds;
}

void RadioManager::Announce(Line line, bool now)
{
	if (!m_inited || !Has(line)) return;
	if (line == Line::LastDown) m_said[static_cast<int>(Line::Complete)] = true;   // 同じ意味のセリフを続けない
	if (now) { m_queued = Line::COUNT; Start(line); return; }   // 急ぎ：待たせていたセリフも捨てて、いますぐ
	Say(line);
}

void RadioManager::OnEnemyDowned(bool byPlayer)
{
	if (!m_inited) return;
	Say(byPlayer ? Line::Kill : Line::AllyKill);
	int remaining = 0;
	for (const Aircraft* a : Aircraft::GetAll()) {
		if (a->GetTeam() == Team::Enemy && !a->IsDead()) remaining++;
	}
	if (remaining == 1 && m_maxEnemies > 1) Say(Line::LastOne);
}

void RadioManager::Update(const Aircraft* p, float timeLimit, float elapsed, bool playing, float dt)
{
	if (!m_inited) return;
	m_ui.Update(dt);
	const bool alive = p != nullptr && Aircraft::Exists(p) && !p->IsDead();
	const bool show = playing && m_current != Line::COUNT;
	m_back->visible = m_speaker->visible = m_text->visible = show;
	if (!playing) return;   // ポーズ中は、時間も止める

	for (float& c : m_cooldown) if (c > 0.0f) c -= dt;

	// いま話しているセリフ → 終わったら、少し間をあけて、待たせていたセリフ
	if (m_current != Line::COUNT) {
		m_remain -= dt;
		if (m_remain <= 0.0f) { m_current = Line::COUNT; m_gap = GAP; }
	}
	else if (m_gap > 0.0f) {
		m_gap -= dt;
	}
	if (m_queued != Line::COUNT) {
		m_queuedAge += dt;
		if (m_queuedAge > QUEUE_MAX_AGE && m_queued != Line::Missile) m_queued = Line::COUNT;
		else if (m_current == Line::COUNT && m_gap <= 0.0f) { const Line l = m_queued; m_queued = Line::COUNT; Start(l); }
	}

	if (!alive) return;

	// ---- 戦闘の様子を見て、セリフを決める ----
	int enemies = 0;
	bool contact = false;
	for (const Aircraft* a : Aircraft::GetAll()) {
		if (a->GetTeam() != Team::Enemy || a->IsDead()) continue;
		enemies++;
		if ((a->GetPosition() - p->GetPosition()).Length() < CONTACT_RANGE) contact = true;
	}
	if (enemies > m_maxEnemies) m_maxEnemies = enemies;

	// 開戦（少し待ってから）
	if (!m_started) {
		m_startWait += dt;
		if (m_startWait >= START_DELAY) { m_started = true; Say(Line::Start); }
	}
	// 敵を見つけた
	if (m_started && contact) Say(Line::Contact);

	// ミサイルが来た（追ってくるミサイルが、無い → 有る に変わった瞬間）
	bool incoming = false;
	QueryGOs<Missile>("missile", [&](Missile* m) {
		if (m->IsFlying() && m->GetTarget() == p) incoming = true;
		return true;
	});
	if (incoming && !m_missileIncoming) Say(Line::Missile);
	m_missileIncoming = incoming;

	// 当たった・傷みが大きい
	const int hits = p->GetHitCount();
	if (m_hitsSeen && hits > m_lastHits) Say(Line::Hit);
	m_lastHits = hits;
	m_hitsSeen = true;
	if (p->GetHP() < LOW_HP) Say(Line::LowHp);

	// 時間がない
	if (timeLimit > 0.0f && timeLimit - elapsed < TIME_LOW) Say(Line::TimeLow);

	// 全機撃墜（敵が一度でもいて、全部いなくなった）
	if (m_maxEnemies > 0 && enemies == 0) Say(Line::Complete);
}