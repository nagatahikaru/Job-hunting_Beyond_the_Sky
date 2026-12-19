#include "stdafx.h"
#include "Hud.h"
#include <cmath>
#include "../Object/Altitude.h"
#include "../Object/Actor/FlightModel.h"
#include "../Object/Actor/EngineFlameout.h"
#include "../Object/Terrain/GroundField.h"
#include "../Object/Actor/WeaponSystem/Missile/Missile.h"
#include "../Object/GameSettings.h"
#include "Lang.h"
#include "../SoundManager/SoundManager.h"
#include <algorithm>

static_assert(weapons::MAX_LOCKS <= 4, "Hud の MAX_LOCK_BOXES（4）を、WeaponSpec の MAX_LOCKS に合わせて増やすこと");

// ---- HUD の見た目のルール（作業表 No.9）。新しい表示も、この中から色と大きさを選ぶ ----
//   色：緑 = 計器（ふつうの値）／金 = 目的・案内／橙 = 注意／赤 = 危険（すぐ何かする）
//   大きさ：PRIMARY = いちばん見たい値（速度・高度・武器）／SECONDARY = 次に見たい値／SMALL = 補助
//   配置：照準の左右 = 速度・高度、左上 = 目的と残り、右下 = 武器、左下 = 耐久とレーダー、上 = 警告
namespace hudstyle {
	const Vector4 GREEN(0.55f, 1.0f, 0.65f, 0.9f);
	const Vector4 GOLD(1.0f, 0.85f, 0.35f, 0.95f);
	const float PRIMARY = 1.1f;
	const float SECONDARY = 0.85f;
	const float SMALL = 0.65f;
	const float WEAPON_POP_TIME = 1.2f;   // 武器を切り替えたとき、照準の下に名前を出す秒
}

// ---- コンパクトな配置（作業表 HUD-12。画面の中心が 0、右と上が +。画面は 1920 x 1080）----
namespace {
	const float TEXT_DROP_PER_SCALE = 12.5f;   // このフォントは、指定した高さより上に描かれる。枠の真ん中に入れるため、大きさ × これだけ下げる
	const float LINE = 2.0f;                   // 枠の線の太さ

	// 速度・高度の枠（照準の左右）
	const float GAUGE_X = 300.0f;              // 照準から、枠の真ん中までの横の距離
	const float GAUGE_W = 170.0f;              // 枠の幅
	const float GAUGE_H = 44.0f;               // 枠の高さ
	const float GAUGE_VALUE_SCALE = 0.8f;      // 枠の中の数字
	const float GAUGE_LABEL_SCALE = 0.5f;      // 枠の上の「SPD km/h」「ALT m」
	const float GAUGE_POINTER = 22.0f;         // 枠の照準側に付ける、照準を指す短い線の長さ
	const float THR_SCALE = 0.55f;             // 速度の枠の下の、推力

	// 右下の武器の表（下から HP・FLR・特別な武器・MSL・GUN の順に積む）
	const float TABLE_LEFT = 690.0f;           // 名前の左端
	const float TABLE_RIGHT = 900.0f;          // 数の右端
	const float TABLE_BOTTOM = -430.0f;        // いちばん下の行（HP）の高さ。操縦席の計器盤より上
	const float TABLE_STEP = 30.0f;            // 行の間
	const float TABLE_SCALE = 0.6f;
	const float SELECT_GAP = 10.0f;            // 選んでいる行の「>」を、名前の左にこれだけ離す
	const float HP_BAR_LEFT = 745.0f;          // HP の棒の左端
	const float HP_BAR_W = 80.0f;              // HP の棒の長さ
	const float HP_BAR_H = 6.0f;
	const float DIAGRAM_GAP = 70.0f;           // 表のいちばん上の行から、武装の図の真ん中までの高さ
	const Vector4 ROW_DIM(0.55f, 1.0f, 0.65f, 0.6f);     // 選んでいない行（少し薄く）
	const Vector4 ROW_SELECT(0.85f, 1.0f, 0.9f, 1.0f);   // 選んでいる行（明るく）
	const Vector4 ROW_EMPTY(1.0f, 0.3f, 0.2f, 0.95f);    // 弾切れ（赤）

	// 左上の情報（目的・残りの敵）。時間は MissionTimer、操作説明は ControlGuide が、同じ左端の上と下に置く
	const float INFO_LEFT = -900.0f;
	const float INFO_OBJECTIVE_Y = 440.0f;
	const float INFO_ENEMY_Y = 410.0f;
	const float INFO_OBJECTIVE_SCALE = 0.6f;
	const float INFO_ENEMY_SCALE = 0.65f;

	// 作戦空域の知らせ（照準の下。画面の高さに対する割合）
	const float AREA_TEXT_Y = 0.11f;
	const float AREA_TEXT_SCALE = 0.9f;

	// 大きな帯の字（MISSION START・DESTROYED）
	const float BANNER_SCALE = 1.2f;
}

