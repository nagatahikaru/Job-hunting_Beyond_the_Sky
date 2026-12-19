#include "stdafx.h"
#include "PauseMenu.h"
#include <algorithm>
#include <cmath>
#include "../../SoundManager/SoundManager.h"
#include "../../Object/GameSettings.h"
#include "../../UI/ControlGuide/ControlGuide.h"
#include "../../UI/Tips/Tips.h"
#include "../../UI/Lang.h"
#include "../../Mission/MissionTable.h"
#include "../GameLoop/GameLoop.h"

namespace {
	// ---- ウィンドウ（画面の真ん中に出す枠つきの四角。中にメニューを入れる） ----
	const float VEIL_ALPHA = 0.35f;                 // 画面全体にかける暗さ（周りの戦闘が見える程度）
	const float WIN_MAIN_W = 1100.0f;               // メインの画面のときの大きさ
	const float WIN_MAIN_H = 760.0f;
	const float WIN_VOL_W = 1400.0f;                // VOLUME のとき（名前・棒・数字が横に並ぶので広く）
	const float WIN_VOL_H = 760.0f;
	const float WIN_CTRL_W = 1240.0f;               // CONTROLS のとき（操作の一覧が長いので高く）
	const float WIN_CTRL_H = 960.0f;
	const float WIN_STAT_W = 1300.0f;               // 作戦の状況のとき（目標・失敗の条件の長い 1 行が入る幅）
	const float WIN_STAT_H = 800.0f;
	const float HEADER_H = 110.0f;                  // 上の見出しの帯の高さ（ここに PAUSE を出す）
	const float TITLE_SCALE = 1.6f;                 // 題字の PAUSE の大きさ（帯の中に収まる大きさ）
	const float TITLE_DROP = 20.0f;                 // 題字を帯の真ん中より下げる量（このフォントは、文字が指定した位置より上に描かれるため）
	const float VOL_CURSOR_MARGIN = 40.0f;          // VOLUME のカーソルの帯の、左右の余白（ウィンドウの端から）
	const float FRAME = 3.0f;                       // 枠の太さ
	const float SHADOW_OFFSET = 12.0f;              // ウィンドウの影を、右下にずらす量
	const float WIN_FOLLOW = 14.0f;                 // 大きさを目標に近づける速さ（大きいほど速い）
	const float WIN_OPEN_RATIO = 0.85f;             // 開いたときの大きさ（目標に対する割合）。ここから広がる
	const Vector4 FRAME_COLOR(0.55f, 0.75f, 1.0f, 1.0f);
	const Vector4 BODY_COLOR(0.04f, 0.06f, 0.12f, 0.92f);
	const Vector4 HEADER_COLOR(0.10f, 0.16f, 0.30f, 1.0f);

	// ---- 中身の置き方（ウィンドウに収まる高さ） ----
	const float MAIN_TOP_Y = 195.0f;                // メインの最初の項目の高さ（見出しの帯の下の端は 270。くっつかないように間をあける）
	const float MAIN_STEP_Y = 66.0f;                // メインの項目の間隔（7 項目になったので、78 から詰めた）
	const float MAIN_HEAD_UP = 42.0f;               // 子の一覧の見出しを、最初の項目からどれだけ上に置くか
	const float MAIN_CURSOR_H = 60.0f;              // カーソルの帯の高さ（行の間隔より少し小さく）
	const float MAIN_TIPS_Y = -265.0f;              // 攻略のコツ
	const float TIPS_MARGIN = 80.0f;                // コツの文字を、ウィンドウの左右の端から、これだけ内側に収める
	const float FOOTER_Y = -330.0f;                 // メイン・VOLUME の下の案内
	// このフォントは、指定した高さより上に文字が描かれる。大きさ 1 につき、この量だけ下げて、帯・印の真ん中に合わせる（題字の TITLE_DROP と同じ考え）
	const float TEXT_DROP_PER_SCALE = 12.5f;

	// ---- CONTROLS の並べ方 ----
	const float CTRL_TOP = 300.0f;                  // 最初の行の高さ
	const float CTRL_STEP = 46.0f;                  // 行の間隔
	const float CTRL_LABEL_X = -200.0f;             // 操作名（英語）・説明（日本語）の左の端
	const float CTRL_ICON_GAP = 36.0f;              // ボタンの絵の右の端と、操作名の間（前は絵が左に寄りすぎて、行の対応が分かりにくかった）
	const float CTRL_KEY_TEXT_X = -540.0f;          // ボタンを文字で出すときの左の端
	const float CTRL_ICON_SIZE = 38.0f;             // ボタンの絵の大きさ

