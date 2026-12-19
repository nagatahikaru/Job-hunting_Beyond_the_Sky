#include "stdafx.h"
#include "ResultUI.h"
#include <cwchar>
#include <cmath>
#include "../../TimeText.h"
#include "../../Lang.h"
#include "../../../Scene/GameLoop/GameLoop.h"

using ui::Ease;

namespace {
	// ---- 配置 ----
	const float TITLE_Y = 360.0f;        // 結果の文字と帯
	const float PANEL_Y = 10.0f;         // 戦果の枠の中心
	const float LABEL_X = -400.0f;       // 行の名前の左端
	const float VALUE_X = 400.0f;        // 行の値の右端
	const float ROW_TOP = 160.0f;        // 1 行目の高さ
	const float ROW_STEP = 62.0f;        // 行の間隔
	const float SCORE_GAP = 62.0f;       // 行の並びの下から、スコアまで
	const float LINE_UP = 85.0f;         // スコアから、区切りの線まで（上へ）
	const float RECORD_X = 215.0f;       // NEW RECORD の右端（ベストタイムの値の左）
	const float ROW_SCALE = 0.9f;
	const float SCORE_SCALE = 1.5f;
	const float PRESS_Y = -400.0f;

	// ---- 出る順番（秒）----
	const float ROW_START = 1.0f;        // 1 行目が出はじめる
	const float ROW_DELAY = 0.15f;       // 行ごとのずれ
	const float COUNT_TIME = 1.2f;       // スコアの数え上げにかける時間

	const Vector4 WHITE(1.0f, 1.0f, 1.0f, 0.0f);          // 出るときは透明から
	const Vector4 LABEL_COLOR(0.75f, 0.85f, 1.0f, 0.0f);
	const Vector4 RECORD_COLOR(1.0f, 0.9f, 0.3f, 0.0f);
	const Vector4 SHADOW(0.0f, 0.0f, 0.0f, 0.8f);

	// ---- 作戦報告書（撃墜・時間切れのときの背景）----
	const Vector4 DESK_COLOR(0.10f, 0.09f, 0.08f, 1.0f);        // 紙の下の机
	const Vector4 PAPER_COLOR(0.93f, 0.91f, 0.85f, 1.0f);
	const Vector4 PAPER_UNDER_COLOR(0.80f, 0.78f, 0.72f, 1.0f); // 下に重なった、もう 1 枚の紙
	const Vector4 RULE_COLOR(0.55f, 0.65f, 0.75f, 0.5f);        // 罫線
	const Vector4 INK(0.12f, 0.14f, 0.20f, 1.0f);               // 紙に書いた文字
	const Vector4 STAMP_RED(0.75f, 0.12f, 0.10f, 0.9f);         // 判の赤
	const float PAPER_W = 1500.0f, PAPER_H = 1020.0f;
	const float UNDER_ROT_DEG = 2.5f;     // 下の紙の傾き
	const float PAPER_LEFT = -700.0f;     // 紙に書く文字の左端
	const float PAPER_RIGHT = 700.0f;
	const float HEADER_Y = 480.0f;        // 見出し（結果の帯より上）
	const float RULE_TOP = 420.0f;        // 1 本目の罫線
	const float RULE_STEP = 48.0f;
	const float INFO_Y = -275.0f;         // 作戦名・経過時間の行（戦果の枠の下）
	const float INFO_STEP = 50.0f;
	const float INFO_SCALE = 0.7f;
	const float REPORT_SHIFT_X = -170.0f; // 報告書のとき、戦果の枠と行を左へ寄せる量（右に判の場所をあける）
	const float SCENE_SHIFT_X = -420.0f;  // 帰還・残骸の場面のとき、戦果の枠を左へ寄せる量（右に 3D を見せる。ResultView.h と組）
	// 判（紙の右の余白）。傾けたときの横の幅（400·cos12° + 180·sin12° ≒ 428）が、戦果の枠の右（310）と紙の右の端（750）のあいだに入る場所
	const float STAMP_X = 528.0f, STAMP_Y = 120.0f;
	const float STAMP_W = 400.0f, STAMP_H = 180.0f;
	const float STAMP_LINE = 14.0f;       // 判の枠の太さ
	const float STAMP_DEG = -12.0f;       // 判の傾き
	const float STAMP_TEXT_SCALE = 2.5f;  // 「未帰還」の幅が約 330 で、枠の内側（372）いっぱいに近い大きさ
	// フォントは、指定した高さより上に文字を描く。文字の大きさに合わせて下げて、真ん中にそろえる（ほかの画面と同じ）
	const float TEXT_DROP_PER_SCALE = 12.5f;
	float Drop(float scale) { return TEXT_DROP_PER_SCALE * scale; }
	// 字の左に少し隙間があるので、真ん中にそろえた文字は、大きいほど右へ寄って見える。その分（画面で測った値）を左へ戻す
	const float TEXT_RIGHT_PER_SCALE = 5.3f;
	float Right(float scale) { return TEXT_RIGHT_PER_SCALE * scale; }
	const float STAMP_DELAY = 1.4f;       // 判が押されるまでの秒
	const float STAMP_POP = 1.8f;         // 押される前の大きさ（倍）

