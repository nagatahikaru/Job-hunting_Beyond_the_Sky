#include "stdafx.h"
#include "VolumeTest.h"
#include "../GameLoop/GameLoop.h"
#include "../../SoundManager/SoundManager.h"
#include "../../Object/GameSettings.h"

namespace {
	const float STEP = 0.05f;            // 1 回の変化量

	// 行ごとの見本の音（左右を離したときに、新しい音量で鳴らす）。音を変えたいときは、ここを書き換える
	//   全体：決定音（BGM と風も流れているので一緒に聞ける）／BGM：流れている曲で聞く（鳴らさない）
	//   効果音：ミサイルの発射音と爆発音／音声：短い無線の声
	struct Sample { snd::Id first; snd::Id second; bool hasFirst; bool hasSecond; };
	const Sample SAMPLES[] = {
		{ snd::Id::SeDecide,        snd::Id::SeDecide,    true,  false },   // 全体
		{ snd::Id::SeDecide,        snd::Id::SeDecide,    false, false },   // BGM
		{ snd::Id::SeMissileLaunch, snd::Id::SeExplosion, true,  true },    // 効果音
		{ snd::Id::VoiceKill,       snd::Id::VoiceKill,   true,  false },   // 音声（無線）
	};
	const float VOICE_WAIT = 2.5f;       // 声を続けて鳴らさない秒（「撃墜確認、いい腕だ」が言い終わるくらい）
}

bool VolumeTest::Start()
{
	SoundManager& sm = SoundManager::Get();

	// 調整する値（SoundManager の中の値をそのまま指す）
	m_rows[0].value = &sm.MasterVolume();
	m_rows[1].value = &sm.CategoryVolume(snd::Category::Bgm);
	m_rows[2].value = &sm.CategoryVolume(snd::Category::Se);
	m_rows[3].value = &sm.CategoryVolume(snd::Category::Voice);
	return true;
}

void VolumeTest::Update()
{
	const float dt = g_gameTime->GetFrameDeltaTime();
	m_inputLock -= dt;
	m_repeat -= dt;
	m_voiceWait -= dt;
	m_nav.Update(dt);
	if (m_inputLock > 0.0f) m_nav.Reset();   // 入った直後は、前の画面の長押しで動かない
	SoundManager& sm = SoundManager::Get();

	// 風の音を鳴らしたまま、効果音（風・雨・エンジンを含む）の大きさを聞き比べられるようにする
	sm.SetWeather(0.6f, 0.0f);

	if (m_inputLock <= 0.0f) {
		// 項目を選ぶ
		const int all = VolumeUI::ALL_ROWS;   // 音量の行と、言語の行
		// 項目を選ぶ（長押しで送り続ける。十字キー・左スティックどちらでも）
		if (m_nav.Fired(MenuRepeat::Down)) { m_selected = (m_selected + 1) % all; sm.PlaySE(snd::Id::SeCursor); }
		if (m_nav.Fired(MenuRepeat::Up))   { m_selected = (m_selected + all - 1) % all; sm.PlaySE(snd::Id::SeCursor); }

		// 音量を変える（最初の 1 回のあと、少し待ってから連続）
		float dir = 0.0f;
		if (g_pad[0]->IsPress(enButtonRight)) dir = 1.0f;
		if (g_pad[0]->IsPress(enButtonLeft))  dir = -1.0f;
		if (m_selected == VolumeUI::LANG_ROW) {
			// 言語：左右で、日本語 ⇔ English（長押しで送り続ける。保存して、次の起動でも使う）
			if (m_nav.Fired(MenuRepeat::Right) || m_nav.Fired(MenuRepeat::Left)) {
				GameSettings& gs = GameSettings::Get();
				gs.language = (gs.language == GameSettings::LANGUAGE_JA) ? GameSettings::LANGUAGE_EN : GameSettings::LANGUAGE_JA;
				gs.Save();
				sm.PlaySE(snd::Id::SeCursor);
			}
		}
		else if (m_selected == VolumeUI::TAKEOFF_ROW) {
			// 出撃の演出：左右で ON ⇔ OFF（保存して、次の出撃から使う）
			if (m_nav.Fired(MenuRepeat::Right) || m_nav.Fired(MenuRepeat::Left)) {
				GameSettings& gs = GameSettings::Get();
				gs.takeoffScene = !gs.takeoffScene;
				gs.Save();
				sm.PlaySE(snd::Id::SeCursor);
			}
		}
		else if (m_selected == VolumeUI::RESET_ROW) {
			// 初期の音量に戻す（言語はそのまま。保存は、B で戻るとき）
			if (g_pad[0]->IsTrigger(enButtonA)) {
				sm.ResetVolumes();
				sm.PlaySE(snd::Id::SeDecide);
			}
		}
		else if (dir != 0.0f) {
			const bool first = g_pad[0]->IsTrigger(enButtonRight) || g_pad[0]->IsTrigger(enButtonLeft);
			if (first || m_repeat <= 0.0f) {
				float& v = *m_rows[m_selected].value;
				v = (std::min)(1.0f, (std::max)(0.0f, v + dir * STEP));
				m_repeat = first ? 0.35f : 0.06f;
				sm.PlaySE(snd::Id::SeCursor);   // 1 段ごとの短い音
				m_changing = true;
			}
		}

		// 左右を離した：変え終わった音量で、その行の見本の音を鳴らす
		if (m_changing && dir == 0.0f) {
			m_changing = false;
			if (m_selected < ROWS) PlaySample(m_selected);
		}
		if (g_pad[0]->IsTrigger(enButtonB)) { Leave(); return; }
	}

	// 見た目を、いまの音量に合わせる
	if (m_ui) {
		float values[ROWS];
		for (int i = 0; i < ROWS; i++) values[i] = *m_rows[i].value;
		m_ui->Refresh(m_selected, values);
	}
}

void VolumeTest::PlaySample(int row)
{
	SoundManager& sm = SoundManager::Get();
	const Sample& s = SAMPLES[row];
	if (s.hasFirst && s.first >= snd::Id::VoiceStart) {   // 声：前の声が鳴っている間は、重ねない
		if (m_voiceWait > 0.0f) return;
		m_voiceWait = VOICE_WAIT;
	}
	if (s.hasFirst)  sm.PlaySE(s.first);
	if (s.hasSecond) sm.PlaySE(s.second);
}

void VolumeTest::Leave()
{
	SoundManager& sm = SoundManager::Get();
	sm.SaveSettings();       // 次に起動したときも、この音量にする
	sm.StopLoops();          // 試しに鳴らしていた風を止める
	sm.PlaySE(snd::Id::SeDecide);
	if (GameLoop* loop = GameLoop::Find()) loop->RequestScene(SceneId::Title);   // タイトルへ（GameLoop が頼みを受けて切り替える。つなぎのロードを挟む）
}