	// ---- 作戦の状況の並べ方 ----
	const float STAT_NAME_Y = 240.0f;               // ミッション名
	const float STAT_OBJ_HEAD_Y = 180.0f;           // 目標の見出し
	const float STAT_OBJ_Y = 140.0f;
	const float STAT_FAIL_HEAD_Y = 85.0f;           // 失敗の条件の見出し
	const float STAT_FAIL_Y = 45.0f;
	const float STAT_PROG_HEAD_Y = -15.0f;          // 進み具合の見出し
	const float STAT_LINE_TOP = -60.0f;             // 進み具合の最初の行
	const float STAT_LINE_STEP = 44.0f;             // 進み具合の行の間隔
	const float STAT_LEFT = -560.0f;                // 進み具合の文字の左の端
	const float STAT_BAR_LEFT = 130.0f;             // 倒した割合の棒の左の端
	const float STAT_BAR_W = 420.0f;
	const float STAT_BAR_H = 14.0f;
	const float STAT_TEXT_MAX = 1220.0f;            // 長い文を、この幅に縮める
	const float STAT_HEAD_SCALE = 0.75f;
	const float STAT_TEXT_SCALE = 0.85f;
	const float STAT_FOOTER_Y = -330.0f;
	const Vector4 STAT_GOLD(1.0f, 0.85f, 0.35f, 1.0f);
	const Vector4 STAT_RED(1.0f, 0.45f, 0.4f, 1.0f);
	const Vector4 STAT_CYAN(0.45f, 0.95f, 1.0f, 1.0f);
	const Vector4 STAT_WHITE(1.0f, 1.0f, 1.0f, 1.0f);

	// 秒を「分:秒」の 2 つに分ける
	void SplitTime(float seconds, int& min, int& sec)
	{
		const int s = (std::max)(0, static_cast<int>(seconds));
		min = s / 60;
		sec = s % 60;
	}

	// ボタンの絵の並び（"rt+lt+ls" など）の横幅。ControlGuide::BuildKey の並べ方と同じ計算
	float IconRowWidth(const char* icons, float size)
	{
		int n = 0, sep = 0;
		bool inName = false;
		for (const char* s = icons; s != nullptr && *s != '\0'; s++) {
			if (*s == '+' || *s == '/') { sep++; inName = false; }
			else if (!inName) { n++; inName = true; }
		}
		return n * size + sep * size * 0.55f;
	}
}

const wchar_t* PauseMenu::MainLabel(int row)
{
	switch (row) {
	case ROW_RESUME:   return lang::T(L"BACK TO STAGE", L"戦闘に戻る");
	case ROW_STATUS:   return lang::T(L"MISSION STATUS", L"作戦の状況");
	case ROW_VOLUME:   return lang::T(L"VOLUME", L"音量");
	case ROW_CONTROLS: return lang::T(L"CONTROLS", L"操作方法");
	case ROW_RETRY:    return lang::T(L"RETRY MISSION", L"最初からやり直す");
	default:           return lang::T(L"BACK TO MISSION SELECT", L"作戦選択へ戻る");
	}
}

// 操作一覧の中（子）の行
const wchar_t* PauseMenu::SubLabel(int row)
{
	switch (row) {
	case SUB_VIEW:   return lang::T(L"VIEW CONTROLS", L"操作の一覧を見る");
	case SUB_DAMAGE:
		return GameSettings::Get().showDamageNumbers ? lang::T(L"DAMAGE: ON", L"ダメージ表示：ON") : lang::T(L"DAMAGE: OFF", L"ダメージ表示：OFF");
	case SUB_TAKEOFF:   // 今の戦闘には効かない（もう始まっている）。次の出撃・やり直しから
		return GameSettings::Get().takeoffScene ? lang::T(L"TAKEOFF SCENE: ON (NEXT SORTIE)", L"出撃の演出：ON（次の出撃から）") : lang::T(L"TAKEOFF SCENE: OFF (NEXT SORTIE)", L"出撃の演出：OFF（次の出撃から）");
	default:         return lang::T(L"LANGUAGE / 言語: ENGLISH", L"言語 / LANGUAGE：日本語");   // 両方の言葉を出す（読めない言語になっても、戻し方が分かるように）
	}
}

const wchar_t* PauseMenu::RowLabel(int row) const
{
	if (m_inSub) return (row < SUB_ROWS) ? SubLabel(row) : L"";
	if (row == ROW_RETRY && m_retryConfirm) return lang::T(L"PRESS A AGAIN TO RETRY", L"もう一度 A でやり直す");
	return MainLabel(row);
}

const wchar_t* PauseMenu::VolLabel(int row)
{
	switch (row) {   // VOICE：無線の音声（作業表 No.36。前は AMBIENT）
	case 0:  return lang::T(L"MASTER", L"全体");
	case 1:  return L"BGM";
	case 2:  return lang::T(L"SE", L"効果音");
	default: return lang::T(L"VOICE", L"音声（無線）");
	}
}

