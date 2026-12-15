#include "stdafx.h"
#include "HangarUI.h"
#include <cwchar>
#include "../../../Object/Actor/WeaponSystem/WeaponSpec.h"
#include "../../../SoundManager/SoundManager.h"
#include "../../Lang.h"

namespace {
	// ---- 項目の表（大きな項目を足すときは、ここと GroupId に 1 つ足す）----
	enum GroupId { GROUP_AIRFRAME = 0, GROUP_MISSILE = 1, GROUP_SORTIE = 2 };
	struct Group
	{
		const wchar_t* en;
		const wchar_t* ja;
	};
	const Group GROUPS[] = {
		{ L"AIRFRAME", L"本体性能" },
		{ L"MISSILE", L"ミサイル選択" },
		{ L"SORTIE", L"出撃" },
	};

	// 本体性能の中の項目。upgrade は GameSettings::upgrade の番号（0 = 運動性、1 = 加速、2 = 装甲）
	struct Stat
	{
		const wchar_t* en;
		const wchar_t* ja;
		const wchar_t* descEn;
		const wchar_t* descJa;
		int upgrade;
	};
	const Stat STATS[] = {
		{ L"TURN", L"旋回性能", L"Turns the nose faster.", L"機首を向ける速さが上がる。", 0 },
		{ L"ARMOR", L"耐久性能", L"Takes less damage from hits.", L"受けるダメージが減る。", 2 },
		{ L"SPEED", L"スピード", L"Accelerates faster.", L"加速が上がる。", 1 },
	};
	const int STAT_COUNT = static_cast<int>(sizeof(STATS) / sizeof(STATS[0]));
	const int MISSILE_COUNT = 3;          // 特別な武器（HMM・MLM・LRM）

	// 画面の上：題字とミッション名
	const float TITLE_Y = 470.0f;
	const float MISSION_Y = 420.0f;

	// 左右の枠（後ろの機体が真ん中に見えるよう、左右の端に寄せる）
	const float PANEL_X = 640.0f;         // 枠の真ん中の、画面の真ん中からの横の距離
	const float PANEL_Y = 20.0f;
	const float PANEL_W = 520.0f;
	const float PANEL_H = 620.0f;
	const float PANEL_LINE = 2.0f;        // 枠の線の太さ
	const float PANEL_PAD = 30.0f;        // 枠の内側の余白
	const float HEAD_Y = PANEL_Y + PANEL_H * 0.5f - 40.0f;   // 枠の見出しの高さ
	const float HEAD_SCALE = 0.75f;

	// 左の枠：いまの段の一覧（親の一覧と、開いた親の子の一覧で、同じ行を使い回す）
	const float ROW_TOP = HEAD_Y - 80.0f;    // 1 行目の高さ
	const float ROW_STEP = 64.0f;            // 行の間隔
	const float ROW_SCALE = 0.8f;
	const float PANEL_INNER_W = PANEL_W - PANEL_PAD * 2.0f;   // 枠の内側の幅（文字は、ここに収める）
	const float NAME_X = 52.0f;              // 行の列の位置（枠の内側の左端から）：名前
	const float LEVEL_X = 235.0f;            // 段階（Lv 3）。使用料・[搭載中] は、内側の右端に右そろえ
	const float MENU_HEAD_SCALE = 0.7f;      // 見出し（「整備メニュー ＞ 本体性能」）

	// 右の枠：詳しい中身
	const float DETAIL_HEAD_SCALE = 0.8f;    // 項目の名前
	const float DETAIL_NAME_Y = HEAD_Y - 72.0f;
	const float LEVEL_Y = DETAIL_NAME_Y - 60.0f;
	const float LEVEL_BOX_W = 60.0f;
	const float LEVEL_BOX_H = 14.0f;
	const float LEVEL_BOX_GAP = 8.0f;
	const float LEVEL_BOX_SHIFT = 6.0f;      // 文字は左端に少し隙間があるので、四角も同じだけ右へ（見た目の左端をそろえる）
	const float COST_Y = LEVEL_Y - 46.0f;
	const float DESC_Y = COST_Y - 56.0f;
	const float INFO_Y = DETAIL_NAME_Y - 60.0f;   // 大きな項目のときの一覧の 1 行目
	const float INFO_STEP = 44.0f;
	const float DETAIL_SCALE = 0.6f;
	const float CREDITS_Y = PANEL_Y - PANEL_H * 0.5f + 40.0f;
	const float FEE_Y = CREDITS_Y + 46.0f;   // 使用料の合計（クレジットのすぐ上）

