#include "stdafx.h"
#include "MissionSelectUI.h"
#include <cmath>
#include <cwchar>
#include "../../TimeText.h"
#include "../../../Mission/ClearRecords.h"
#include "../../Lang.h"

using ui::Ease;
using ui::SetLabel;
using ui::AddLabel;

namespace {
	const float TAB_X[3] = { -680.0f, -400.0f, -120.0f };   // 固定・ランダム・チュートリアル
	const float TAB_LINE_W = 240.0f;
	const float ROW_X = -780.0f;         // 一覧の文字の左端
	const float ROW_SCALE = 0.9f;
	const float INFO_SCALE = 0.9f;
	// 文字の幅の上限（枠からはみ出さないように。作業表 No.28）
	const float MARK_X = -818.0f;           // 選んでいる行の、ひし形の印の位置（カーソルの帯の左端の外）
	const float LIST_TEXT_MAX = 790.0f;     // 左の一覧（枠 -840〜40、文字は -780 から）
	const float DETAIL_TEXT_MAX = 720.0f;   // 右の詳細の、中央にそろえる文字（枠 70〜830）
	const float INFO_TEXT_MAX = 700.0f;     // 右の詳細の、左にそろえる文字（110 から）
	// 難易度と出撃の演出は、詳細の枠のいちばん下の行に、左右にならべる（枠の中に、もう 1 行入る場所が無いため）
	const float SETTING_Y = -265.0f;
	const float TAKEOFF_X = 470.0f;
	const float SETTING_TEXT_MAX = 340.0f;

	void SetBrightness(ui::UIText* text, float c)
	{
		text->color.x = text->color.y = text->color.z = c;
	}
}

void MissionSelectUI::OnBuild()
{
	m_ui.AddScreen({ 0.02f, 0.04f, 0.10f, 0.15f });   // 後ろのステージの空撮が見えるように、ごく薄く
	m_backFade = m_ui.AddScreen({ 0.0f, 0.0f, 0.0f, 0.0f });   // ステージを入れ替えるときの黒い幕（ふだんは透明）
	m_ui.AddRect(-400.0f, -20.0f, 880.0f, 800.0f, { 0.0f, 0.0f, 0.0f, 0.5f });   // 左の一覧の後ろ（文字を読みやすく）
	auto* title = AddLabel(m_ui, lang::T(L"MISSION SELECT", L"作戦選択"), 0.0f, 454.0f, 1.8f, { 1.0f, 1.0f, 1.0f, 1.0f }, true);
	title->SetShadow(true, 2.0f, { 0.0f, 0.0f, 0.0f, 0.8f });

	// 種類の見出し（左右で切り替え）
	for (int i = 0; i < TABS; i++) {
		m_tab[i] = AddLabel(m_ui, missions::CategoryName(static_cast<MissionCategory>(i)), TAB_X[i], 324.0f, 1.0f, { 1.0f, 1.0f, 1.0f, 1.0f }, true);
	}
	m_tabLine = m_ui.AddRect(TAB_X[0], 324.0f - 28.0f, TAB_LINE_W, 4.0f, { 0.6f, 0.8f, 1.0f, 1.0f });

	// 一覧
	m_cursor = m_ui.AddRect(-400.0f, RowY(0), 800.0f, 84.0f, { 0.3f, 0.5f, 0.9f, 0.35f });
	m_mark = m_ui.AddRect(MARK_X, RowY(0), 16.0f, 16.0f, { 1.0f, 0.85f, 0.35f, 1.0f });   // 選んでいる行の左の、ひし形の印（作業表 No.40）
	m_mark->rotationDeg = 45.0f;
	for (int i = 0; i < ROWS; i++) {
		m_row[i] = AddLabel(m_ui, L"", ROW_X, RowY(i), ROW_SCALE, { 1.0f, 1.0f, 1.0f, 1.0f }, false);
		m_row[i]->maxWidth = LIST_TEXT_MAX;   // 左の枠（幅 880）からはみ出さないように
	}
	m_count = AddLabel(m_ui, L"", -400.0f, -380.0f, 0.8f, { 0.85f, 0.92f, 1.0f, 1.0f }, true);

	// 右：選んでいるミッションの詳しい内容
	m_ui.AddRect(450.0f, 30.0f, 760.0f, 620.0f, { 0.0f, 0.0f, 0.0f, 0.5f });
	m_name = AddLabel(m_ui, L"", 450.0f, 270.0f, 1.5f, { 1.0f, 1.0f, 1.0f, 1.0f }, true);
	m_name->SetShadow(true, 2.0f, { 0.0f, 0.0f, 0.0f, 0.8f });
	m_brief = AddLabel(m_ui, L"", 450.0f, 200.0f, 0.8f, { 0.85f, 0.92f, 1.0f, 1.0f }, true);
	m_briefJp = AddLabel(m_ui, L"", 450.0f, 160.0f, BRIEF_JP_SCALE, { 0.85f, 0.92f, 1.0f, 0.9f }, true);   // 日本語の短い説明（作業表 No.12）
	for (int i = 0; i < INFO_ROWS; i++) {
		m_info[i] = AddLabel(m_ui, L"", 110.0f, 110.0f - i * 80.0f, INFO_SCALE, { 1.0f, 1.0f, 1.0f, 1.0f }, false);
		m_info[i]->maxWidth = INFO_TEXT_MAX;
	}
	// 右の枠（幅 760）の中に収める（長い名前・説明は、小さくして描く）
	for (ui::UIText* t : { m_name, m_brief, m_briefJp }) t->maxWidth = DETAIL_TEXT_MAX;

	// 難易度（右の詳細の下。X で切り替え）
	m_difficulty = AddLabel(m_ui, L"", 110.0f, -265.0f, INFO_SCALE, { 1.0f, 1.0f, 1.0f, 1.0f }, false);
	m_difficulty->maxWidth = SETTING_TEXT_MAX;
	m_takeoff = AddLabel(m_ui, L"", TAKEOFF_X, SETTING_Y, INFO_SCALE, { 1.0f, 1.0f, 1.0f, 1.0f }, false);
	m_takeoff->maxWidth = SETTING_TEXT_MAX;

	AddLabel(m_ui, lang::T(L"LEFT/RIGHT: TYPE   UP/DOWN: MISSION   X: DIFFICULTY   Y: TAKEOFF SCENE   A: SORTIE   B: TITLE", L"左右：種類　　上下：作戦　　X：難易度　　Y：出撃の演出　　A：出撃　　B：タイトル"), 0.0f, -454.0f, 0.8f, { 0.9f, 0.95f, 1.0f, 1.0f }, true)->maxWidth = 1800.0f;
}