// 言語に合わせて、文字を全部書き直す
void PauseMenu::ApplyLanguage()
{
	m_appliedLanguage = GameSettings::Get().language;
	m_title->SetText(lang::T(L"PAUSE", L"一時停止"));
	for (int i = 0; i < MAIN_ROWS; i++) m_mainText[i]->SetText(RowLabel(i));
	m_mainHead->SetText(m_inSub ? lang::T(L"CONTROLS", L"操作方法") : L"");
	for (int i = 0; i < VOL_ROWS; i++) m_volName[i]->SetText(VolLabel(i));
	m_mainFooter->SetText(lang::T(L"UP/DOWN: SELECT   A: OK   B: BACK TO STAGE", L"上下：選ぶ　　A：決定　　B：戦闘に戻る"));
	m_volFooter->SetText(lang::T(L"UP/DOWN: SELECT   LEFT/RIGHT: CHANGE   A/B: BACK", L"上下：選ぶ　　左右：変える　　A / B：戻る"));
	m_mainTip->SetText(tips::Random());   // コツも、いまの言語のものに引き直す
	const bool ja = lang::IsJa();
	for (ui::UIText* t : m_ctrlEn) t->visible = !ja;   // 操作名は、どちらか 1 つの言語だけ（同じ位置に出す）
	for (ui::UIText* t : m_ctrlJa) t->visible = ja;
	RefreshStatus();
}