	// 下：操作の案内
	const float FOOTER_Y = -470.0f;
	const float FOOTER_H = 60.0f;
	const float FOOTER_SCALE = 0.6f;

	// フォントは、指定した高さより上に描かれる。文字の大きさに合わせて下げて、行の真ん中にそろえる
	const float TEXT_DROP_PER_SCALE = 12.5f;

	const Vector4 WHITE(1.0f, 1.0f, 1.0f, 1.0f);
	const Vector4 PALE(0.80f, 0.88f, 0.96f, 1.0f);
	const Vector4 DIM(0.55f, 0.62f, 0.70f, 1.0f);
	const Vector4 SELECT(0.45f, 0.95f, 1.0f, 1.0f);    // カーソルの行（水色）
	const Vector4 GOLD(1.0f, 0.85f, 0.35f, 1.0f);
	const Vector4 DEBT(1.0f, 0.40f, 0.35f, 1.0f);      // マイナスのクレジット（赤）
	const Vector4 PANEL_BACK(0.03f, 0.06f, 0.10f, 0.72f);
	const Vector4 FRAME_ON(0.45f, 0.95f, 1.0f, 0.9f);
	const Vector4 FRAME_OFF(0.45f, 0.55f, 0.65f, 0.6f);
	const Vector4 LEVEL_ON(0.45f, 0.95f, 1.0f, 1.0f);
	const Vector4 LEVEL_OFF(0.25f, 0.30f, 0.36f, 1.0f);

	float Drop(float scale) { return TEXT_DROP_PER_SCALE * scale; }
	const wchar_t* GroupName(int g) { return lang::T(GROUPS[g].en, GROUPS[g].ja); }
	const wchar_t* MissileName(int i) { return weapons::Spec(static_cast<WeaponType>(i + 1)).hudName; }
}

int HangarUI::SubCount(int group) const
{
	if (group == GROUP_AIRFRAME) return STAT_COUNT;
	if (group == GROUP_MISSILE) return MISSILE_COUNT;
	return 0;
}

void HangarUI::OnBuild()
{
	// 題字（タイトル文字なので英語のまま）とミッション名
	ui::AddLabel(m_ui, L"HANGAR", 0.0f, TITLE_Y - Drop(1.3f), 1.3f, WHITE, true)->SetShadow(true, 2.0f, { 0.0f, 0.0f, 0.0f, 0.8f });
	ui::AddLabel(m_ui, missions::Content(m_sortie).name, 0.0f, MISSION_Y - Drop(0.7f), 0.7f, PALE, true);

	// 左右の枠：半透明の板と、細い線の四角（線の部品が無いので、四角 4 本で描く）
	for (int side = 0; side < 2; side++) {
		const float cx = (side == 0) ? -PANEL_X : PANEL_X;
		m_ui.AddRect(cx, PANEL_Y, PANEL_W, PANEL_H, PANEL_BACK);
		ui::UIRect* frame[4] = {
			m_ui.AddRect(cx, PANEL_Y + PANEL_H * 0.5f, PANEL_W, PANEL_LINE, FRAME_OFF),
			m_ui.AddRect(cx, PANEL_Y - PANEL_H * 0.5f, PANEL_W, PANEL_LINE, FRAME_OFF),
			m_ui.AddRect(cx - PANEL_W * 0.5f, PANEL_Y, PANEL_LINE, PANEL_H, FRAME_OFF),
			m_ui.AddRect(cx + PANEL_W * 0.5f, PANEL_Y, PANEL_LINE, PANEL_H, FRAME_OFF),
		};
		if (side == 0) m_leftFrame = frame[0]; else m_rightFrame = frame[0];   // 上の辺だけ覚えて、操作している側を明るく
	}
	BuildMenu(-PANEL_X - PANEL_W * 0.5f + PANEL_PAD);
	BuildDetail(PANEL_X - PANEL_W * 0.5f + PANEL_PAD);

	// 下：操作の案内（細い帯の上に 1 行。中身は段に合わせて Refresh で変える）
	m_ui.AddRect(0.0f, FOOTER_Y, 1920.0f, FOOTER_H, { 0.0f, 0.0f, 0.0f, 0.55f });
	m_footer = ui::AddLabel(m_ui, L"", 0.0f, FOOTER_Y - Drop(FOOTER_SCALE), FOOTER_SCALE, PALE, true);

	m_nav.Reset();   // 入った直後は、前の画面の長押しで動かない（いったん離してから）
	Refresh();
}