	// 戦果の 1 行の中身（表で並べる）
	struct RowText
	{
		const wchar_t* label;
		wchar_t value[32];
	};
}

void ResultUI::OnBuild()
{
	const bool won = m_result.won;

	// 背景：勝ちは明るい青み、負けは暗い赤み（後ろの 3D の場面に、薄く色をかける）。撃墜・時間切れは、報告書の紙
	// 自機が陸や海に落ちたときは、後ろに残骸の場面（WreckSite）があるので、紙は出さない
	const bool fell = m_result.fate == WreckFate::FellLand || m_result.fate == WreckFate::FellSea;
	const bool report = !won && !fell && (m_result.cause == LoseCause::ShotDown || m_result.cause == LoseCause::TimeUp);
	m_shiftX = report ? REPORT_SHIFT_X : ((won || fell) ? SCENE_SHIFT_X : 0.0f);
	if (report)   BuildReport();
	else if (won) m_ui.AddScreen({ 0.05f, 0.15f, 0.25f, 0.15f });   // 帰還の様子が見えるように、うすく
	else if (fell) m_ui.AddScreen({ 0.20f, 0.02f, 0.02f, 0.20f });
	else          m_ui.AddScreen({ 0.20f, 0.02f, 0.02f, 0.55f });

	// 帯：上に、左右から広がる
	auto* band = m_ui.AddRect(0.0f, TITLE_Y, 0.0f, 180.0f, { 0.0f, 0.0f, 0.0f, 0.75f });
	m_ui.SizeTo(band, 1920.0f, 180.0f, 0.7f, Ease::OutCubic);

	// 結果の文字：ポンと大きく出て、ちょうどいい大きさに落ち着く（OutBack）
	const Vector4 col = won ? Vector4(0.7f, 1.0f, 0.8f, 0.0f) : Vector4(1.0f, 0.45f, 0.4f, 0.0f);
	auto* text = m_ui.AddText(won ? lang::T(L"MISSION COMPLETE", L"作戦成功") : lang::T(L"MISSION FAILED", L"作戦失敗"), -Right(2.0f), TITLE_Y, 0.5f, col);
	text->SetShadow(true, 2.0f, SHADOW);
	m_ui.ScaleTo(text, 2.0f, 0.9f, Ease::OutBack, 0.4f);
	m_ui.FadeTo(text, 1.0f, 0.5f, Ease::OutCubic, 0.4f);
	// 失敗の理由を、結果の文字のすぐ下に小さく出す
	const wchar_t* why = nullptr;
	if (!won) {
		switch (m_result.cause) {
		case LoseCause::ShotDown: why = lang::T(L"SHOT DOWN", L"撃墜された"); break;
		case LoseCause::Crashed:  why = lang::T(L"CRASHED", L"墜落した"); break;
		case LoseCause::LeftArea: why = lang::T(L"LEFT THE MISSION AREA", L"作戦空域を離脱した"); break;
		case LoseCause::TimeUp:   why = lang::T(L"TIME UP", L"時間切れ"); break;
		default: if (m_result.leftArea) why = lang::T(L"LEFT THE MISSION AREA", L"作戦空域を離脱した"); break;
		}
	}
	if (why) {
		auto* reason = m_ui.AddText(why, -Right(0.7f), TITLE_Y - 62.0f, 0.7f, Vector4(1.0f, 0.75f, 0.6f, 0.0f));
		reason->SetShadow(true, 1.5f, SHADOW);
		m_ui.FadeTo(reason, 1.0f, 0.5f, Ease::OutCubic, 0.9f);
	}

	// 戦果の枠
	auto* panel = m_ui.AddRect(m_shiftX, PANEL_Y, 960.0f, 0.0f, { 0.0f, 0.0f, 0.0f, 0.55f });
	m_ui.SizeTo(panel, 960.0f, 460.0f, 0.5f, Ease::OutCubic, 0.7f);

	// ---- 戦果の行（新しい行は、この表に 1 行足す）----
	RowText rows[4] = {
		{ lang::T(L"TIME", L"タイム"), {} },
		{ lang::T(L"BEST TIME", L"ベストタイム"), {} },
		{ lang::T(L"ENEMIES DOWN (YOU)", L"撃墜数（自分）"), {} },
		{ lang::T(L"ALLY KILLS", L"味方の撃墜数"), {} },
	};
	ui::FormatTime(m_result.time, rows[0].value, 32);
	if (m_result.hasBest) ui::FormatTime(m_result.best, rows[1].value, 32);
	else                  swprintf_s(rows[1].value, L"--:--.--");
	swprintf_s(rows[2].value, L"%d / %d", m_result.playerKills, m_result.enemyTotal);
	swprintf_s(rows[3].value, L"%d", m_result.allyKills);

	const int ROW_COUNT = static_cast<int>(sizeof(rows) / sizeof(rows[0]));
	for (int i = 0; i < ROW_COUNT; i++) {
		AddRow(rows[i].label, rows[i].value, ROW_TOP - i * ROW_STEP, ROW_START + i * ROW_DELAY);
	}

	// ベストタイムを更新したら、その値の左に「NEW RECORD」を点滅させる
	if (m_result.newRecord) {
		auto* rec = m_ui.AddText(lang::T(L"NEW RECORD", L"新記録"), m_shiftX + RECORD_X, ROW_TOP - ROW_STEP, 0.8f, RECORD_COLOR);
		rec->SetPivot(1.0f, 0.5f);
		rec->SetShadow(true, 2.0f, SHADOW);
		m_ui.FadeTo(rec, 1.0f, 0.3f, Ease::Linear, ROW_START + ROW_COUNT * ROW_DELAY);
		m_ui.Blink(rec, 0.8f, 0.3f, 1.0f);
	}

	// スコア：行のあとに出て、0 から数え上がる（OnUpdate）
	const float scoreY = ROW_TOP - ROW_COUNT * ROW_STEP - SCORE_GAP;
	m_ui.AddRect(m_shiftX, scoreY + LINE_UP, 800.0f, 2.0f, { 0.6f, 0.8f, 1.0f, 0.6f });   // 区切りの線
	m_scoreStart = ROW_START + ROW_COUNT * ROW_DELAY + 0.2f;
	auto* label = m_ui.AddText(lang::T(L"SCORE", L"スコア"), m_shiftX + LABEL_X, scoreY, 1.1f, LABEL_COLOR);
	label->SetPivot(0.0f, 0.5f);
	label->SetShadow(true, 2.0f, SHADOW);
	m_ui.FadeTo(label, 1.0f, 0.3f, Ease::Linear, m_scoreStart);
	m_score = m_ui.AddText(L"0", m_shiftX + VALUE_X, scoreY, SCORE_SCALE, WHITE);
	m_score->SetPivot(1.0f, 0.5f);
	m_score->SetShadow(true, 2.0f, SHADOW);
	m_ui.FadeTo(m_score, 1.0f, 0.3f, Ease::Linear, m_scoreStart);

	if (report) BuildStamp();   // 判は、戦果の枠より手前に（あとから押した判に見えるように）

	auto* press = m_ui.AddText(lang::T(L"PRESS A TO RETURN TO MISSION SELECT", L"A：作戦選択へ戻る"), -Right(0.9f), PRESS_Y - Drop(0.9f), 0.9f, WHITE);
	m_ui.FadeTo(press, 1.0f, 0.6f, Ease::Linear, m_scoreStart + COUNT_TIME);
	m_ui.Blink(press, 1.4f, 0.35f, 1.0f);
}