// 右下の武器の表：積んでいる物の行だけを、下から HP → FLR → 特別な武器 → MSL → GUN の順に詰めて並べる
void Hud::UpdateWeaponTable(const Aircraft& p)
{
	const WeaponSystem& w = p.GetWeapon();
	wchar_t buf[32];
	int row = 0;   // 下から何行目か
	auto put = [&](const wchar_t* name, int value, bool selected, bool showValue) {
		const float y = TABLE_BOTTOM + TABLE_STEP * static_cast<float>(row) - TABLE_SCALE * TEXT_DROP_PER_SCALE;
		m_rowName[row]->SetText(name);
		m_rowName[row]->pos.y = y;
		if (showValue) { swprintf_s(buf, L"%d", value); m_rowValue[row]->SetText(buf); }
		m_rowValue[row]->pos.y = y;
		const Vector4 c = (value <= 0) ? ROW_EMPTY : (selected ? ROW_SELECT : ROW_DIM);
		m_rowName[row]->color = m_rowValue[row]->color = c;
		if (selected) m_rowSelect->pos.y = y;
		row++;
	};

	// HP（数は %。右の数の左に、細い棒）：減るほど緑 → 赤。左端を固定して、右から減る
	float ratio = p.GetHP() / 100.0f;
	ratio = ratio < 0.0f ? 0.0f : (ratio > 1.0f ? 1.0f : ratio);
	swprintf_s(buf, L"%3.0f%%", ratio * 100.0f);
	m_rowValue[0]->SetText(buf);
	put(L"HP", ratio > 0.0f ? 1 : 0, false, false);
	m_rowName[0]->color = m_rowValue[0]->color = (ratio < 0.35f) ? ROW_EMPTY : ROW_DIM;   // 傷んだら赤
	const float hpY = TABLE_BOTTOM;
	m_hpBack->pos.y = hpY;
	m_hpFill->pos.y = hpY;
	m_hpFill->w = HP_BAR_W * ratio;
	m_hpFill->pos.x = HP_BAR_LEFT + m_hpFill->w * 0.5f;
	m_hpFill->color = Vector4(1.0f - 0.45f * ratio, 0.25f + 0.75f * ratio, 0.3f + 0.35f * ratio, 0.9f);

	put(L"FLR", w.GetFlares(), false, true);
	// ミサイル：特別な武器は、積んでいる種類だけ（選ぶ前・AI は全種類。そのときは弾のある種類だけ）
	const WeaponType special = w.GetSpecial();
	for (int i = static_cast<int>(WeaponType::COUNT) - 1; i >= 0; i--) {
		const WeaponType t = static_cast<WeaponType>(i);
		if (t != WeaponType::Standard) {
			if (special != WeaponType::COUNT && t != special) continue;
			if (special == WeaponType::COUNT && w.GetAmmo(t) <= 0) continue;
		}
		put(weapons::Spec(t).hudName, w.GetAmmo(t), t == w.GetType(), true);
	}
	put(L"GUN", w.GetGunAmmo(), false, true);

	for (int i = row; i < ROW_COUNT; i++) m_rowName[i]->visible = m_rowValue[i]->visible = false;   // 使わない行は隠す
	// 武装の図は、いちばん上の行のすぐ上
	m_weaponDiagram.SetCenter((TABLE_LEFT + TABLE_RIGHT) * 0.5f, TABLE_BOTTOM + TABLE_STEP * static_cast<float>(row - 1) + DIAGRAM_GAP);
}

// 枠（細い四角 4 本）を作って、計器の部品に入れる。UIManager に線の部品が無いので、ロックの枠と同じやり方
void Hud::AddFrame(float cx, float cy, float w, float h, const Vector4& color)
{
	Add(m_ui.AddRect(cx, cy + h * 0.5f, w, LINE, color));   // 上
	Add(m_ui.AddRect(cx, cy - h * 0.5f, w, LINE, color));   // 下
	Add(m_ui.AddRect(cx - w * 0.5f, cy, LINE, h, color));   // 左
	Add(m_ui.AddRect(cx + w * 0.5f, cy, LINE, h, color));   // 右
}