// 左の枠：見出しと、使い回す行。中身は Refresh で、いまの段に合わせて入れ替える
void HangarUI::BuildMenu(float x)
{
	m_menuX = x;
	m_menuHead = ui::AddLabel(m_ui, L"", x, HEAD_Y - Drop(MENU_HEAD_SCALE), MENU_HEAD_SCALE, GOLD, false);
	m_menuHead->maxWidth = PANEL_INNER_W;
	for (int i = 0; i < ROW_MAX; i++) {
		const float y = ROW_TOP - ROW_STEP * i - Drop(ROW_SCALE);
		m_rowMark[i] = ui::AddLabel(m_ui, L">", x, y, ROW_SCALE, SELECT, false);
		m_rowText[i] = ui::AddLabel(m_ui, L"", x + NAME_X, y, ROW_SCALE, PALE, false);
		m_rowLevel[i] = ui::AddLabel(m_ui, L"", x + LEVEL_X, y, ROW_SCALE, PALE, false);
		m_rowRight[i] = ui::AddLabel(m_ui, L"", x + PANEL_INNER_W, y, ROW_SCALE, PALE, false);
		m_rowRight[i]->SetPivot(1.0f, 0.5f);   // 右そろえ
	}
}

// 右の枠：中身は RefreshDetail で、カーソルの項目に合わせて入れ替える
void HangarUI::BuildDetail(float x)
{
	m_detailX = x;
	ui::AddLabel(m_ui, lang::T(L"DETAIL", L"詳細"), x, HEAD_Y - Drop(HEAD_SCALE), HEAD_SCALE, GOLD, false);
	m_detailHead = ui::AddLabel(m_ui, L"", x, DETAIL_NAME_Y - Drop(DETAIL_HEAD_SCALE), DETAIL_HEAD_SCALE, WHITE, false);
	for (int k = 0; k < LEVELS; k++) {
		const float bx = x + LEVEL_BOX_SHIFT + LEVEL_BOX_W * 0.5f + (LEVEL_BOX_W + LEVEL_BOX_GAP) * k;
		m_levelBox[k] = m_ui.AddRect(bx, LEVEL_Y, LEVEL_BOX_W, LEVEL_BOX_H, LEVEL_OFF);
	}
	m_cost = ui::AddLabel(m_ui, L"", x, COST_Y - Drop(DETAIL_SCALE), DETAIL_SCALE, PALE, false);
	m_desc = ui::AddLabel(m_ui, L"", x, DESC_Y - Drop(DETAIL_SCALE), DETAIL_SCALE, PALE, false);
	m_desc->maxWidth = PANEL_INNER_W;
	m_cost->maxWidth = PANEL_INNER_W;   // 使用料の行は長いので、枠からはみ出さないように
	for (int i = 0; i < SUB_MAX; i++) {
		m_info[i] = ui::AddLabel(m_ui, L"", x, INFO_Y - INFO_STEP * i - Drop(DETAIL_SCALE), DETAIL_SCALE, PALE, false);
		m_info[i]->maxWidth = PANEL_INNER_W;
	}
	m_fee = ui::AddLabel(m_ui, L"", x, FEE_Y - Drop(DETAIL_SCALE), DETAIL_SCALE, PALE, false);
	m_credits = ui::AddLabel(m_ui, L"", x, CREDITS_Y - Drop(0.7f), 0.7f, GOLD, false);
	m_fee->maxWidth = m_credits->maxWidth = PANEL_INNER_W;
}

