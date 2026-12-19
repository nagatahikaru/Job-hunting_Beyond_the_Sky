#include "stdafx.h"
#include "TitleUI.h"
#include <cstdio>
#include <cstring>
#include "../../Lang.h"

using ui::Ease;

namespace {
	// 題字と副題は、表示する大きさぴったりで描いた画像を使う（フォントの字を引き伸ばすと、ふちがガタつくため）。
	// 画像は、書体と同じ決まりで make_title.ps1 が作る。ふちどりも画像に入っている
	const char* TITLE_MAIN = "BEYOND THE SKY";                        // 1 文字 = 1 枚（B.dds、E.dds、…）
	const char* TITLE_LETTER_PATH = "Assets/sprite/title/%c.dds";
	const char* TITLE_SUB_PATH = "Assets/sprite/title/sub.dds";       // - GRADUATION PROJECT -

	// ---- 配置（後ろの機体に重ならないように、文字は上と下へ寄せる）----
	const float SUB_Y = 270.0f;           // 副題（題字の上）
	const float SUB_RISE = 20.0f;         // 副題が下から上がってくる量
	const float LINE_Y = 80.0f;           // 区切りの線（題字のすぐ下）
	const float PRESS_Y = -460.0f;        // 「PRESS A BUTTON」（下の黒帯の中）

	// ---- 題字 ----
	const float TITLE_Y = 130.0f;
	const float LETTER_PITCH = 72.0f;     // 文字の間隔
	const float SPREAD = 1.6f;            // 最初に、間隔を何倍に広げておくか
	const float LETTER_START = 0.5f;      // 1 文字目が動きはじめる秒
	const float LETTER_DELAY = 0.04f;     // 1 文字ごとのずれ
	const float LETTER_TIME = 1.2f;       // 1 文字が詰まるのにかける秒

	// ---- 光 ----
	const float SHINE_X = 600.0f;         // 光の線が走る範囲（±）
	const float SHINE_TIME = 0.6f;
	const float FLASH_ALPHA = 0.3f;
}

// きっかけの表。同じ部品への FadeTo は後のもので上書きされるので、「光らせて、戻す」は時刻で分けて頼む
const TitleUI::Cue TitleUI::CUES[] = {
	{ 2.0f, &TitleUI::StartShine },
	{ 2.3f, &TitleUI::StartFlash },
	{ 2.4f, &TitleUI::EndFlash },
	{ 2.4f, &TitleUI::EndShine },
};
const int TitleUI::CUE_COUNT = static_cast<int>(sizeof(TitleUI::CUES) / sizeof(TitleUI::CUES[0]));

void TitleUI::OnBuild()
{
	// 後ろの空が見えるように、少しだけ暗くする
	m_ui.AddScreen({ 0.02f, 0.04f, 0.10f, 0.15f });

	// 上下の黒い帯（高さ 150）：画面の外から滑り込む（映画のような黒帯）
	auto* top = m_ui.AddRect(0.0f, 615.0f, 1920.0f, 150.0f, { 0.0f, 0.0f, 0.0f, 0.85f });
	m_ui.MoveTo(top, 0.0f, 465.0f, 0.9f, Ease::OutCubic);
	auto* bottom = m_ui.AddRect(0.0f, -615.0f, 1920.0f, 150.0f, { 0.0f, 0.0f, 0.0f, 0.85f });
	m_ui.MoveTo(bottom, 0.0f, -465.0f, 0.9f, Ease::OutCubic);

	// 区切りの線：中心から左右に伸びる
	auto* line = m_ui.AddRect(0.0f, LINE_Y, 0.0f, 3.0f, { 0.85f, 0.92f, 1.0f, 0.9f });
	m_ui.SizeTo(line, 1152.0f, 3.0f, 0.8f, Ease::OutCubic, 0.7f);

	BuildTitle();

	// 光の線（はじめは透明。StartShine で走る）
	m_shine = m_ui.AddRect(-SHINE_X, TITLE_Y, 10.0f, 150.0f, { 1.0f, 1.0f, 1.0f, 0.0f });
	m_shine->rotationDeg = -20.0f;

	// サブタイトル：線のあとで、題字の上に、下から出てくる
	auto* sub = m_ui.AddImage(TITLE_SUB_PATH, 0.0f, SUB_Y - SUB_RISE, 0.0f, 0.0f, { 0.85f, 0.92f, 1.0f, 0.0f });
	m_ui.MoveTo(sub, 0.0f, SUB_Y, 0.8f, Ease::OutCubic, 1.6f);
	m_ui.FadeTo(sub, 1.0f, 0.8f, Ease::OutCubic, 1.6f);

	// 「PRESS A BUTTON」：最後に現れて、ゆっくり点滅
	auto* press = m_ui.AddText(lang::T(L"PRESS A BUTTON", L"ボタンを押してください"), 0.0f, PRESS_Y, 1.0f, { 1.0f, 1.0f, 1.0f, 0.0f });
	press->SetShadow(true, 2.0f, { 0.0f, 0.0f, 0.0f, 0.8f });
	m_ui.FadeTo(press, 1.0f, 0.6f, Ease::Linear, 2.6f);
	m_ui.Blink(press, 1.4f, 0.35f, 1.0f);

	// 音量調整への入口（右下に小さく）
	auto* vol = m_ui.AddText(lang::T(L"X : SETTINGS", L"X：音量・言語・演出"), 740.0f, -500.0f, 0.7f, { 0.85f, 0.92f, 1.0f, 0.0f });
	m_ui.FadeTo(vol, 0.8f, 0.6f, Ease::Linear, 2.6f);

	// 一瞬の光（はじめは透明。StartFlash で光る）
	m_flash = m_ui.AddScreen({ 1.0f, 1.0f, 1.0f, 0.0f });
}

void TitleUI::BuildTitle()
{
	const int count = static_cast<int>(std::strlen(TITLE_MAIN));
	for (int i = 0; i < count; i++) {
		if (TITLE_MAIN[i] == ' ') continue;                // 空白は、間だけ空ける
		char path[64];
		sprintf_s(path, TITLE_LETTER_PATH, TITLE_MAIN[i]);
		const float x = (i - (count - 1) * 0.5f) * LETTER_PITCH;
		const float delay = LETTER_START + i * LETTER_DELAY;
		auto* t = m_ui.AddImage(path, x * SPREAD, TITLE_Y, 0.0f, 0.0f, { 1.0f, 1.0f, 1.0f, 0.0f });   // 大きさは画像のまま（引き伸ばさない）
		m_ui.MoveTo(t, x, TITLE_Y, LETTER_TIME, Ease::OutCubic, delay);
		m_ui.FadeTo(t, 1.0f, LETTER_TIME, Ease::OutCubic, delay);
	}
}

void TitleUI::OnUpdate(float dt)
{
	m_time += dt;
	while (m_nextCue < CUE_COUNT && m_time >= CUES[m_nextCue].time) {
		(this->*CUES[m_nextCue].action)();
		m_nextCue++;
	}
}

void TitleUI::StartShine()
{
	m_shine->color.w = 0.8f;
	m_ui.MoveTo(m_shine, SHINE_X, TITLE_Y, SHINE_TIME, Ease::InOutCubic);
}

void TitleUI::EndShine()
{
	m_ui.FadeTo(m_shine, 0.0f, 0.2f);
}

void TitleUI::StartFlash()
{
	m_ui.FadeTo(m_flash, FLASH_ALPHA, 0.1f);
}

void TitleUI::EndFlash()
{
	m_ui.FadeTo(m_flash, 0.0f, 0.5f, Ease::OutCubic);
}