void Hud::Init()
{
	m_ui.SetProfileId(prof::Id::UiHud);   // 描画の時間と描いた数を測る（FPS の調査）
	m_ui.SetTextOnTop(true);   // 四角・画像を先に描き、文字は最後に 1 回でまとめて描く（まとめ描きを減らして軽くする）
	const float H = static_cast<float>(FRAME_BUFFER_H);
	const Vector4 green(0.55f, 1.0f, 0.65f, 0.9f);

	// 地面が近いときの、画面全体の薄赤（いちばん奥に敷くので、最初に作る）
	m_groundTint = m_ui.AddScreen(Vector4(1.0f, 0.1f, 0.1f, 0.0f));
	Add(m_groundTint);

	// 照準（十字＋中心の点）
	Add(m_ui.AddRect(-34.0f, 0.0f, 26.0f, 2.0f, green));
	Add(m_ui.AddRect(34.0f, 0.0f, 26.0f, 2.0f, green));
	Add(m_ui.AddRect(0.0f, 34.0f, 2.0f, 26.0f, green));
	Add(m_ui.AddRect(0.0f, -34.0f, 2.0f, 26.0f, green));
	Add(m_ui.AddRect(0.0f, 0.0f, 4.0f, 4.0f, green));

	// 速度（照準の左）・高度（照準の右）：細い枠に数字だけを入れ、照準の近くに置く。
	// 何の数字かは枠の上に小さく書き、枠の照準側に短い線を付けて、照準とひと目でつながるようにする
	const float valueDrop = GAUGE_VALUE_SCALE * TEXT_DROP_PER_SCALE;
	const float labelY = GAUGE_H * 0.5f + 16.0f - GAUGE_LABEL_SCALE * TEXT_DROP_PER_SCALE;
	for (int side = -1; side <= 1; side += 2) {
		const float cx = GAUGE_X * static_cast<float>(side);
		AddFrame(cx, 0.0f, GAUGE_W, GAUGE_H, green);
		const float innerX = cx - static_cast<float>(side) * GAUGE_W * 0.5f;   // 枠の、照準に近い側の縦の線
		Add(m_ui.AddRect(innerX - static_cast<float>(side) * GAUGE_POINTER * 0.5f, 0.0f, GAUGE_POINTER, LINE, green));
	}
	m_speed = AddText(L"", -GAUGE_X, -valueDrop, GAUGE_VALUE_SCALE, green, 0.5f);
	m_alt = AddText(L"", GAUGE_X, -valueDrop, GAUGE_VALUE_SCALE, green, 0.5f);
	AddText(L"SPD  km/h", -GAUGE_X - GAUGE_W * 0.5f, labelY, GAUGE_LABEL_SCALE, green, 0.0f);
	AddText(L"ALT  m", GAUGE_X - GAUGE_W * 0.5f, labelY, GAUGE_LABEL_SCALE, green, 0.0f);
	m_throttle = AddText(L"", -GAUGE_X - GAUGE_W * 0.5f, -GAUGE_H * 0.5f - 18.0f - THR_SCALE * TEXT_DROP_PER_SCALE, THR_SCALE, green, 0.0f);

	// 右下の武器の表：GUN / MSL / 特別な武器 / FLR / HP を 1 行ずつ。名前は左、数は右にそろえる。
	// 行は Update で、積んでいる物だけを下から詰めて並べる。HP もこの表の 1 行にまとめる（前は左下に別の棒があった）
	for (int i = 0; i < ROW_COUNT; i++) {
		m_rowName[i] = AddText(L"", TABLE_LEFT, 0.0f, TABLE_SCALE, ROW_DIM, 0.0f);
		m_rowValue[i] = AddText(L"", TABLE_RIGHT, 0.0f, TABLE_SCALE, ROW_DIM, 1.0f);
	}
	m_rowSelect = AddText(L">", TABLE_LEFT - SELECT_GAP, 0.0f, TABLE_SCALE, ROW_SELECT, 1.0f);
	m_hpBack = m_ui.AddRect(HP_BAR_LEFT + HP_BAR_W * 0.5f, 0.0f, HP_BAR_W, HP_BAR_H + 2.0f, Vector4(0.0f, 0.0f, 0.0f, 0.5f));
	Add(m_hpBack);
	m_hpFill = m_ui.AddRect(HP_BAR_LEFT + HP_BAR_W * 0.5f, 0.0f, HP_BAR_W, HP_BAR_H, green);
	Add(m_hpFill);
	// 武装の図解（上から見た機体に、ミサイル・機関砲・フレアの残りを光らせる）。表のすぐ上に、小さく置く
	m_weaponDiagram.Init(m_ui, (TABLE_LEFT + TABLE_RIGHT) * 0.5f, TABLE_BOTTOM + TABLE_STEP * static_cast<float>(ROW_COUNT - 1) + DIAGRAM_GAP);
	// 武器を切り替えた瞬間に、照準の下にも名前を出す
	m_weaponPop = m_ui.AddText(L"", 0.0f, H * 0.085f, hudstyle::PRIMARY, Vector4(0.55f, 1.0f, 0.65f, 0.0f));   // 照準のすぐ上（前は下で、機体に重なっていた）
	m_weaponPop->SetShadow(true, 1.5f, Vector4(0.0f, 0.0f, 0.0f, 0.7f));
	m_weaponPopJp = m_ui.AddText(L"", 0.0f, H * 0.085f - 32.0f, hudstyle::SMALL, Vector4(0.55f, 1.0f, 0.65f, 0.0f));
	m_weaponPopJp->SetShadow(true, 1.5f, Vector4(0.0f, 0.0f, 0.0f, 0.7f));
	// 目的と残りの敵（左上）。何をすれば勝ちかを、戦闘中もいつでも見られるように
	m_objective = AddText(L"", INFO_LEFT, INFO_OBJECTIVE_Y, INFO_OBJECTIVE_SCALE, Vector4(1.0f, 0.85f, 0.35f, 0.95f), 0.0f);
	m_enemy = AddText(L"", INFO_LEFT, INFO_ENEMY_Y, INFO_ENEMY_SCALE, green, 0.0f);

	// 戦闘の始めの案内（照準の下）。数秒で消える
	m_bannerTitle = m_ui.AddText(L"", 0.0f, -H * 0.17f, BANNER_SCALE, Vector4(1.0f, 1.0f, 1.0f, 0.0f));
	m_bannerTitle->SetShadow(true, 2.0f, Vector4(0.0f, 0.0f, 0.0f, 0.8f));
	m_bannerSub = m_ui.AddText(L"", 0.0f, -H * 0.235f, 1.0f, Vector4(1.0f, 0.85f, 0.35f, 0.0f));
	m_bannerSub->SetShadow(true, 2.0f, Vector4(0.0f, 0.0f, 0.0f, 0.8f));

	// 天候の警告（上の中央）
	m_cloudText = AddText(L"", 0.0f, H * 0.31f, 1.0f, Vector4(0.9f, 0.95f, 1.0f, 0.95f), 0.5f);
	m_icingText = AddText(L"", 0.0f, H * 0.262f, 1.0f, Vector4(1.0f, 0.9f, 0.3f, 0.95f), 0.5f);

	// 警告：ミサイルに狙われている（上）・地面が近い／高すぎる（照準の少し上）
	m_missileAlert = AddText(lang::T(L"MISSILE ALERT", L"ミサイル接近"), 0.0f, H * 0.36f, 1.1f, Vector4(1.0f, 0.2f, 0.15f, 1.0f), 0.5f);
	m_groundAlert = AddText(L"", 0.0f, H * 0.21f, 1.2f, Vector4(1.0f, 0.2f, 0.15f, 1.0f), 0.5f);
	m_engineText = AddText(L"", 0.0f, H * 0.155f, 1.0f, Vector4(1.0f, 0.9f, 0.3f, 0.95f), 0.5f);
	// 作戦空域（照準の下）：境目に近い = 橙、外 = 赤く点滅して残りの秒
	m_areaText = AddText(L"", 0.0f, -H * AREA_TEXT_Y, AREA_TEXT_SCALE, Vector4(1.0f, 0.6f, 0.2f, 1.0f), 0.5f);

	// 敵の印（四角の枠と距離・画面の外は縁の矢印）。ロックの枠をこの上に重ねるので、先に作る
	m_markers.Init(m_ui);

	// ロックオンの枠（上・下・左・右の 4 本）と、距離・LOCK の文字
	for (int k = 0; k < MAX_LOCK_BOXES; k++) {
		for (int i = 0; i < 4; i++) m_lockBar[k][i] = m_ui.AddRect(0.0f, 0.0f, 10.0f, 3.0f, Vector4(1.0f, 0.95f, 0.5f, 0.9f));
	}
	m_lockDist = AddText(L"", 0.0f, 0.0f, 0.6f, Vector4(1.0f, 0.95f, 0.5f, 0.9f), 0.5f);
	m_lockText = AddText(L"", 0.0f, 0.0f, 0.8f, Vector4(1.0f, 0.25f, 0.2f, 1.0f), 0.5f);

	// 攻撃が来る方向の矢印（照準のまわり）
	m_threat.Init(m_ui);

	// 撃墜の表示（照準の上）。落としたときだけ、少しの間出す
	// 文字の位置（作業表 No.34）：機体は照準の下に映るので、短く出す知らせは照準の上（STALL・PULL UP の下）にまとめる
	m_killTitle = m_ui.AddText(L"", 0.0f, H * 0.165f, BANNER_SCALE, Vector4(1.0f, 0.85f, 0.35f, 0.0f));
	m_killTitle->SetShadow(true, 2.0f, Vector4(0.0f, 0.0f, 0.0f, 0.8f));
	m_killSub = m_ui.AddText(L"", 0.0f, H * 0.125f, 0.8f, Vector4(1.0f, 1.0f, 1.0f, 0.0f));
	m_killSub->SetShadow(true, 1.5f, Vector4(0.0f, 0.0f, 0.0f, 0.8f));

	// 当たったときのダメージの数字（いちばん手前に出すので、最後に作る）
	m_damage.Init(m_ui);
}