void HangarUI::OnUpdate(float dt)
{
	if (m_finishing) { m_finishTimer += dt; return; }
	m_inputLock -= dt;

	// 上下：いまの段の中で、カーソルを動かす（長押しで続けて動く）
	m_nav.Update(dt);
	int move = 0;
	if (m_nav.Fired(MenuRepeat::Down)) move = 1;
	if (m_nav.Fired(MenuRepeat::Up))   move = -1;
	if (move != 0) {
		if (m_depth == 0) m_group = (m_group + move + GROUP_COUNT) % GROUP_COUNT;
		else              m_sub = (m_sub + move + SubCount(m_group)) % SubCount(m_group);
		SoundManager::Get().PlaySE(snd::Id::SeCursor);
		Refresh();
	}

	// 左右：中の項目を変える（大きな項目の段では、何もしない）
	if (m_depth == 1) {
		int dir = 0;
		if (m_nav.Fired(MenuRepeat::Right)) dir = 1;
		if (m_nav.Fired(MenuRepeat::Left))  dir = -1;
		if (dir != 0) ChangeItem(dir);
	}

	if (m_inputLock > 0.0f) return;
	if (g_pad[0]->IsTrigger(enButtonA)) {
		if (m_depth == 0) {
			if (m_group == GROUP_SORTIE) { m_request = Request::Sortie; return; }   // 出撃（音と暗転は HangarScene）
			m_depth = 1;   // 中へ入る。ミサイルは、いま積んでいるものから
			m_sub = (m_group == GROUP_MISSILE) ? (GameSettings::Get().specialWeapon - 1) : 0;
			SoundManager::Get().PlaySE(snd::Id::SeDecide);
			Refresh();
		}
		else if (m_group == GROUP_MISSILE) {
			ChangeItem(0);   // カーソルのミサイルを積む
		}
	}
	else if (g_pad[0]->IsTrigger(enButtonB)) {
		if (m_depth == 1) {   // 大きな項目へ戻る
			m_depth = 0;
			SoundManager::Get().PlaySE(snd::Id::SeCursor);
			Refresh();
		}
		else {
			m_request = Request::Back;   // ミッション選択へ戻る
		}
	}
}

// 中の項目を変える。性能は dir で上げる・下げる（前はロード画面にあった、払う・戻す処理のまま）。ミサイルはカーソルのものを積む
void HangarUI::ChangeItem(int dir)
{
	GameSettings& gs = GameSettings::Get();
	if (m_group == GROUP_MISSILE) {
		if (gs.specialWeapon == m_sub + 1) return;   // もう積んでいる
		gs.specialWeapon = m_sub + 1;                // 1〜3（HMM・MLM・LRM）
	}
	else if (m_group == GROUP_AIRFRAME) {
		int& lv = gs.upgrade[STATS[m_sub].upgrade];
		// その場ではクレジットを動かさない（出撃のたびに、段階に応じた使用料を払う）
		if (dir > 0) {   // 上げる：もう上限、またはクレジットがマイナス（借金）の間は上げられない
			if (lv >= GameSettings::UPGRADE_MAX || gs.credits < 0) return;
			lv++;
		}
		else if (dir < 0) {   // 下げる：いつでもできる
			if (lv <= 0) return;
			lv--;
		}
		else return;
	}
	else return;
	gs.Save();
	SoundManager::Get().PlaySE(snd::Id::SeCursor);
	Refresh();
}

