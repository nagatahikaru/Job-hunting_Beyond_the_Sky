#include "stdafx.h"
#include "ControlGuide.h"
#include "../../Object/Actor/Aircraft.h"
#include "../../Object/GameSettings.h"
#include "../../Object/PauseFlag.h"
#include "../Lang.h"
#include <string>

namespace {
	// 1 行 = ボタンの名前と、その操作と、基本の操作か（足したい行は、ここに 1 行足す）。配置は本家エースコンバット 7 の初期設定（Xbox）に合わせている
	// 試遊で「操作説明の情報量が多い」と言われたので、戦闘中は basic = true の行（飛ぶ・撃つ・よける）だけを出す。
	// 全部の行は、ポーズ画面の CONTROLS で見られる
	const ControlGuide::Row ROWS[] = {
		{ L"L STICK",        L"PITCH / ROLL",         true,  L"機首の上げ下げ・傾ける",         "ls" },
		{ L"LB / RB",        L"YAW",                  false, L"機首を左右に向ける",             "lb/rb" },
		{ L"LB + RB",        L"LEVEL OFF (HOLD)",     false, L"翼を水平に戻す",                 "lb+rb" },
		{ L"RT / LT",        L"ACCEL / BRAKE (HOLD)", true,  L"加速 ／ 減速",                   "rt/lt" },
		{ L"RT+LT+STICK",    L"HIGH-G TURN",          false, L"急旋回（速度が落ちる）",         "rt+lt+ls" },
		{ L"B",              L"MISSILE",              true,  L"ミサイル",                       "b" },
		{ L"A",              L"GUN (HOLD)",           true,  L"機関砲",                         "a" },
		{ L"X",              L"SWITCH MISSILE",       false, L"ミサイルの種類を変える",         "x" },
		{ L"Y",              L"SWITCH TARGET",        false, L"狙う敵を変える",                 "y" },
		{ L"R STICK",        L"LOOK AROUND (CHASE)",  false, L"まわりを見る（後ろからの視点）", "rs" },
		{ L"R STICK PUSH",   L"CHANGE VIEW",          false, L"視点を変える",                   "r3" },
		{ L"L+R STICK PUSH", L"FLARE",                true,  L"フレア（ミサイルをそらす）",     "l3+r3" },
		{ L"VIEW",           L"RADAR RANGE",          false, L"レーダーの範囲（12／40／80 km）", "view" },
		{ L"START",          L"PAUSE / ALL CONTROLS", true,  L"ポーズ・全部の操作",             "start" },
		{ L"D-PAD DOWN",     L"GUIDE ON / OFF",       true,  L"この操作説明を消す・出す",       "ddown" },
	};

	// 戦闘中に、操作説明を出す・消すボタン（作業表 No.29）。十字キーは戦闘で使っていない。
	// 十字キーの上はキーボードの「8」で、加速（RT）と同じキーなので使わない。下はキーボードの「2」
	const EnButton TOGGLE_BUTTON = enButtonDown;
	const wchar_t* HiddenHint() { return lang::T(L"D-PAD DOWN: CONTROLS", L"十字キー下：操作説明"); }   // 消しているときだけ、左上に小さく出す（出し方を忘れないように）
	const int ROW_COUNT = static_cast<int>(sizeof(ROWS) / sizeof(ROWS[0]));

	const float LEFT_RATIO = -0.46875f; // 文字の左端（画面の幅に対する割合。-900。左上の情報のかたまりと同じ）
	const float TOP_RATIO = 0.345f;     // 最初の行の高さ（残りの敵の、すぐ下）
	const float ROW_STEP = 26.0f;       // 行の間隔
	const float ACTION_OFFSET = 195.0f; // 文字だけのとき、操作の名前は、ボタンの名前の右にこれだけずらす（いちばん長い「L+R STICK PUSH」と重ならない幅）
	const float ICON_ACTION_GAP = 10.0f; // 絵のとき、操作の名前は、いちばん長い絵の並びの右に、これだけ離す
	const float TEXT_SCALE = 0.5f;
	const float ICON_SIZE = 22.0f;      // ボタンの絵の大きさ（行の間隔 26 に収まる）
}

int ControlGuide::RowCount() { return ROW_COUNT; }

const ControlGuide::Row& ControlGuide::GetRow(int i) { return ROWS[i]; }

ui::UIText* ControlGuide::BuildKey(ui::UIManager& ui, const Row& r, float x, float y, float iconSize, float textScale, const Vector4& color, std::vector<ui::UIElement*>& iconParts)
{
	// 文字（文字だけで出すとき）
	ui::UIText* text = ui.AddText(r.key, x, y, textScale, color);
	text->SetPivot(0.0f, 0.5f);
	text->SetShadow(true, 1.5f, Vector4(0.0f, 0.0f, 0.0f, 0.7f));

	// 絵：「rt+lt+ls」なら、RT・LT・左スティックの絵を、「+」でつないで並べる
	const float sepW = iconSize * 0.55f;   // 絵と絵の間（「+」「/」を置く）
	float cx = x + iconSize * 0.5f;
	std::string name;
	auto flush = [&]() {
		if (name.empty()) return;
		std::string path = "Assets/sprite/button/" + name + ".DDS";
		iconParts.push_back(ui.AddImage(path.c_str(), cx, y, iconSize, iconSize));
		cx += iconSize + sepW;
		name.clear();
	};
	for (const char* s = r.icons; s != nullptr && *s != '\0'; s++) {
		if (*s == '+' || *s == '/') {
			flush();
			ui::UIText* sep = ui.AddText(*s == '+' ? L"+" : L"/", cx - iconSize * 0.5f - sepW * 0.5f, y, textScale, color);
			sep->SetShadow(true, 1.5f, Vector4(0.0f, 0.0f, 0.0f, 0.7f));
			iconParts.push_back(sep);
		}
		else {
			name.push_back(*s);
		}
	}
	flush();
	return text;
}