// 戦闘の始めの案内：0.5 秒で出てきて、BANNER_HOLD 秒そのまま、BANNER_FADE 秒で消える。ポーズ中は時間を止めて隠す
void Hud::UpdateBanner(bool alive, float dt)
{
	const float BANNER_IN = 0.5f;
	const float BANNER_HOLD = 3.5f;
	const float BANNER_FADE = 1.0f;
	if (alive) m_bannerTime += dt;
	float a = 0.0f;
	if (m_bannerTime < BANNER_IN)                    a = m_bannerTime / BANNER_IN;
	else if (m_bannerTime < BANNER_IN + BANNER_HOLD) a = 1.0f;
	else                                             a = 1.0f - (m_bannerTime - BANNER_IN - BANNER_HOLD) / BANNER_FADE;
	a = a < 0.0f ? 0.0f : (a > 1.0f ? 1.0f : a);
	const bool show = alive && a > 0.0f;
	m_bannerTitle->visible = show;
	m_bannerSub->visible = show;
	m_bannerTitle->color.w = a;
	m_bannerSub->color.w = a;
}

void Hud::Update(const Aircraft* p, float dt)
{
	m_ui.Update(dt);
	m_time += dt;

	// 言語が変わった（初めて・ポーズで切り替えた・目的を変えた）：決まった文字を書き直す
	if (m_lang != GameSettings::Get().language) {
		m_lang = GameSettings::Get().language;
		m_objective->SetText(lang::T(m_objEn, m_objJa));
		m_bannerTitle->SetText(lang::T(L"MISSION START", L"作戦開始"));
		m_bannerSub->SetText(lang::T(m_bannerEn, m_bannerJa));
		m_cloudText->SetText(lang::T(L"IN CLOUD", L"雲の中"));
	}

	const bool alive = p != nullptr && Aircraft::Exists(p) && !p->IsDead() && !pauseflag::IsPaused();   // ポーズ中は、計器をすべて隠す
	for (ui::UIElement* e : m_base) e->visible = alive;
	HideLock();
	m_cloudText->visible = false;
	m_icingText->visible = false;
	m_missileAlert->visible = false;
	m_groundAlert->visible = false;
	m_engineText->visible = false;
	m_weaponPop->visible = false;
	m_weaponPopJp->visible = false;
	m_damage.Update(p, alive && GameSettings::Get().showDamageNumbers, dt);   // OFF・ポーズ中・撃墜後は出さない
	m_threat.Update(alive ? p : nullptr, alive, dt);                           // 攻撃が来る方向（ポーズ中・撃墜後は出さない）
	m_markers.Update(alive ? p : nullptr, alive);                              // 敵の印
	m_weaponDiagram.Update(alive ? p : nullptr, alive);                        // 武装の図解
	UpdateBanner(alive, dt);
	UpdateKill(alive, dt);
	if (!alive) return;

	wchar_t buf[64];

	// 速度・高度（枠の中は数字だけ。何の数字かは、枠の上に書いてある）
	swprintf_s(buf, L"%4.0f", p->GetSpeed() * 3.6f);   // 速さは m/s で持っているので、時速に直して出す（最高 約 2300 km/h）
	m_speed->SetText(buf);
	swprintf_s(buf, L"THR %3.0f%%", p->GetThrottle() * p->GetEngine().Output() * 100.0f);   // 設定でなく、実際に出ている推力
	m_throttle->SetText(buf);
	swprintf_s(buf, L"%4.0f", p->GetPosition().y);
	m_alt->SetText(buf);

	UpdateWeaponTable(*p);   // 右下の武器の表と HP
	swprintf_s(buf, L"%ls %d", p->GetWeapon().GetName(), p->GetWeapon().GetAmmo());   // いまの種類と、その残り（切り替えたときに、照準の上に出す）

	// 武器を切り替えたら、照準の下に名前を少しの間出す
	const int type = static_cast<int>(p->GetWeapon().GetType());
	if (m_lastWeapon >= 0 && type != m_lastWeapon) {
		m_weaponPop->SetText(buf);
		m_weaponPopJp->SetText(p->GetWeapon().GetSpec().Desc());   // 日本語の短い説明
		m_weaponPopTimer = hudstyle::WEAPON_POP_TIME;
	}
	m_lastWeapon = type;
	if (m_weaponPopTimer > 0.0f) m_weaponPopTimer -= dt;
	const float popAlpha = (std::min)(1.0f, (std::max)(0.0f, m_weaponPopTimer / 0.3f));   // 最後の 0.3 秒で薄れる
	m_weaponPop->color.w = popAlpha;
	m_weaponPopJp->color.w = popAlpha;
	m_weaponPop->visible = m_weaponPopJp->visible = m_weaponPopTimer > 0.0f;

	int enemies = 0;
	for (const Aircraft* a : Aircraft::GetAll()) {
		if (a->GetTeam() == Team::Enemy && !a->IsDead()) enemies++;
	}
	if (enemies > m_enemyTotal) m_enemyTotal = enemies;   // 最初の数を覚える（落ちた機体は一覧から消えることがあるため）
	swprintf_s(buf, lang::T(L"REMAINING %d / %d", L"残り %d / %d"), enemies, m_enemyTotal);
	m_enemy->SetText(m_enemyTotal > 0 ? buf : L"");   // まだ敵が出ていない（チュートリアルの始め）なら出さない


	// 天候の警告
	const WeatherStatus& ws = p->GetWeather();
	if (ws.InCloud()) m_cloudText->visible = true;
	if (ws.Stage() > 0) {
		m_icingText->visible = true;
		swprintf_s(buf, lang::T(L"ICING %d/3", L"着氷 %d/3"), ws.Stage());
		m_icingText->SetText(buf);
		const int s = ws.Stage();
		const float blink = (s >= 2) ? (0.65f + 0.35f * std::sin(m_time * 8.0f)) : 1.0f;   // 段階 2 以上は点滅
		if (s == 1)      m_icingText->color = Vector4(1.0f, 0.9f, 0.3f, blink);
		else if (s == 2) m_icingText->color = Vector4(1.0f, 0.6f, 0.2f, blink);
		else             m_icingText->color = Vector4(1.0f, 0.25f, 0.2f, blink);
	}
	// 高い雲（氷の粒）：入っている間は注意、長く居て機体が傷みはじめたら警告（着氷の表示より優先）
	if (ws.IsHighCloudDamaging()) {
		m_icingText->visible = true;
		m_icingText->SetText(lang::T(L"AIRFRAME DAMAGE - LEAVE CLOUD", L"機体が傷んでいる：雲から出る"));
		m_icingText->color = Vector4(1.0f, 0.25f, 0.2f, 0.65f + 0.35f * std::sin(m_time * 8.0f));
	}
	else if (ws.InHighCloud()) {
		m_icingText->visible = true;
		m_icingText->SetText(lang::T(L"ICE CRYSTALS", L"氷の粒"));
		m_icingText->color = Vector4(1.0f, 0.9f, 0.3f, 0.95f);
	}

	// 作戦空域：境目に近い（橙）・外にいる（赤く点滅と、戻るまでの残りの秒）
	if (m_areaState == 0) {
		m_areaText->visible = false;
	}
	else if (m_areaState == 1) {
		m_areaText->SetText(lang::T(L"APPROACHING MISSION AREA BORDER", L"作戦空域の境界に接近"));
		m_areaText->color = Vector4(1.0f, 0.6f, 0.2f, 1.0f);
	}
	else {
		swprintf_s(buf, lang::T(L"OUTSIDE MISSION AREA - RETURN IN %.1f", L"作戦空域外：%.1f 秒以内に戻れ"), m_areaSeconds);
		m_areaText->SetText(buf);
		m_areaText->color = Vector4(1.0f, 0.2f, 0.15f, 0.55f + 0.45f * std::sin(m_time * 14.0f));
	}

	UpdateWarnings(*p);

	if (!pauseflag::IsPaused()) UpdateLock(*p);   // ポーズ中は、ロックオンの枠・距離・LOCK の表示を出さない
}