void MissionSelectUI::OnUpdate(float dt)
{
	m_time += dt;
	m_cursor->color.w = 0.35f + 0.1f * std::sin(m_time * 5.0f);   // カーソルを、ゆっくり脈打たせる
}

void MissionSelectUI::ShowDifficulty(bool easy)
{
	if (m_difficulty == nullptr) return;
	// 今の難易度だけを出す。どちらも同じ文字数・同じ位置・同じ大きさなので、字と色だけがパッと切り替わる
	SetLabel(m_difficulty, easy ? lang::T(L"DIFFICULTY : EASY", L"難易度：易しい") : lang::T(L"DIFFICULTY : HARD", L"難易度：難しい"), 110.0f, -265.0f, INFO_SCALE, false);
	m_difficulty->color = easy ? Vector4(0.55f, 1.0f, 0.65f, 1.0f) : Vector4(1.0f, 0.65f, 0.25f, 1.0f);
}

void MissionSelectUI::ShowTakeoff(bool on)
{
	if (m_takeoff == nullptr) return;
	SetLabel(m_takeoff, on ? lang::T(L"TAKEOFF SCENE : ON", L"出撃の演出：ON") : lang::T(L"TAKEOFF SCENE : OFF", L"出撃の演出：OFF"), TAKEOFF_X, SETTING_Y, INFO_SCALE, false);
	m_takeoff->color = on ? Vector4(0.55f, 0.85f, 1.0f, 1.0f) : Vector4(0.7f, 0.7f, 0.7f, 1.0f);
}

void MissionSelectUI::ShowBrief(const wchar_t* en, const wchar_t* ja)
{
	SetLabel(m_brief, lang::T(en, ja), 450.0f, 200.0f, 0.8f, true);
	SetLabel(m_briefJp, L"", 450.0f, 160.0f, BRIEF_JP_SCALE, true);
}