void HangarUI::Refresh()
{
	const GameSettings& gs = GameSettings::Get();
	wchar_t buf[96];

	// 左の枠：親の一覧か、開いた親の子の一覧。カーソルの行に「>」と水色。使わない行は空にする
	const wchar_t* top = lang::T(L"MAINTENANCE", L"整備メニュー");
	if (m_depth == 0) swprintf_s(buf, L"%ls", top);
	else              swprintf_s(buf, L"%ls  ＞  %ls", top, GroupName(m_group));
	ui::SetLabel(m_menuHead, buf, m_menuX, HEAD_Y - Drop(MENU_HEAD_SCALE), MENU_HEAD_SCALE, false);
	const int rows = (m_depth == 0) ? GROUP_COUNT : SubCount(m_group);
	const int cursor = (m_depth == 0) ? m_group : m_sub;
	for (int i = 0; i < ROW_MAX; i++) {
		// 行を列ごとに入れる。位置は BuildMenu で決めたまま（文字だけを入れ替える）
		const wchar_t* name = L"";
		wchar_t level[16] = L"";
		wchar_t right[32] = L"";
		if (i >= rows) {}                              // 使わない行は空
		else if (m_depth == 0) name = GroupName(i);
		else if (m_group == GROUP_AIRFRAME) {
			const int lv = gs.upgrade[STATS[i].upgrade];
			name = lang::T(STATS[i].en, STATS[i].ja);
			swprintf_s(level, L"Lv %d", lv);
			swprintf_s(right, L"%d CR", GameSettings::LevelFee(lv));
		}
		else {
			name = MissileName(i);
			if (gs.specialWeapon == i + 1) swprintf_s(right, L"%ls", lang::T(L"[EQUIPPED]", L"[搭載中]"));
		}
		const Vector4& rowColor = (i == cursor) ? SELECT : PALE;
		m_rowMark[i]->visible = (i == cursor);
		m_rowText[i]->SetText(name);
		m_rowLevel[i]->SetText(level);
		m_rowRight[i]->SetText(right);
		m_rowText[i]->color = m_rowLevel[i]->color = m_rowRight[i]->color = rowColor;
	}
	RefreshDetail();

	// 下の案内：いまの段で使えるボタン
	const wchar_t* footer = nullptr;
	if (m_depth == 0) {
		footer = (m_group == GROUP_SORTIE)
			? lang::T(L"UP / DOWN : SELECT     A : SORTIE     B : MISSION SELECT", L"上下：選ぶ　　Ａ：出撃　　Ｂ：ミッション選択へ戻る")
			: lang::T(L"UP / DOWN : SELECT     A : OPEN     B : MISSION SELECT", L"上下：選ぶ　　Ａ：開く　　Ｂ：ミッション選択へ戻る");
	}
	else if (m_group == GROUP_MISSILE) {
		footer = lang::T(L"UP / DOWN : SELECT     A / LEFT / RIGHT : EQUIP     B : BACK", L"上下：選ぶ　　Ａ・左右：積む　　Ｂ：もどる");
	}
	else {
		footer = lang::T(L"UP / DOWN : SELECT     LEFT / RIGHT : DOWN / UP     B : BACK", L"上下：選ぶ　　左右：下げる・上げる　　Ｂ：もどる");
	}
	ui::SetLabel(m_footer, footer, 0.0f, FOOTER_Y - Drop(FOOTER_SCALE), FOOTER_SCALE, true);

	// 中の段にいるときは、右の枠も明るく（左右で変えた結果が、右に出る）
	m_leftFrame->color = FRAME_ON;
	m_rightFrame->color = (m_depth == 1) ? FRAME_ON : FRAME_OFF;
}