void ResultUI::AddRow(const wchar_t* label, const wchar_t* value, float y, float delay)
{
	auto* l = m_ui.AddText(label, m_shiftX + LABEL_X, y, ROW_SCALE, LABEL_COLOR);
	l->SetPivot(0.0f, 0.5f);   // 左端をそろえる
	l->SetShadow(true, 2.0f, SHADOW);
	m_ui.FadeTo(l, 1.0f, 0.3f, Ease::Linear, delay);

	auto* v = m_ui.AddText(value, m_shiftX + VALUE_X, y, ROW_SCALE, WHITE);
	v->SetPivot(1.0f, 0.5f);   // 右端をそろえる（数字の桁が変わっても、右がそろう）
	v->SetShadow(true, 2.0f, SHADOW);
	m_ui.FadeTo(v, 1.0f, 0.3f, Ease::Linear, delay);
}

// 撃墜・時間切れのときの背景：机の上の作戦報告書（後ろの 3D の代わりに、2D で描く）
// 戦果の枠（半透明の黒）が紙の真ん中に重なるので、紙に書く文字は、枠の外（上の見出し・下の欄・右の余白の判）に置く
void ResultUI::BuildReport()
{
	const bool shotDown = (m_result.cause == LoseCause::ShotDown);
	m_ui.AddScreen(DESK_COLOR);
	auto* under = m_ui.AddRect(40.0f, -20.0f, PAPER_W, PAPER_H, PAPER_UNDER_COLOR);
	under->rotationDeg = UNDER_ROT_DEG;
	m_ui.AddRect(0.0f, 0.0f, PAPER_W, PAPER_H, PAPER_COLOR);
	for (float y = RULE_TOP; y > -PAPER_H * 0.5f + 40.0f; y -= RULE_STEP) {
		m_ui.AddRect(0.0f, y, PAPER_W - 100.0f, 2.0f, RULE_COLOR);
	}

	// 見出し（左）と、機密の印（右）
	auto* head = m_ui.AddText(lang::T(L"MISSION REPORT", L"作戦報告書"), PAPER_LEFT, HEADER_Y - Drop(0.9f), 0.9f, INK);
	head->SetPivot(0.0f, 0.5f);
	auto* secret = m_ui.AddText(lang::T(L"CONFIDENTIAL", L"機密"), PAPER_RIGHT, HEADER_Y - Drop(0.8f), 0.8f, STAMP_RED);
	secret->SetPivot(1.0f, 0.5f);

	// 下の欄：作戦名・経過時間・結果
	Sortie sortie;
	if (GameLoop* loop = GameLoop::Find()) sortie = loop->GetSortie();
	wchar_t time[32];
	ui::FormatTime(m_result.time, time, 32);
	wchar_t line[192];
	swprintf_s(line, L"%ls%ls    %ls%ls", lang::T(L"OPERATION: ", L"作戦名："), missions::Name(missions::Content(sortie)), lang::T(L"ELAPSED: ", L"経過時間："), time);
	auto* info = m_ui.AddText(line, PAPER_LEFT, INFO_Y - Drop(INFO_SCALE), INFO_SCALE, INK);
	info->SetPivot(0.0f, 0.5f);
	const wchar_t* verdict = shotDown
		? lang::T(L"RESULT: MISSING - SHOT DOWN BY ENEMY FIRE", L"結果：未帰還（敵の攻撃により撃墜）")
		: lang::T(L"RESULT: FAILED - TIME LIMIT EXCEEDED", L"結果：作戦失敗（時間切れ）");
	auto* result = m_ui.AddText(verdict, PAPER_LEFT, INFO_Y - INFO_STEP - Drop(INFO_SCALE), INFO_SCALE, INK);
	result->SetPivot(0.0f, 0.5f);

	// 下の「A：戻る」が、明るい紙の上でも読めるように、暗い帯を敷く
	m_ui.AddRect(0.0f, PRESS_Y, 1920.0f, 64.0f, { 0.0f, 0.0f, 0.0f, 0.6f });
}