bool PauseMenu::Start()
{
		SoundManager& sm = SoundManager::Get();

	// ---- 背景：画面全体の薄い暗さと、真ん中のウィンドウ（あとに足したものが手前） ----
	// 全画面を塗りつぶさず、周りに戦闘の画面を残す（止まっていることが分かる）。
	// 大きさと位置は UpdateWindow で毎フレーム決めるので、ここでは 0 で作る
	auto* veil = m_bg.AddScreen({ 0.03f, 0.05f, 0.10f, 0.0f });
	m_bg.FadeTo(veil, VEIL_ALPHA, 0.25f, ui::Ease::OutCubic);
	m_winShadow = m_bg.AddRect(0.0f, 0.0f, 0.0f, 0.0f, { 0.0f, 0.0f, 0.0f, 0.5f });   // 影
	m_winFrame = m_bg.AddRect(0.0f, 0.0f, 0.0f, 0.0f, FRAME_COLOR);                     // 枠（本体より少し大きい四角）
	m_winBody = m_bg.AddRect(0.0f, 0.0f, 0.0f, 0.0f, BODY_COLOR);                       // 本体
	m_winHeader = m_bg.AddRect(0.0f, 0.0f, 0.0f, 0.0f, HEADER_COLOR);                   // 見出しの帯
	m_title = m_bg.AddText(lang::T(L"PAUSE", L"一時停止"), 0.0f, 0.0f, TITLE_SCALE,{ 1.0f, 1.0f, 1.0f, 1.0f });
	m_title->SetShadow(true, 2.0f, { 0.0f, 0.0f, 0.0f, 0.8f });
	// 開いたときは、少し小さい所から広がる
	m_winW = WIN_MAIN_W * WIN_OPEN_RATIO;
	m_winH = WIN_MAIN_H * WIN_OPEN_RATIO;
	UpdateWindow(0.0f);

	// ---- メイン：6 つの選択肢（操作一覧の中の 3 つも、同じ行を使い回す）----
	m_mainCursor = m_main.AddRect(0.0f, 0.0f, 760.0f, MAIN_CURSOR_H, { 0.3f, 0.5f, 0.9f, 0.35f });
	for (int i = 0; i < MAIN_ROWS; i++) {
		m_mainY[i] = MAIN_TOP_Y - i * MAIN_STEP_Y;
		m_mainText[i] = m_main.AddText(L"", 0.0f, m_mainY[i], OTHER_SCALE, { 1.0f, 1.0f, 1.0f, 1.0f });   // 文字は ApplyLanguage で入れる
		m_mainText[i]->maxWidth = 700.0f;   // 長い項目（言語の行など）が、カーソルの帯からはみ出さないように
		m_mainText[i]->SetShadow(true, 2.0f, { 0.0f, 0.0f, 0.0f, 0.8f });   // 題字と同じ影。背景や機体に重なっても読める
	}
	m_mainCursor->pos = { 0.0f, m_mainY[0] };
	// 選んでいる項目の左右に、ひし形の印（ショーウィンドウのように、選んでいる物を際立たせる。作業表 No.40）
	for (int k = 0; k < 2; k++) {
		m_mainMark[k] = m_main.AddRect(k == 0 ? -MARK_X : MARK_X, m_mainY[0], 16.0f, 16.0f, { 1.0f, 0.85f, 0.35f, 1.0f });
		m_mainMark[k]->rotationDeg = 45.0f;
	}
	m_mainFooter = m_main.AddText(L"", 0.0f, FOOTER_Y, 0.8f, { 0.9f, 0.95f, 1.0f, 1.0f });
	m_mainHead = m_main.AddText(L"", 0.0f, MAIN_TOP_Y + MAIN_HEAD_UP, 0.7f, { 1.0f, 0.85f, 0.35f, 1.0f });   // 子の一覧の見出し（操作方法）
	m_mainTip = m_main.AddText(L"", 0.0f, MAIN_TIPS_Y, 0.75f, { 1.0f, 0.85f, 0.35f, 1.0f });   // 攻略のコツを 1 つ（作業表 No.13。開くたびに変わる）
	m_mainTip->maxWidth = WIN_MAIN_W - TIPS_MARGIN * 2.0f;   // 長いコツでも、ウィンドウの端に付かないよう縮める（前は左右 40 ずつで、端いっぱいだった）

	// ---- VOLUME：4 つの音量 ----
	m_volCursor = m_vol.AddRect(0.0f, 0.0f, WIN_VOL_W - VOL_CURSOR_MARGIN * 2.0f, 100.0f,{ 0.3f, 0.5f, 0.9f, 0.35f });
	m_volValue[0] = &sm.MasterVolume();
	m_volValue[1] = &sm.CategoryVolume(snd::Category::Bgm);
	m_volValue[2] = &sm.CategoryVolume(snd::Category::Se);
	m_volValue[3] = &sm.CategoryVolume(snd::Category::Voice);
	for (int i = 0; i < VOL_ROWS; i++) {
		m_volY[i] = 190.0f - i * 120.0f;
		m_volName[i] = m_vol.AddText(L"", -600.0f, m_volY[i], 1.2f, { 1.0f, 1.0f, 1.0f, 1.0f });   // 文字は ApplyLanguage で入れる
		m_volName[i]->SetPivot(0.0f, 0.5f);
		m_volBack[i] = m_vol.AddRect(BAR_LEFT + BAR_W * 0.5f, m_volY[i], BAR_W, BAR_H, { 0.15f, 0.18f, 0.25f, 0.9f });
		m_volFill[i] = m_vol.AddRect(BAR_LEFT, m_volY[i], 0.0f, BAR_H, { 0.85f, 0.92f, 1.0f, 1.0f });
		m_volNumber[i] = m_vol.AddText(L"0", 520.0f, m_volY[i] - 1.2f * TEXT_DROP_PER_SCALE, 1.2f, { 1.0f, 1.0f, 1.0f, 1.0f });   // 棒の真ん中の高さに合わせる
		m_volNumber[i]->SetPivot(0.0f, 0.5f);
	}
	m_volCursor->pos = { 0.0f, m_volY[0] };   // ウィンドウの真ん中（左右の余白を同じにする）
	m_volFooter = m_vol.AddText(L"", 0.0f, FOOTER_Y, 0.8f, { 0.9f, 0.95f, 1.0f, 1.0f });

	// ---- CONTROLS：全部の操作の一覧。戦闘中にも出している基本の操作は、明るい色にする ----
	// 並べ方：ボタンの絵は右にそろえて、操作名のすぐ左に置く（行の対応が分かりやすい）。
	// 操作名は、日本語のときは日本語の説明だけ、英語のときは英語だけを、同じ位置に出す
	const int rows = ControlGuide::RowCount();
	// （前はここに一覧の暗い四角を置いていたが、ウィンドウの本体と重なって二重に暗くなるので置かない）
	for (int i = 0; i < rows; i++) {
		const ControlGuide::Row& r = ControlGuide::GetRow(i);
		const float y = CTRL_TOP - CTRL_STEP * i;
		const Vector4 keyColor = r.basic ? Vector4(1.0f, 1.0f, 1.0f, 1.0f) : Vector4(0.7f, 0.75f, 0.8f, 1.0f);
		const Vector4 actColor = r.basic ? Vector4(0.55f, 1.0f, 0.65f, 1.0f) : Vector4(0.5f, 0.75f, 0.55f, 1.0f);
		const float iconLeft = CTRL_LABEL_X - CTRL_ICON_GAP - IconRowWidth(r.icons, CTRL_ICON_SIZE);
		ui::UIText* k = ControlGuide::BuildKey(m_ctrl, r, iconLeft, y, CTRL_ICON_SIZE, 0.9f, keyColor, m_ctrlKeyIcons);   // ボタン：絵と文字（X で切り替え。作業表 No.39）
		k->pos = { CTRL_KEY_TEXT_X, y - 0.9f * TEXT_DROP_PER_SCALE };   // 文字で出すときは、左にそろえる（名前の長さがまちまちなため）
		k->maxWidth = (CTRL_LABEL_X - CTRL_ICON_GAP) - CTRL_KEY_TEXT_X;   // 操作名の列に重ならない幅まで
		m_ctrlKeyTexts.push_back(k);
		ui::UIText* a = m_ctrl.AddText(r.action, CTRL_LABEL_X, y - 0.85f * TEXT_DROP_PER_SCALE, 0.85f, actColor);
		ui::UIText* j = m_ctrl.AddText(r.jp, CTRL_LABEL_X, y - 0.85f * TEXT_DROP_PER_SCALE, 0.85f, actColor);   // 日本語の説明（作業表 No.12）
		a->maxWidth = j->maxWidth = 760.0f;   // 枠の右の端（580）まで
		a->SetPivot(0.0f, 0.5f);
		j->SetPivot(0.0f, 0.5f);
		m_ctrlEn.push_back(a);
		m_ctrlJa.push_back(j);
	}
	m_ctrlFooter = m_ctrl.AddText(L"", 0.0f, -410.0f, 0.8f, { 0.9f, 0.95f, 1.0f, 1.0f });

	// ---- 作戦の状況：ミッション名・目標・失敗の条件・進み具合（文字は RefreshStatus で入れる） ----
	auto centerText = [&](float y, float scale, const Vector4& color) {
		ui::UIText* t = m_stat.AddText(L"", 0.0f, y - scale * TEXT_DROP_PER_SCALE, scale, color);
		t->maxWidth = STAT_TEXT_MAX;
		return t;
	};
	auto leftText = [&](float y, float scale, const Vector4& color) {
		ui::UIText* t = m_stat.AddText(L"", STAT_LEFT, y - scale * TEXT_DROP_PER_SCALE, scale, color);
		t->SetPivot(0.0f, 0.5f);
		return t;
	};
	m_statName = centerText(STAT_NAME_Y, 1.1f, STAT_WHITE);
	m_statName->SetShadow(true, 2.0f, { 0.0f, 0.0f, 0.0f, 0.8f });
	m_statObjHead = centerText(STAT_OBJ_HEAD_Y, STAT_HEAD_SCALE, STAT_GOLD);
	m_statObj = centerText(STAT_OBJ_Y, STAT_TEXT_SCALE, STAT_WHITE);
	m_statFailHead = centerText(STAT_FAIL_HEAD_Y, STAT_HEAD_SCALE, STAT_RED);
	m_statFail = centerText(STAT_FAIL_Y, STAT_TEXT_SCALE, STAT_WHITE);
	m_statProgHead = centerText(STAT_PROG_HEAD_Y, STAT_HEAD_SCALE, STAT_CYAN);
	m_statPlanes = leftText(STAT_LINE_TOP, STAT_TEXT_SCALE, STAT_WHITE);
	m_statShips = leftText(STAT_LINE_TOP - STAT_LINE_STEP, STAT_TEXT_SCALE, STAT_WHITE);
	m_statTime = leftText(STAT_LINE_TOP - STAT_LINE_STEP * 2.0f, STAT_TEXT_SCALE, STAT_WHITE);
	m_statArea = leftText(STAT_LINE_TOP - STAT_LINE_STEP * 3.0f, STAT_TEXT_SCALE, STAT_WHITE);
	// 倒した割合の棒（敵機と船を合わせて。撃墜の行の右）
	m_stat.AddRect(STAT_BAR_LEFT + STAT_BAR_W * 0.5f, STAT_LINE_TOP, STAT_BAR_W, STAT_BAR_H, { 0.15f, 0.18f, 0.25f, 0.9f });
	m_statBarFill = m_stat.AddRect(STAT_BAR_LEFT, STAT_LINE_TOP, 0.0f, STAT_BAR_H, STAT_CYAN);
	m_statFooter = centerText(STAT_FOOTER_Y, 0.8f, { 0.9f, 0.95f, 1.0f, 1.0f });	ApplyLanguage();
	return true;
}