// 警告：地面が近い（薄赤＋ALTITUDE LOW／PULL UP）・高すぎる（ALTITUDE HIGH）・ミサイルに狙われている（MISSILE ALERT）
void Hud::UpdateWarnings(const Aircraft& p)
{
	const float blink = 0.55f + 0.45f * std::sin(m_time * 14.0f);

	// 地面（山・町・海）までの高さ。今の向きのまま進んだ先の分も含めて、いちばん低い値で調べる
	const float clearance = GroundField::Get().MinClearanceAhead(p.GetPosition(), p.GetForward(), p.GetSpeed());
	float tint = 0.0f;
	if (clearance < m_groundWarn) {
		float t = 1.0f - clearance / m_groundWarn;      // 近いほど 1 に近い
		t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
		tint = 0.30f * t;
		m_groundAlert->visible = true;
		if (clearance < m_groundDanger) {
			m_groundAlert->SetText(lang::T(L"PULL UP", L"機首を上げろ"));
			m_groundAlert->color = Vector4(1.0f, 0.2f, 0.15f, blink);
			tint *= blink + 0.4f;                                 // 危険なときは、赤も点滅
		}
		else if (flightmodel::IsStalling(p.GetSpeed(), p.GetPosition().y)) {
			m_groundAlert->SetText(lang::T(L"STALL", L"失速"));                         // PULL UP の次に優先
			m_groundAlert->color = Vector4(1.0f, 0.2f, 0.15f, blink);
		}
		else {
			m_groundAlert->SetText(lang::T(L"ALTITUDE LOW", L"高度が低い"));
			m_groundAlert->color = Vector4(1.0f, 0.6f, 0.2f, 1.0f);
		}
	}
	else if (flightmodel::IsStalling(p.GetSpeed(), p.GetPosition().y)) {   // 高いほど、失速する速さが上がる
		m_groundAlert->SetText(lang::T(L"STALL", L"失速"));
		m_groundAlert->color = Vector4(1.0f, 0.2f, 0.15f, blink);
		m_groundAlert->visible = true;
	}
	else if (p.GetPosition().y > altitude::WARN_HIGH) {
		m_groundAlert->SetText(lang::T(L"ALTITUDE HIGH", L"高度が高すぎる"));
		m_groundAlert->color = Vector4(1.0f, 0.6f, 0.2f, 1.0f);
		m_groundAlert->visible = true;
	}
	m_groundTint->color = Vector4(1.0f, 0.1f, 0.1f, tint);

	// 自分を狙っているミサイルがあるか
	bool targeted = false;
	QueryGOs<Missile>("missile", [&](Missile* m) {
		if (m->GetTarget() == &p) targeted = true;
		return true;
	});
	if (targeted) {
		m_missileAlert->SetText(lang::T(L"MISSILE ALERT", L"ミサイル接近"));
		m_missileAlert->color = Vector4(1.0f, 0.2f, 0.15f, blink);
		m_missileAlert->visible = true;
	}
	else if (WeaponSystem::FindLockThreat(p) == WeaponSystem::LockThreat::Locked) {
		// ミサイルはまだ来ていないが、敵にロックされている（AI は少し待ってから撃つ）。いまのうちに、よける準備
		const float fast = 0.55f + 0.45f * std::sin(m_time * 22.0f);
		m_missileAlert->SetText(lang::T(L"LOCKED", L"敵にロックされた"));
		m_missileAlert->color = Vector4(1.0f, 0.55f, 0.1f, fast);
		m_missileAlert->visible = true;
	}

	// エンジンのフレームアウト（高い所で遅い）：止まりかけ → 止まった（降りろ）→ かけ直し中
	const EngineFlameout& engine = p.GetEngine();
	if (engine.IsFlamedOut()) {
		wchar_t text[64];
		if (engine.CanRelightIfLower()) swprintf_s(text, lang::T(L"FLAMEOUT - DESCEND BELOW %.0f", L"エンジン停止：%.0f m より下へ"), altitude::RELIGHT_ALT);
		else                            swprintf_s(text, L"%ls", lang::T(L"FLAMEOUT", L"エンジン停止"));
		m_engineText->SetText(text);
		m_engineText->color = Vector4(1.0f, 0.2f, 0.15f, blink);
		m_engineText->visible = true;
	}
	else if (engine.IsStarving()) {
		m_engineText->SetText(lang::T(L"ENGINE STALL - SPEED UP", L"エンジン不調：速度を上げる"));
		m_engineText->color = Vector4(1.0f, 0.9f, 0.3f, 0.95f);
		m_engineText->visible = true;
	}
	else if (engine.IsRelighting()) {
		m_engineText->SetText(lang::T(L"ENGINE RELIGHT", L"エンジン再始動"));
		m_engineText->color = Vector4(0.55f, 1.0f, 0.65f, 0.95f);
		m_engineText->visible = true;
	}
}

