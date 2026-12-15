//#include "stdafx.h"
//#include "Result.h"
//#include "imgui.h"
//#include "../Title/Title.h"
//
//bool Result::Start()
//{
//	return true;
//}
//
//void Result::Update()
//{
//	m_inputLock -= g_gameTime->GetFrameDeltaTime();
//
//	ImGui::Begin("Result");
//	ImGui::Text(m_isWin ? "MISSION COMPLETE" : "MISSION FAILED");
//	ImGui::Text("Press A to return to title");
//	ImGui::End();
//
//	if (m_inputLock <= 0.0f && g_pad[0]->IsTrigger(enButtonA)) {
//		NewGO<Title>(0, "title");
//		DeleteGO(this);
//	}
//}