void PauseMenu::Update()
{
	const float dt = g_gameTime->GetFrameDeltaTime();
	m_time += dt;
	m_inputLock -= dt;
	m_nav.Update(dt);
	if (m_inputLock > 0.0f) m_nav.Reset();   // 開いた直後・画面を切り替えた直後は、押しっぱなしで動かない
	SoundManager& sm = SoundManager::Get();

	if (m_inputLock <= 0.0f && m_result == Result::None) {
		if (m_mode == Mode::Main)        UpdateMain(sm);
		else if (m_mode == Mode::Volume) UpdateVolume(sm);
		else if (m_mode == Mode::Status) UpdateStatus(sm);
		else                             UpdateControls(sm);
	}

	// ---- 見た目を、いまの選択・音量に合わせる ----
	if (m_appliedLanguage != GameSettings::Get().language) ApplyLanguage();   // 言語を切り替えた：その場で全部書き直す
	if (m_mode == Mode::Main) {
		m_main.MoveTo(m_mainCursor, 0.0f, m_mainY[m_mainSel], 0.12f, ui::Ease::OutCubic);
		for (int k = 0; k < 2; k++) m_main.MoveTo(m_mainMark[k], k == 0 ? -MARK_X : MARK_X, m_mainY[m_mainSel], 0.12f, ui::Ease::OutCubic);
		m_mainCursor->color.w = 0.35f + 0.1f * std::sin(m_time * 5.0f);
		for (int i = 0; i < MAIN_ROWS; i++) m_mainText[i]->SetText(RowLabel(i));   // ON・OFF と、やり直しの確かめの文字を、いまの状態に
		m_mainHead->SetText(m_inSub ? lang::T(L"CONTROLS", L"操作方法") : L"");
		m_mainFooter->SetText(m_inSub
			? lang::T(L"UP/DOWN: SELECT   A: OK   B: BACK", L"上下：選ぶ　　A：決定　　B：戻る")
			: lang::T(L"UP/DOWN: SELECT   A: OK   B: BACK TO STAGE", L"上下：選ぶ　　A：決定　　B：戦闘に戻る"));
		for (int i = 0; i < MAIN_ROWS; i++) {
			const float c = (i == m_mainSel) ? 1.0f : 0.6f;     // 選んでいない項目は、少し暗く
			m_mainText[i]->color.x = m_mainText[i]->color.y = m_mainText[i]->color.z = c;
			// 選んでいる項目は大きく、ほかは小さく（なめらかに変える）
			const float want = (i == m_mainSel) ? SEL_SCALE : OTHER_SCALE;
			m_mainText[i]->scale += (want - m_mainText[i]->scale) * (std::min)(1.0f, SCALE_FOLLOW * dt);
			// 大きさに合わせて下げて、文字の真ん中を、カーソルの帯・ひし形の印の高さにそろえる
			m_mainText[i]->pos.y = m_mainY[i] - m_mainText[i]->scale * TEXT_DROP_PER_SCALE;
		}
	}
	else if (m_mode == Mode::Controls) {
		const GameSettings& gs = GameSettings::Get();
		wchar_t footer[160];
		if (lang::IsJa()) {
			swprintf_s(footer, L"A：戦闘中の操作説明を%ls　　X：ボタンを%lsで出す　　B：戻る",
				gs.showControlGuide ? L"消す" : L"出す",
				gs.showButtonIcons ? L"文字" : L"絵");
		}
		else {
			swprintf_s(footer, L"A: IN-FLIGHT GUIDE %ls   X: %ls   B: BACK",
				gs.showControlGuide ? L"ON -> OFF" : L"OFF -> ON",
				gs.showButtonIcons ? L"ICONS -> TEXT" : L"TEXT -> ICONS");
		}
		m_ctrlFooter->SetText(footer);
		for (ui::UIElement* e : m_ctrlKeyIcons) e->visible = gs.showButtonIcons;    // ボタンの絵
		for (ui::UIElement* e : m_ctrlKeyTexts) e->visible = !gs.showButtonIcons;   // 文字だけ
	}
	else {
		m_vol.MoveTo(m_volCursor, 0.0f, m_volY[m_volSel], 0.12f, ui::Ease::OutCubic);
		m_volCursor->color.w = 0.35f + 0.1f * std::sin(m_time * 5.0f);
		for (int i = 0; i < VOL_ROWS; i++) {
			const float v = *m_volValue[i];
			m_volFill[i]->w = BAR_W * v;
			m_volFill[i]->pos.x = BAR_LEFT + BAR_W * v * 0.5f;
			wchar_t buf[8];
			swprintf_s(buf, L"%d", static_cast<int>(v * 100.0f + 0.5f));
			m_volNumber[i]->SetText(buf);
			const float c = (i == m_volSel) ? 1.0f : 0.6f;
			m_volName[i]->color.x = m_volName[i]->color.y = m_volName[i]->color.z = c;
			m_volNumber[i]->color.x = m_volNumber[i]->color.y = m_volNumber[i]->color.z = c;
			const float want = (i == m_volSel) ? 1.35f : 1.05f;   // 選んでいる項目の名前を大きく
			m_volName[i]->scale += (want - m_volName[i]->scale) * (std::min)(1.0f, SCALE_FOLLOW * dt);
			m_volName[i]->pos.y = m_volY[i] - m_volName[i]->scale * TEXT_DROP_PER_SCALE;   // 棒の高さにそろえる
		}
	}

	UpdateWindow(dt);
	m_bg.Update(dt);
	m_bg.Draw();
	ui::UIManager& active = (m_mode == Mode::Main) ? m_main : (m_mode == Mode::Volume ? m_vol : (m_mode == Mode::Status ? m_stat : m_ctrl));
	active.Update(dt);
	active.Draw();
}