// 右の枠：カーソルの項目の中身。使わない部品は、空の文字・見えなくする
void HangarUI::RefreshDetail()
{
	const GameSettings& gs = GameSettings::Get();
	const float x = m_detailX;

	bool showLevel = false;
	int lv = 0;
	const wchar_t* head = L"";
	const wchar_t* desc = L"";
	wchar_t cost[64] = L"";
	wchar_t info[SUB_MAX][96] = {};

	if (m_depth == 0) {
		head = GroupName(m_group);
		if (m_group == GROUP_AIRFRAME) {          // 中の今の段階の一覧
			for (int s = 0; s < STAT_COUNT; s++) {
				const int slv = gs.upgrade[STATS[s].upgrade];
				swprintf_s(info[s], lang::T(L"%ls   Lv %d / %d   FEE %d CR", L"%ls   Lv %d / %d   使用料 %d CR"), lang::T(STATS[s].en, STATS[s].ja), slv, GameSettings::UPGRADE_MAX, GameSettings::LevelFee(slv));
			}
		}
		else if (m_group == GROUP_MISSILE) {      // いま積んでいるもの
			swprintf_s(info[0], L"%ls   %ls", lang::T(L"EQUIPPED", L"搭載中"), MissileName(gs.specialWeapon - 1));
			desc = weapons::Spec(static_cast<WeaponType>(gs.specialWeapon)).Desc();
		}
		else {
			desc = lang::T(L"Take off with this loadout.", L"この装備で出撃する。");
		}
	}
	else if (m_group == GROUP_AIRFRAME) {
		const Stat& st = STATS[m_sub];
		head = lang::T(st.en, st.ja);
		lv = gs.upgrade[st.upgrade];
		showLevel = true;
		// 出撃 1 回の使用料と、次の段階に上げたときに増える分
		if (lv >= GameSettings::UPGRADE_MAX) swprintf_s(cost, lang::T(L"FEE  %d CR / SORTIE   (MAX)", L"使用料  1 回 %d CR（最大）"), GameSettings::LevelFee(lv));
		else swprintf_s(cost, lang::T(L"FEE  %d CR / SORTIE   NEXT +%d CR", L"使用料  1 回 %d CR　　次の段階 +%d CR"), GameSettings::LevelFee(lv), GameSettings::LevelFee(lv + 1) - GameSettings::LevelFee(lv));
		desc = lang::T(st.descEn, st.descJa);
	}
	else {
		head = MissileName(m_sub);
		swprintf_s(cost, L"%ls", (gs.specialWeapon == m_sub + 1) ? lang::T(L"EQUIPPED", L"搭載中") : lang::T(L"NOT EQUIPPED", L"未搭載"));
		desc = weapons::Spec(static_cast<WeaponType>(m_sub + 1)).Desc();
	}

	ui::SetLabel(m_detailHead, head, x, DETAIL_NAME_Y - Drop(DETAIL_HEAD_SCALE), DETAIL_HEAD_SCALE, false);
	for (int k = 0; k < LEVELS; k++) {
		m_levelBox[k]->color = (k < lv) ? LEVEL_ON : LEVEL_OFF;
		m_levelBox[k]->visible = showLevel;
	}
	// 値段（性能）は段階の四角の下。ミサイルの「搭載中」は、四角が無いので、その場所に上げる。払えない値段は暗く
	const float costY = showLevel ? COST_Y : LEVEL_Y;
	ui::SetLabel(m_cost, cost, x, costY - Drop(DETAIL_SCALE), DETAIL_SCALE, false);
	const bool affordable = !showLevel || (lv < GameSettings::UPGRADE_MAX && gs.credits >= 0);   // 上げられないときは暗く
	m_cost->color = affordable ? PALE : DIM;
	for (int i = 0; i < SUB_MAX; i++) {
		ui::SetLabel(m_info[i], info[i], x, INFO_Y - INFO_STEP * i - Drop(DETAIL_SCALE), DETAIL_SCALE, false);
	}
	// 説明は、上に出ている物の下に置く
	const bool hasInfo = info[0][0] != L'\0';
	const float descY = hasInfo ? (INFO_Y - INFO_STEP * SUB_MAX) : (showLevel ? DESC_Y : COST_Y);
	ui::SetLabel(m_desc, desc, x, descY - Drop(DETAIL_SCALE), DETAIL_SCALE, false);

	wchar_t buf[64];
	// 下：出撃の使用料の合計と、持っているクレジット（マイナスは赤。マイナスの間は、改造を上げられない）
	swprintf_s(buf, lang::T(L"SORTIE FEE (TOTAL)   %d CR", L"出撃の使用料（合計）   %d CR"), gs.SortieFee());
	ui::SetLabel(m_fee, buf, x, FEE_Y - Drop(DETAIL_SCALE), DETAIL_SCALE, false);
	swprintf_s(buf, lang::T(L"CREDITS   %d", L"クレジット   %d"), gs.credits);
	ui::SetLabel(m_credits, buf, x, CREDITS_Y - Drop(0.7f), 0.7f, false);
	m_credits->color = (gs.credits < 0) ? DEBT : GOLD;
}

void HangarUI::Finish()
{
	if (m_finishing) return;
	m_finishing = true;
	FadeOut(FADE_OUT_TIME * 0.9f);
}
