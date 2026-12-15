#include "stdafx.h"
#include "system.h"
#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx12.h"

HWND			g_hWnd = NULL;				// Window handle.

// The one and only low-level engine instance.
// K2EngineLow::Init() sets the global g_engine to point at this object,
// so after InitGame() you can drive the frame with g_engine->BeginFrame() etc.
static K2EngineLow* g_k2EngineLow = nullptr;

// system.cpp のグローバル変数として
ID3D12DescriptorHeap* g_imguiSrvHeap = nullptr;

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT mag, WPARAM wParam, LPARAM lParam);

///////////////////////////////////////////////////////////////////
// Window message procedure.
///////////////////////////////////////////////////////////////////
LRESULT CALLBACK MsgProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{	
	if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
	{
		return true;
	}
	switch (msg)
	{
	case WM_DESTROY:
		PostQuitMessage(0);
		return 0;
	default:
		return DefWindowProc(hWnd, msg, wParam, lParam);
	}
}

///////////////////////////////////////////////////////////////////
// Create the application window.
///////////////////////////////////////////////////////////////////
void InitWindow(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPWSTR lpCmdLine, int nCmdShow, const TCHAR* appName)
{
	WNDCLASSEX wc =
	{
		sizeof(WNDCLASSEX),
		CS_CLASSDC,
		MsgProc,
		0,
		0,
		GetModuleHandle(NULL),
		NULL,
		NULL,
		NULL,
		NULL,
		appName,
		NULL
	};
	RegisterClassEx(&wc);

	g_hWnd = CreateWindow(
		appName,
		appName,
		WS_OVERLAPPEDWINDOW,
		0,
		0,
		FRAME_BUFFER_W,
		FRAME_BUFFER_H,
		NULL,
		NULL,
		hInstance,
		NULL
	);

	ShowWindow(g_hWnd, nCmdShow);
}

// Initialize the game.
void InitGame(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPWSTR lpCmdLine, int nCmdShow, const TCHAR* appName)
{
	// Create the window.
	InitWindow(hInstance, hPrevInstance, lpCmdLine, nCmdShow, appName);

	// Create the low-level engine.
	g_k2EngineLow = new K2EngineLow;

	// We do NOT use ray tracing in this template, but GraphicsEngine::Init still
	// initializes the ray tracing engine, so hand it a tiny dummy resource
	// (a valid pointer with a non-zero size) to keep the internal buffers happy.
	static int dummyExpandShaderResource = 0;
	raytracing::InitData raytracingInitData;
	raytracingInitData.m_expandShaderResource = &dummyExpandShaderResource;
	raytracingInitData.m_expandShaderResourceSize = sizeof(dummyExpandShaderResource);

	g_k2EngineLow->Init(g_hWnd, FRAME_BUFFER_W, FRAME_BUFFER_H, raytracingInitData);

	// Give the 3D camera a sensible default position so that anything you draw
	// later shows up on screen. Change this freely once you have your own camera.
	g_camera3D->SetPosition({ 0.0f, 100.0f, -200.0f });
	g_camera3D->SetTarget({ 0.0f, 50.0f, 0.0f });

	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGui::StyleColorsDark();//見た目のテーマ（お好みで）

	ImGui_ImplWin32_Init(g_hWnd);//ウィンドウハンドルはsystem.cppがもっている。

	D3D12_DESCRIPTOR_HEAP_DESC desc = {};
	desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;

	desc.NumDescriptors = 64;

	desc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;

	g_graphicsEngine->GetD3DDevice()->CreateDescriptorHeap(&desc, IID_PPV_ARGS(&g_imguiSrvHeap));

	ImGui_ImplDX12_InitInfo info = {};
	info.Device = g_graphicsEngine->GetD3DDevice();
	info.CommandQueue = g_graphicsEngine->GetCommandQueue();
	info.NumFramesInFlight = 2;
	info.RTVFormat = DXGI_FORMAT_R8G8B8A8_UNORM;



	info.SrvDescriptorAllocFn = [](ImGui_ImplDX12_InitInfo* info, D3D12_CPU_DESCRIPTOR_HANDLE* out_cpu_desc_handle, D3D12_GPU_DESCRIPTOR_HANDLE* out_gpu_desc_handle) {
		static UINT descriptorIndex = 0;
		UINT descriptorSize = info->Device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
		out_cpu_desc_handle->ptr = g_imguiSrvHeap->GetCPUDescriptorHandleForHeapStart().ptr + descriptorIndex * descriptorSize;
		out_gpu_desc_handle->ptr = g_imguiSrvHeap->GetGPUDescriptorHandleForHeapStart().ptr + descriptorIndex * descriptorSize;
		descriptorIndex++;
		};
	info.SrvDescriptorFreeFn = [](ImGui_ImplDX12_InitInfo* info, D3D12_CPU_DESCRIPTOR_HANDLE cpu_desc_handle, D3D12_GPU_DESCRIPTOR_HANDLE gpu_desc_handle) {
		// Do nothing for now. In a real application, you would implement a free list or similar mechanism.
		};
	ImGui_ImplDX12_Init(&info);
}

// GPU がいま実行中の命令をすべて終えるまで待つ。
// 終わる前にパイプラインステートなどを Release すると、D3D12 のデバッグレイヤーが例外（0x87D）を出すので、片付ける前に呼ぶ。
static void WaitGpuIdle()
{
	ID3D12Device* device = g_graphicsEngine->GetD3DDevice();
	ID3D12CommandQueue* queue = g_graphicsEngine->GetCommandQueue();
	ID3D12Fence* fence = nullptr;
	if (FAILED(device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence)))) return;
	HANDLE ev = CreateEvent(nullptr, FALSE, FALSE, nullptr);
	if (ev != nullptr && SUCCEEDED(queue->Signal(fence, 1))) {
		if (fence->GetCompletedValue() < 1) {
			fence->SetEventOnCompletion(1, ev);
			WaitForSingleObject(ev, INFINITE);
		}
	}
	if (ev != nullptr) CloseHandle(ev);
	fence->Release();
}

// Destroy the low-level engine.
void FinalizeGame()
{
	WaitGpuIdle();   // 先に GPU の仕事を終わらせる
	// ImGui はエンジン（D3D12 のデバイス）より先に片付ける。
	// 片付けないと、ImGui が作った D3D12 のオブジェクトが残り、終了時の Live Object の警告が出る。
	ImGui_ImplDX12_Shutdown();
	ImGui_ImplWin32_Shutdown();
	ImGui::DestroyContext();
	if (g_imguiSrvHeap) {
		g_imguiSrvHeap->Release();
		g_imguiSrvHeap = nullptr;
	}

	delete g_k2EngineLow;
	g_k2EngineLow = nullptr;

}

// Pump window messages. Returns false when the game should quit.
bool DispatchWindowMessage()
{
	MSG msg = { 0 };
	while (WM_QUIT != msg.message) {
		if (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE))
		{
			TranslateMessage(&msg);
			DispatchMessage(&msg);
		}
		else {
			break;
		}
	}
	return msg.message != WM_QUIT;
}