// ウィンドウの大きさを、いまの画面に合わせた大きさへなめらかに近づけて、枠・影・本体・見出し・題字を置き直す。
// 画面を切り替えると、ウィンドウが伸び縮みする（dt = 0 なら、近づけずに置き直すだけ）
void PauseMenu::UpdateWindow(float dt)
{
	float wantW = WIN_MAIN_W, wantH = WIN_MAIN_H;
	if (m_mode == Mode::Volume)        { wantW = WIN_VOL_W;  wantH = WIN_VOL_H; }
	else if (m_mode == Mode::Controls) { wantW = WIN_CTRL_W; wantH = WIN_CTRL_H; }
	else if (m_mode == Mode::Status)   { wantW = WIN_STAT_W; wantH = WIN_STAT_H; }
	const float t = (std::min)(1.0f, WIN_FOLLOW * dt);
	m_winW += (wantW - m_winW) * t;
	m_winH += (wantH - m_winH) * t;

	const float top = m_winH * 0.5f;   // ウィンドウは画面の真ん中に置くので、上の端は高さの半分
	m_winShadow->pos = { SHADOW_OFFSET, -SHADOW_OFFSET };
	m_winShadow->w = m_winW + FRAME * 2.0f;
	m_winShadow->h = m_winH + FRAME * 2.0f;
	m_winFrame->pos = { 0.0f, 0.0f };
	m_winFrame->w = m_winW + FRAME * 2.0f;
	m_winFrame->h = m_winH + FRAME * 2.0f;
	m_winBody->pos = { 0.0f, 0.0f };
	m_winBody->w = m_winW;
	m_winBody->h = m_winH;
	m_winHeader->pos = { 0.0f, top - HEADER_H * 0.5f };
	m_winHeader->w = m_winW;
	m_winHeader->h = HEADER_H;
	m_title->pos = { 0.0f, top - HEADER_H * 0.5f - TITLE_DROP };
}

