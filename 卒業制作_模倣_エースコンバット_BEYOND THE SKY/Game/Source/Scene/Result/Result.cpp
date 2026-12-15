#include "stdafx.h"
#include "Result.h"
#include "../GameLoop/GameLoop.h"
#include "../../UI/SceneUI/SceneUI.h"
#include "../../SoundManager/SoundManager.h"

namespace {
	const float LEAVE_TIME = 0.5f;
}

bool Result::Start()
{
	// 勝ち負けの BGM は GameLoop が画面ごとに切り替える（GameLoop.cpp の SceneBgm の表）
	return true;
}

void Result::Update()
{
	const float dt = g_gameTime->GetFrameDeltaTime();
	m_inputLock -= dt;

	if (m_leaving) {
		m_leaveTimer -= dt;
		if (m_leaveTimer <= 0.0f) {
			SoundManager::Get().PlaySE(snd::Id::SeDecide);
			if (GameLoop* loop = GameLoop::Find()) loop->RequestScene(SceneId::MissionSelect);   // ミッション選択へ（クリアでも失敗でも。前に選んだミッションから始まる）
		}
		return;
	}

	if (m_inputLock <= 0.0f && g_pad[0]->IsTrigger(enButtonA)) {
		m_leaving = true;
		m_leaveTimer = LEAVE_TIME;
		if (m_ui) m_ui->FadeOut(LEAVE_TIME * 0.9f);
	}
}