void MissionSelectUI::Refresh(MissionCategory category, int top, int selected)
{
	const int cat = static_cast<int>(category);
	const int count = missions::Count(category);

	for (int i = 0; i < TABS; i++) {
		SetBrightness(m_tab[i], i == cat ? 1.0f : 0.5f);
		m_ui.ScaleTo(m_tab[i], i == cat ? 1.2f : 0.9f, 0.15f, Ease::OutCubic);   // 選んでいる種類を大きく
	}
	m_ui.MoveTo(m_tabLine, TAB_X[cat], m_tabLine->pos.y, 0.15f, Ease::OutCubic);

	for (int i = 0; i < ROWS; i++) {
		const int n = top + i;
		if (n >= count) { SetLabel(m_row[i], L"", ROW_X, RowY(i), ROW_SCALE, false); continue; }
		const Mission m = missions::Get(category, n);
		const wchar_t* name = missions::IsContentRandom(category) ? L"???" : missions::Name(missions::Content(m));   // ランダムは、出撃まで内容が分からない
		wchar_t buf[96];
		swprintf_s(buf, L"%02d  %ls  /  %ls", n + 1, name, missions::TerrainName(m.terrain));
		SetLabel(m_row[i], buf, ROW_X, RowY(i), n == selected ? ROW_SCALE * 1.12f : ROW_SCALE * 0.92f, false);   // 選んでいる行を大きく、ほかを小さく（作業表 No.40）
		SetBrightness(m_row[i], n == selected ? 1.0f : 0.55f);
	}
	m_ui.MoveTo(m_cursor, -400.0f, RowY(selected - top), 0.12f, Ease::OutCubic);
	m_ui.MoveTo(m_mark, MARK_X, RowY(selected - top), 0.12f, Ease::OutCubic);

	wchar_t buf[96];
	swprintf_s(buf, L"%d / %d", selected + 1, count);
	SetLabel(m_count, buf, -400.0f, -380.0f, 0.8f, true);

	// 右の詳細
	const Mission mission = missions::Get(category, selected);
	swprintf_s(buf, lang::T(L"TERRAIN : %ls", L"地形：%ls"), missions::TerrainName(mission.terrain));
	SetLabel(m_info[0], buf, 110.0f, 110.0f, INFO_SCALE, false);
	if (missions::IsTutorial(category)) {
		SetLabel(m_name, missions::Name(missions::Content(mission)), 450.0f, 270.0f, 1.5f, true);
		ShowBrief(L"TRY EVERY CONTROL ONCE, THEN FIGHT", missions::Content(mission).briefJp);
		SetLabel(m_info[1], lang::T(L"ENEMY : 1  (TRAINEE / NO ATTACK)", L"敵：1 機（練習相手・攻撃しない）"), 110.0f, 30.0f, INFO_SCALE, false);
		SetLabel(m_info[2], lang::T(L"ALLY : 0", L"味方：0 機"), 110.0f, -50.0f, INFO_SCALE, false);
	}
	else if (missions::IsContentRandom(category)) {
		// 内容は出撃のときに決まるので、敵・味方は「?」
		SetLabel(m_name, lang::T(L"RANDOM MISSION", L"遭遇戦"), 450.0f, 270.0f, 1.5f, true);
		ShowBrief(L"ENEMIES CHANGE EVERY SORTIE", L"出撃するたびに、敵の数・強さと味方が変わる");
		SetLabel(m_info[1], lang::T(L"ENEMY : ?", L"敵：?"), 110.0f, 30.0f, INFO_SCALE, false);
		SetLabel(m_info[2], lang::T(L"ALLY : ?", L"味方：?"), 110.0f, -50.0f, INFO_SCALE, false);
	}
	else {
		const MissionContent& c = missions::Content(mission);
		SetLabel(m_name, missions::Name(c), 450.0f, 270.0f, 1.5f, true);
		ShowBrief(c.brief, c.briefJp ? c.briefJp : c.brief);
		if (c.shipCount > 0) swprintf_s(buf, lang::T(L"ENEMY : %d + %d SHIPS  (%ls)", L"敵：%d 機 + 船 %d 隻（%ls）"), c.enemyCount, c.shipCount, missions::LevelName(c.enemyLevel));
		else                 swprintf_s(buf, lang::T(L"ENEMY : %d  (%ls)", L"敵：%d 機（%ls）"), c.enemyCount, missions::LevelName(c.enemyLevel));
		SetLabel(m_info[1], buf, 110.0f, 30.0f, INFO_SCALE, false);
		swprintf_s(buf, lang::T(L"ALLY : %d  (%ls)", L"味方：%d 機（%ls）"), c.allyCount, c.allyCount > 0 ? missions::LevelName(c.allyLevel) : L"-");
		SetLabel(m_info[2], buf, 110.0f, -50.0f, INFO_SCALE, false);
	}
	// 目的と制限時間（作業表 No.17。ランダムでも、地形ごとの行の内容の制限時間はどれも同じ表から決まるので、出撃まで「?」）
	const float limit = (missions::IsContentRandom(category) || missions::IsTutorial(category)) ? 0.0f : missions::Content(mission).timeLimit;
	if (limit > 0.0f) {
		swprintf_s(buf, lang::T(L"GOAL : DESTROY ALL IN %d:%02d", L"目標：%d:%02d 以内に全部倒す"), static_cast<int>(limit) / 60, static_cast<int>(limit) % 60);
		SetLabel(m_info[3], buf, 110.0f, -130.0f, INFO_SCALE, false);
	}
	else if (missions::IsContentRandom(category)) {
		SetLabel(m_info[3], lang::T(L"GOAL : DESTROY ALL  (TIME : ?)", L"目標：全部倒す（制限時間：?）"), 110.0f, -130.0f, INFO_SCALE, false);
	}
	else {
		SetLabel(m_info[3], lang::T(L"GOAL : DESTROY ALL ENEMIES", L"目標：全部倒す"), 110.0f, -130.0f, INFO_SCALE, false);
	}

	// ベストタイム（クリアしたときだけ記録がある。無ければ --:--.--）
	float best = 0.0f;
	wchar_t timeText[16] = L"--:--.--";
	const bool hasBest = ClearRecords::Get().Find(category, selected, best);
	if (hasBest) ui::FormatTime(best, timeText, 16);
	swprintf_s(buf, lang::T(L"BEST TIME : %ls", L"ベストタイム：%ls"), timeText);
	SetLabel(m_info[4], buf, 110.0f, -210.0f, INFO_SCALE, false);
	m_info[4]->color.x = hasBest ? 1.0f : 0.6f;   // 記録が無いときは、暗くする
	m_info[4]->color.y = hasBest ? 0.9f : 0.6f;
	m_info[4]->color.z = hasBest ? 0.3f : 0.6f;
}