void Hud::UpdateLock(const Aircraft& p)
{
	const WeaponSystem& w = p.GetWeapon();
	const int maxBoxes = MAX_LOCK_BOXES;   // static constexpr を参照渡しにすると、C++14 ではリンクエラーになるので、いったんコピーする
	const int count = (std::min)(w.GetLockCount(), maxBoxes);

	// 捉えている全員に枠を出す。距離と LOCK の文字は、いちばん正面の相手（0 番）にだけ
	for (int i = 0; i < count; i++) {
		float sx, sy, half;
		Vector4 col;
		if (!DrawLockBox(p, i, sx, sy, half, col) || i != 0) continue;

		wchar_t buf[32];
		swprintf_s(buf, L"%.0f m", (w.GetLockTarget(0)->GetPosition() - p.GetPosition()).Length());
		m_lockDist->SetText(buf);
		m_lockDist->pos = { sx, sy - half - 26.0f };
		m_lockDist->color = col;
		m_lockDist->visible = true;

		if (w.IsLocked()) {
			const int locked = w.GetLockedCount();
			if (locked >= 2) swprintf_s(buf, L"LOCK x%d", locked);   // MLM：何機ロックできたか
			else             swprintf_s(buf, L"%ls", L"LOCK");
			m_lockText->SetText(buf);
			m_lockText->pos = { sx, sy + half + 28.0f };
			m_lockText->color = Vector4(1.0f, 0.25f, 0.2f, col.w);
			m_lockText->visible = true;
		}
	}
}

