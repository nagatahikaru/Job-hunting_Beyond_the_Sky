#include "stdafx.h"
#include "system/system.h"
#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx12.h"

#include<InitGUID.h>
#include<dxgidebug.h>

#include "Source/Scene/GameLoop/GameLoop.h"
#include "Source/Debug/FrameProfiler.h"   // FPS の調査：処理ごとの時間を測る



void ReportLiveObjects()
{
	IDXGIDebug* pDxgiDebug;

	typedef HRESULT(__stdcall* fPtr)(const IID&, void**);
	HMODULE hDll = GetModuleHandleW(L"dxgidebug.dll");
	fPtr DXGIGetDebugInterface = (fPtr)GetProcAddress(hDll, "DXGIGetDebugInterface");

	DXGIGetDebugInterface(__uuidof(IDXGIDebug), (void**)&pDxgiDebug);

	pDxgiDebug->ReportLiveObjects(DXGI_DEBUG_D3D12, DXGI_DEBUG_RLO_DETAIL);
}

///////////////////////////////////////////////////////////////////
// Windows application entry point.
///////////////////////////////////////////////////////////////////
int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPWSTR lpCmdLine, int nCmdShow)
{
	// Initialize the game (window + K2EngineLow).
	InitGame(hInstance, hPrevInstance, lpCmdLine, nCmdShow, TEXT("Game"));//ウィンドウと K2EngineLow を初期化
	//////////////////////////////////////
	// Write your own start-up code from here.
	//////////////////////////////////////

	// Create render targets once (not per scene)
	RenderingEngine::GetInstance().StartRenderTarget();

	// Create the game loop (scene manager).
	NewGO<GameLoop>(0, "gameLoop");   // 画面の切り替えを管理する（最初の画面はタイトル）

	//////////////////////////////////////
	// End of start-up code.
	//////////////////////////////////////

	// Game loop.
	while (DispatchWindowMessage())//ゲームループ
	{
		// Drive one frame of the low-level engine yourself.
		// (K2Engine used to hide this behind K2Engine::Execute().)
		g_engine->BeginFrame();     // フレーム開始（画面を灰色でクリア）
		ImGui_ImplDX12_NewFrame();
		ImGui_ImplWin32_NewFrame();
		ImGui::NewFrame();
		{ ProfScope ps(prof::Id::Update); g_engine->ExecuteUpdate(); }  // 全ゲームオブジェクトの Update を呼ぶ
		{ ProfScope ps(prof::Id::Render); g_engine->ExecuteRender(); }  // 全ゲームオブジェクトの Render を呼ぶ
		{ ProfScope ps(prof::Id::Engine); RenderingEngine::GetInstance().Execute(g_graphicsEngine->GetRenderContext()); }   prof::AddRenderStats();   // 描画のパスごとの時間と、描いた数
		{ ProfScope ps(prof::Id::ImGui);
		ImGui::Render();
		auto* cmdList = g_graphicsEngine->GetCommandList();
		cmdList->SetDescriptorHeaps(1, &g_imguiSrvHeap);
		ImGui_ImplDX12_RenderDrawData(ImGui::GetDrawData(), cmdList);
		}
		{ ProfScope ps(prof::Id::Present); g_engine->EndFrame(); }       // フレーム終了（画面に表示）
		prof::EndFrame();   // 1 秒ごとに、処理ごとの時間を出す（FPS の調査）
	}

	// Shut down.
	FinalizeGame();

#ifdef _DEBUG
	ReportLiveObjects();
#endif // _DEBUG
	return 0;
}