void PauseMenu::UpdateMain(SoundManager& sm)
{
	// 親の一覧と、操作一覧の中（子の一覧）で、同じ行を使い回す
	const int rows = m_inSub ? SUB_ROWS : MAIN_ROWS;
	if (m_nav.Fired(MenuRepeat::Down)) { m_mainSel = (m_mainSel + 1) % rows; m_retryConfirm = false; sm.PlaySE(snd::Id::SeCursor); }
	if (m_nav.Fired(MenuRepeat::Up))   { m_mainSel = (m_mainSel + rows - 1) % rows; m_retryConfirm = false; sm.PlaySE(snd::Id::SeCursor); }
	if (g_pad[0]->IsTrigger(enButtonB)) {
		sm.PlaySE(snd::Id::SeDecide);
		if (m_inSub) { m_inSub = false; m_mainSel = ROW_CONTROLS; return; }   // 子の一覧 → 親へ（カーソルは操作一覧の上）
		m_result = Result::Resume;
		return;
	}
	if (!g_pad[0]->IsTrigger(enButtonA)) return;
	sm.PlaySE(snd::Id::SeDecide);
	GameSettings& gs = GameSettings::Get();
	if (m_inSub) {
		if (m_mainSel == SUB_VIEW) { m_mode = Mode::Controls; m_inputLock = 0.15f; }   // 全部の操作の一覧へ（B で子の一覧に戻る）
		else if (m_mainSel == SUB_DAMAGE) {           // ダメージの数字を、出す・出さないに切り替えて、保存する
			gs.showDamageNumbers = !gs.showDamageNumbers;
			gs.Save();
		}
		else if (m_mainSel == SUB_TAKEOFF) {          // 出撃の演出を ON・OFF にして、保存する
			gs.takeoffScene = !gs.takeoffScene;
			gs.Save();
		}
		else {                                        // 日本語 ⇔ 英語。保存して、次の起動でも使う
			gs.language = (gs.language == GameSettings::LANGUAGE_JA) ? GameSettings::LANGUAGE_EN : GameSettings::LANGUAGE_JA;
			gs.Save();
		}
		return;
	}
	if (m_mainSel == ROW_RESUME)        m_result = Result::Resume;
	else if (m_mainSel == ROW_HOME)     m_result = Result::Home;
	else if (m_mainSel == ROW_CONTROLS) { m_inSub = true; m_mainSel = 0; }   // 子の一覧に入れ替える
	else if (m_mainSel == ROW_STATUS)   { m_mode = Mode::Status; m_inputLock = 0.15f; RefreshStatus(); }   // 作戦の状況へ
	else if (m_mainSel == ROW_RETRY) {
		if (m_retryConfirm) m_result = Result::Retry;   // 2 回目の A で、やり直す（押し間違いで、戦闘を捨てないように）
		else m_retryConfirm = true;
	}
	else { m_mode = Mode::Volume; m_volSel = 0; m_inputLock = 0.15f; }
}
// 操作の一覧：A で戦闘中の案内を出す・出さないに切り替えて保存、B でメインへ戻る
void PauseMenu::UpdateControls(SoundManager& sm)
{
	if (g_pad[0]->IsTrigger(enButtonA)) {
		GameSettings& gs = GameSettings::Get();
		gs.showControlGuide = !gs.showControlGuide;
		gs.Save();
		sm.PlaySE(snd::Id::SeDecide);
	}
	if (g_pad[0]->IsTrigger(enButtonX)) {   // ボタンを、絵で出す ⇔ 文字だけ（戦闘中の案内も同じ）
		GameSettings& gs = GameSettings::Get();
		gs.showButtonIcons = !gs.showButtonIcons;
		gs.Save();
		sm.PlaySE(snd::Id::SeDecide);
	}
	if (g_pad[0]->IsTrigger(enButtonB)) {
		sm.PlaySE(snd::Id::SeDecide);
		m_mode = Mode::Main;
		m_inputLock = 0.15f;
	}
}