bool Hud::DrawLockBox(const Aircraft& p, int i, float& outX, float& outY, float& outHalf, Vector4& outColor)
{
	const WeaponSystem& w = p.GetWeapon();
	const Aircraft* t = w.GetLockTarget(i);
	if (t == nullptr) return false;

	// ワールド座標 → 画面座標（クリップ空間を w で割って、画面の半分の大きさをかける）
	const Vector3 tp = t->GetPosition();
	Vector4 c(tp.x, tp.y, tp.z, 1.0f);
	g_camera3D->GetViewProjectionMatrix().Apply(c);
	if (c.w <= 0.001f) return false;                // 後ろにいる
	const float W = static_cast<float>(FRAME_BUFFER_W);
	const float H = static_cast<float>(FRAME_BUFFER_H);
	const float sx = c.x / c.w * W * 0.5f;
	const float sy = c.y / c.w * H * 0.5f;
	if (sx < -W * 0.5f || sx > W * 0.5f || sy < -H * 0.5f || sy > H * 0.5f) return false;   // 画面の外

	const float progress = w.GetLockProgress(i);
	const bool locked = w.IsLockedAt(i);
	const float sizeMul = (i == 0) ? 1.0f : 0.7f;              // 2 番目からは、少し小さい枠
	const float half = (110.0f - 55.0f * progress) * sizeMul;  // ロックが進むと、枠が縮む
	const float len = half * 2.0f + 3.0f;

	// ロック完了で赤く点滅、途中は黄色
	Vector4 col(1.0f, 0.95f, 0.5f, 0.9f);
	if (locked) col = Vector4(1.0f, 0.2f, 0.2f, 0.6f + 0.4f * std::sin(m_time * 14.0f));

	ui::UIRect** bar = m_lockBar[i];
	bar[0]->pos = { sx, sy + half };  bar[0]->w = len;  bar[0]->h = 3.0f;
	bar[1]->pos = { sx, sy - half };  bar[1]->w = len;  bar[1]->h = 3.0f;
	bar[2]->pos = { sx - half, sy };  bar[2]->w = 3.0f; bar[2]->h = len;
	bar[3]->pos = { sx + half, sy };  bar[3]->w = 3.0f; bar[3]->h = len;
	for (int k = 0; k < 4; k++) { bar[k]->color = col; bar[k]->visible = true; }

	outX = sx; outY = sy; outHalf = half; outColor = col;
	return true;
}