// 報告書の判：赤い枠 → 中の紙の色 → 文字 を、同じ中心・同じ角度で重ねる。少し遅れて、大きい所からポンと押される
void ResultUI::BuildStamp()
{
	const bool shotDown = (m_result.cause == LoseCause::ShotDown);
	// 文字は、指定した位置より上に描かれる。その分を、判と同じ角度に回して差し引き、枠の真ん中に来るようにする
	// （回す向き：rotationDeg がマイナスで右回り。上向きの (0, d) は (d·sin a, d·cos a) へ。a = -STAMP_DEG）
	const float a = -STAMP_DEG * 3.14159265f / 180.0f;
	const float d = Drop(STAMP_TEXT_SCALE);
	const float b = Right(STAMP_TEXT_SCALE);   // 右への寄りの分。右向きの (b, 0) は、傾けると (b·cos a, -b·sin a)
	const Vector2 textPos(STAMP_X - d * std::sin(a) - b * std::cos(a), STAMP_Y - d * std::cos(a) + b * std::sin(a));
	const Vector4 red0(STAMP_RED.x, STAMP_RED.y, STAMP_RED.z, 0.0f);
	const Vector4 paper0(PAPER_COLOR.x, PAPER_COLOR.y, PAPER_COLOR.z, 0.0f);
	ui::UIElement* parts[3] = {
		m_ui.AddRect(STAMP_X, STAMP_Y, STAMP_W, STAMP_H, red0),
		m_ui.AddRect(STAMP_X, STAMP_Y, STAMP_W - STAMP_LINE * 2.0f, STAMP_H - STAMP_LINE * 2.0f, paper0),
		m_ui.AddText(shotDown ? lang::T(L"MIA", L"未帰還") : lang::T(L"FAILED", L"失敗"), textPos.x, textPos.y, STAMP_TEXT_SCALE, red0),
	};
	const float alphas[3] = { STAMP_RED.w, 1.0f, STAMP_RED.w };
	const float scales[3] = { 1.0f, 1.0f, STAMP_TEXT_SCALE };
	for (int i = 0; i < 3; i++) {
		parts[i]->rotationDeg = STAMP_DEG;
		parts[i]->scale = scales[i] * STAMP_POP;
		m_ui.FadeTo(parts[i], alphas[i], 0.12f, Ease::Linear, STAMP_DELAY);
		m_ui.ScaleTo(parts[i], scales[i], 0.22f, Ease::OutCubic, STAMP_DELAY);
	}
}

void ResultUI::OnUpdate(float dt)
{
	m_time += dt;
	if (m_score == nullptr) return;
	float t = (m_time - m_scoreStart) / COUNT_TIME;   // 0〜1：数え上げの進み具合
	t = (t < 0.0f) ? 0.0f : (t > 1.0f ? 1.0f : t);
	const float eased = 1.0f - (1.0f - t) * (1.0f - t);   // 終わりに向かって、ゆっくりになる
	wchar_t buf[16];
	swprintf_s(buf, L"%d", static_cast<int>(m_result.score * eased));
	m_score->SetText(buf);
}