void PauseMenu::UpdateVolume(SoundManager& sm)
{
	if (m_nav.Fired(MenuRepeat::Down)) { m_volSel = (m_volSel + 1) % VOL_ROWS; sm.PlaySE(snd::Id::SeCursor); }
	if (m_nav.Fired(MenuRepeat::Up))   { m_volSel = (m_volSel + VOL_ROWS - 1) % VOL_ROWS; sm.PlaySE(snd::Id::SeCursor); }

	// 音量を変える（最初の 1 回のあと、少し待ってから連続。十字キー・左スティックどちらでも）
	float dir = 0.0f;
	if (m_nav.Fired(MenuRepeat::Right)) dir = 1.0f;
	if (m_nav.Fired(MenuRepeat::Left))  dir = -1.0f;
	if (dir != 0.0f) {
		float& v = *m_volValue[m_volSel];
		v = (std::min)(1.0f, (std::max)(0.0f, v + dir * STEP));
		sm.PlaySE(snd::Id::SeCursor);       // 効果音の大きさは、この音で聞き比べられる
	}

	// メインへ戻る（音量は保存して、次の起動でも使う）
	if (g_pad[0]->IsTrigger(enButtonA) || g_pad[0]->IsTrigger(enButtonB)) {
		sm.SaveSettings();
		sm.PlaySE(snd::Id::SeDecide);
		m_mode = Mode::Main;
		m_inputLock = 0.15f;
	}
}

// 作戦の状況：A / B でメインへ戻る
void PauseMenu::UpdateStatus(SoundManager& sm)
{
	if (g_pad[0]->IsTrigger(enButtonA) || g_pad[0]->IsTrigger(enButtonB)) {
		sm.PlaySE(snd::Id::SeDecide);
		m_mode = Mode::Main;
		m_inputLock = 0.15f;
	}
}

// 作戦の状況の文字を、いまの数と言語で書き直す（開いたとき・言語を切り替えたとき）
void PauseMenu::RefreshStatus()
{
	if (!m_statName) return;   // まだ作っていない
	Sortie sortie;
	if (GameLoop* loop = GameLoop::Find()) sortie = loop->GetSortie();
	const MissionContent& content = missions::Content(sortie);
	const MissionStatus& s = m_status;
	wchar_t buf[160];

	m_statName->SetText(content.name);
	m_statObjHead->SetText(lang::T(L"OBJECTIVE", L"目標"));
	m_statObj->SetText(missions::ObjectiveText(sortie).c_str());
	m_statFailHead->SetText(lang::T(L"MISSION FAILED IF", L"失敗の条件"));
	m_statFail->SetText(missions::FailText(sortie).c_str());
	m_statProgHead->SetText(lang::T(L"PROGRESS", L"進み具合"));

	// 撃墜した敵機と、倒した割合の棒（敵機と船を合わせる）
	const int planesDown = s.planesTotal - s.planesLeft;
	swprintf_s(buf, lang::T(L"AIRCRAFT DOWN :  %d / %d   (%d LEFT)", L"撃墜した敵機：%d / %d 機（残り %d 機）"), planesDown, s.planesTotal, s.planesLeft);
	m_statPlanes->SetText(buf);
	const int total = s.planesTotal + s.shipsTotal;
	const float ratio = (total > 0) ? static_cast<float>(planesDown + s.shipsTotal - s.shipsLeft) / static_cast<float>(total) : 0.0f;
	m_statBarFill->w = STAT_BAR_W * ratio;
	m_statBarFill->pos.x = STAT_BAR_LEFT + STAT_BAR_W * ratio * 0.5f;

	// 沈めた船（船のいるミッションだけ）
	m_statShips->visible = (s.shipsTotal > 0);
	swprintf_s(buf, lang::T(L"SHIPS SUNK :  %d / %d   (%d LEFT)", L"沈めた船：%d / %d 隻（残り %d 隻）"), s.shipsTotal - s.shipsLeft, s.shipsTotal, s.shipsLeft);
	m_statShips->SetText(buf);

	// 時間（制限時間があれば、残りも）
	int em = 0, es = 0;
	SplitTime(s.elapsed, em, es);
	if (s.timeLimit > 0.0f) {
		int rm = 0, rs = 0;
		SplitTime(s.timeLimit - s.elapsed, rm, rs);
		swprintf_s(buf, lang::T(L"TIME :  %d:%02d   (%d:%02d LEFT)", L"経過時間：%d:%02d（残り %d:%02d）"), em, es, rm, rs);
	}
	else {
		swprintf_s(buf, lang::T(L"TIME :  %d:%02d", L"経過時間：%d:%02d"), em, es);
	}
	m_statTime->SetText(buf);

	// 作戦空域の中か外か
	m_statArea->SetText(s.outside ? lang::T(L"OUTSIDE THE MISSION AREA - RETURN NOW", L"作戦空域の外：すぐに戻れ") : lang::T(L"INSIDE THE MISSION AREA", L"作戦空域の中"));
	m_statArea->color = s.outside ? STAT_RED : STAT_WHITE;

	m_statFooter->SetText(lang::T(L"A / B: BACK", L"A / B：戻る"));
}