void Hud::HideLock()
{
	for (int k = 0; k < MAX_LOCK_BOXES; k++) {
		for (int i = 0; i < 4; i++) m_lockBar[k][i]->visible = false;
	}
	m_lockDist->visible = false;
	m_lockText->visible = false;
}

namespace {
	const float KILL_SHOW = 2.2f;   // 撃墜の表示を出す秒
	const float KILL_FADE = 0.5f;   // そのうち、最後に薄れていく秒
}

void Hud::OnEnemyDowned(bool byPlayer)
{
	if (m_killTitle == nullptr) return;   // まだ Init 前（ロード中）
	int remaining = 0;
	for (const Aircraft* a : Aircraft::GetAll()) {
		if (a->GetTeam() == Team::Enemy && !a->IsDead()) remaining++;
	}
	m_killTitle->SetText(byPlayer ? lang::T(L"DESTROYED", L"撃墜") : lang::T(L"ENEMY DOWN", L"味方が撃墜"));   // 味方が落としたときは、控えめに
	const float scale = byPlayer ? 1.5f : 1.1f;
	m_killTitle->scale = scale * 0.6f;   // 小さく出して、はずみながら大きくする
	wchar_t buf[48];
	if (remaining == 0)      swprintf_s(buf, L"%ls", lang::T(L"ALL ENEMIES DOWN", L"全機撃墜"));
	else if (remaining == 1) swprintf_s(buf, L"%ls", lang::T(L"1 ENEMY REMAINING", L"残り 1 機"));
	else                     swprintf_s(buf, lang::T(L"%d ENEMIES REMAINING", L"残り %d 機"), remaining);
	m_killSub->SetText(buf);
	m_killTimer = KILL_SHOW;
	m_ui.ScaleTo(m_killTitle, scale, 0.25f, ui::Ease::OutBack);   // 少しはずんで出る
	if (byPlayer) SoundManager::Get().PlaySE(snd::Id::SeLockDone, 1.0f, 0.75f);   // 撃墜の音（ロック完了の音を、低くして使う）
}

void Hud::UpdateKill(bool alive, float dt)
{
	if (m_killTimer > 0.0f && !pauseflag::IsPaused()) m_killTimer -= dt;
	const float a = (alive && m_killTimer > 0.0f) ? (std::min)(1.0f, m_killTimer / KILL_FADE) : 0.0f;
	m_killTitle->color.w = a;
	m_killSub->color.w = a;
	m_killTitle->visible = m_killSub->visible = a > 0.0f;
}

ui::UIText* Hud::AddText(const wchar_t* text, float x, float y, float scale, const Vector4& color, float pivotX)
{
	ui::UIText* t = m_ui.AddText(text, x, y, scale, color);
	t->SetPivot(pivotX, 0.5f);
	t->SetShadow(true, 1.5f, Vector4(0.0f, 0.0f, 0.0f, 0.7f));
	Add(t);
	return t;
}