void ControlGuide::Init()
{
	m_ui.SetProfileId(prof::Id::UiGuide);   // 描画の時間と描いた数を測る（FPS の調査）
	m_ui.SetTextOnTop(true);   // 四角・画像を先に描き、文字は最後に 1 回でまとめて描く（まとめ描きを減らして軽くする）
	const float W = static_cast<float>(FRAME_BUFFER_W);
	const float H = static_cast<float>(FRAME_BUFFER_H);
	const Vector4 keyColor(0.85f, 1.0f, 0.9f, 0.95f);
	const Vector4 actionColor(0.55f, 1.0f, 0.65f, 0.9f);

	// 説明の左端：文字だけのときは決まった幅、絵のときは「いちばん長い絵の並び」のすぐ右（間を詰めて、どの行の説明も同じ列にそろえる）
	float widest = 0.0f;
	for (int i = 0; i < ROW_COUNT; i++) {
		if (!ROWS[i].basic || ROWS[i].icons == nullptr) continue;
		int icons = 1;
		for (const char* s = ROWS[i].icons; *s != '\0'; s++) if (*s == '+' || *s == '/') icons++;
		const float w = ICON_SIZE * static_cast<float>(icons) + ICON_SIZE * 0.55f * static_cast<float>(icons - 1);   // BuildKey と同じ並べ方（絵と絵の間は 0.55 倍）
		if (w > widest) widest = w;
	}
	m_actIconX = W * LEFT_RATIO + widest + ICON_ACTION_GAP;
	m_actTextX = W * LEFT_RATIO + ACTION_OFFSET;

	int line = 0;   // 画面に出す行の番号（基本の操作だけを、詰めて並べる）
	for (int i = 0; i < ROW_COUNT; i++) {
		if (!ROWS[i].basic) continue;
		const float y = H * TOP_RATIO - ROW_STEP * static_cast<float>(line++);
		// ボタン：絵と文字の両方を作り、GameSettings::showButtonIcons で出すほうを決める
		m_keyTexts.push_back(BuildKey(m_ui, ROWS[i], W * LEFT_RATIO, y, ICON_SIZE, TEXT_SCALE, keyColor, m_keyIcons));
		ui::UIText* act = m_ui.AddText(L"", W * LEFT_RATIO + ACTION_OFFSET, y, TEXT_SCALE, actionColor);   // 説明は、いまの言語で（Update で入れる）
		act->SetPivot(0.0f, 0.5f);
		act->SetShadow(true, 1.5f, Vector4(0.0f, 0.0f, 0.0f, 0.7f));
		m_items.push_back(act);
		m_actTexts.push_back(act);
		m_actRows.push_back(i);
	}

	// 消しているときの、出し方の案内（1 行だけ）
	m_hint = m_ui.AddText(L"", W * LEFT_RATIO, H * TOP_RATIO, TEXT_SCALE, Vector4(0.55f, 1.0f, 0.65f, 0.6f));
	m_hint->SetPivot(0.0f, 0.5f);
	m_hint->SetShadow(true, 1.5f, Vector4(0.0f, 0.0f, 0.0f, 0.7f));
}

void ControlGuide::Update(const Aircraft* p, float dt)
{
	m_ui.Update(dt);
	const bool alive = p != nullptr && Aircraft::Exists(p) && !p->IsDead() && !pauseflag::IsPaused();

	// 戦闘中に、十字キーの下で出す・消すを切り替える（設定に残すので、次の出撃でもそのまま）
	GameSettings& gs = GameSettings::Get();
	if (alive && g_pad[0]->IsTrigger(TOGGLE_BUTTON)) {
		gs.showControlGuide = !gs.showControlGuide;
		gs.Save();
	}

	// 言語が変わった（初めて・ポーズで切り替えた）：説明を書き直す
	if (m_lang != gs.language) {
		m_lang = gs.language;
		for (size_t k = 0; k < m_actTexts.size(); k++) m_actTexts[k]->SetText(lang::T(ROWS[m_actRows[k]].action, ROWS[m_actRows[k]].jp));
		if (m_hint) m_hint->SetText(HiddenHint());
	}

	const bool show = alive && gs.showControlGuide;
	for (ui::UIElement* e : m_items) e->visible = show;
	for (ui::UIElement* e : m_keyIcons) e->visible = show && gs.showButtonIcons;    // ボタンの絵
	for (ui::UIElement* e : m_keyTexts) e->visible = show && !gs.showButtonIcons;   // 文字だけ
	const float actX = gs.showButtonIcons ? m_actIconX : m_actTextX;                // 説明は、絵か文字かで左端を変える
	for (ui::UIText* t : m_actTexts) t->pos.x = actX;
	if (m_hint) m_hint->visible = alive && !gs.showControlGuide;
}
