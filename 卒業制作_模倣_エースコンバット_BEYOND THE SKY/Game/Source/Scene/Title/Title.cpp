#include "stdafx.h"
#include "Title.h"
#include "TitleBackground.h"
#include "../GameLoop/GameLoop.h"
#include "../../UI/SceneUI/SceneUI.h"
#include "../../SoundManager/SoundManager.h"

namespace {
	const float LEAVE_TIME = 0.6f;                                 // 押してから、ゲームへ移るまで（後ろの空が無いとき）
	// 飛び去る演出（ミッション選択へ移るとき）：文字を消す → 機体が飛び去り、カメラが後ろへ回り込む → 暗くする
	const float DEPART_TIME = 3.2f;          // 押してから、次の画面へ移るまで
	const float TEXT_HIDE_TIME = 0.4f;       // タイトルの文字を消す秒
	const float DEPART_FADE_TIME = 0.6f;     // 最後に暗くする秒
}

bool Title::Start()
{
	// BGM は GameLoop が画面ごとに切り替える（GameLoop.cpp の SceneBgm の表）
	return true;
}

void Title::Update()
{
	const float dt = g_gameTime->GetFrameDeltaTime();
	m_inputLock -= dt;

	if (m_leaving) {
		m_leaveTimer -= dt;
		if (!m_fading && m_leaveTimer <= DEPART_FADE_TIME) {   // 飛び去る演出の最後に、暗くする
			m_fading = true;
			if (m_ui) m_ui->FadeOut(DEPART_FADE_TIME * 0.9f);
		}
		if (m_leaveTimer <= 0.0f) {
			// 次の画面は GameLoop に頼む（この画面を消すのも、次の画面を作るのも GameLoop の役目）
			if (GameLoop* loop = GameLoop::Find()) loop->RequestScene(m_toVolume ? SceneId::Volume : SceneId::MissionSelect);
		}
		return;
	}

	if (m_inputLock <= 0.0f && g_pad[0]->IsTrigger(enButtonX)) {      // 音量調整へ
		m_leaving = true;
		m_toVolume = true;
		m_leaveTimer = 0.35f;
		m_fading = true;
		SoundManager::Get().PlaySE(snd::Id::SeDecide);
		if (m_ui) m_ui->FadeOut(0.3f);
		return;
	}
	if (m_inputLock <= 0.0f && g_pad[0]->IsTrigger(enButtonA)) {
		m_leaving = true;
		SoundManager::Get().PlaySE(snd::Id::SeDecide);
		if (m_background) {
			// 機体が飛び去り、カメラが後ろへ回り込んで見送る。文字だけ先に消し、最後に暗くする
			m_background->BeginDeparture();
			SoundManager::Get().PlaySE(snd::Id::SeMissileLaunch);   // 加速の音の代わり
			if (m_ui) m_ui->HideContents(TEXT_HIDE_TIME);
			m_leaveTimer = DEPART_TIME;
		}
		else {
			m_fading = true;
			m_leaveTimer = LEAVE_TIME;
			if (m_ui) m_ui->FadeOut(LEAVE_TIME * 0.9f);   // 暗くなってから、ゲームへ
		}
	}
}
