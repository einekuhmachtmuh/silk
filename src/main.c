#include "app.h"

static SilkApp g_app;

int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR command_line, int show)
{
	LARGE_INTEGER frequency, previous_time, current_time;
	MSG message;
	(void)previous;
	(void)command_line;

	ZeroMemory(&g_app, sizeof(g_app));
	if (!silk_set_executable_directory())
	{
		MessageBoxW(NULL,
					L"找不到執行檔同目錄下的 shader 或 textures 資料夾。",
					L"Filament Native - Shader 路徑錯誤",
					MB_OK | MB_ICONERROR);
		return 1;
	}
	g_app.instance = instance;
	g_app.drag_index = UINT32_MAX;

	if (!silk_scene_build(&g_app.scene))
	{
		MessageBoxW(
			NULL, L"場景建立失敗。請查看 DebugView 中的具體模組錯誤訊息。", L"Filament Native", MB_OK | MB_ICONERROR);
		silk_scene_destroy(&g_app.scene);
		return 1;
	}

	if (!silk_create_window(&g_app))
	{
		MessageBoxW(NULL, L"無法建立 Win32 視窗。", L"Filament Native", MB_OK | MB_ICONERROR);
		silk_scene_destroy(&g_app.scene);
		return 1;
	}
	ShowWindow(g_app.window, show);
	UpdateWindow(g_app.window);

	if (!silk_renderer_init(&g_app.renderer, g_app.window, &g_app.scene))
	{
		DestroyWindow(g_app.window);
		silk_scene_destroy(&g_app.scene);
		return 2;
	}

	if (!QueryPerformanceFrequency(&frequency) || frequency.QuadPart <= 0 || !QueryPerformanceCounter(&previous_time))
	{
		OutputDebugStringA("Silk: QueryPerformanceCounter initialization failed.\n");
		MessageBoxW(g_app.window, L"無法初始化高精度計時器。", L"Filament Native - 計時器錯誤", MB_OK | MB_ICONERROR);
		silk_renderer_destroy(&g_app.renderer);
		DestroyWindow(g_app.window);
		silk_scene_destroy(&g_app.scene);
		return 2;
	}
	g_app.running = 1;

	while (g_app.running)
	{
		while (PeekMessageW(&message, NULL, 0u, 0u, PM_REMOVE))
		{
			if (message.message == WM_QUIT)
			{
				g_app.running = 0;
				break;
			}
			TranslateMessage(&message);
			DispatchMessageW(&message);
		}
		if (!g_app.running)
			break;

		if (IsIconic(g_app.window))
		{
			WaitMessage();
			if (!QueryPerformanceCounter(&previous_time))
			{
				OutputDebugStringA("Silk: QueryPerformanceCounter failed while minimized.\n");
				g_app.running = 0;
				break;
			}
			continue;
		}

		if (!QueryPerformanceCounter(&current_time))
		{
			OutputDebugStringA("Silk: QueryPerformanceCounter failed during frame timing.\n");
			MessageBoxW(g_app.window, L"讀取高精度計時器失敗。", L"Filament Native - 計時器錯誤", MB_OK | MB_ICONERROR);
			g_app.running = 0;
			break;
		}
		{
			float dt = (float)((double)(current_time.QuadPart - previous_time.QuadPart) / (double)frequency.QuadPart);
			static float elapsed = 0.0f;
			if (dt < 0.0f)
				dt = 0.0f;
			if (dt > .055f)
				dt = .055f;
			elapsed += dt;
			if (g_app.drag_enabled == 2)
			{
				g_app.drag_settle_time += dt;
				if (g_app.drag_settle_time >= .98f)
				{
					g_app.drag_enabled = 0;
					g_app.drag_index = UINT32_MAX;
					silk_stitch_end_patch(&g_app.scene);
				}
			}
			silk_skirt_update(&g_app.scene,
							  dt,
							  elapsed,
							  1.0f,
							  g_app.drag_enabled != 0,
							  g_app.drag_enabled == 1,
							  g_app.drag_hit.point,
							  g_app.drag_delta);
			if (!silk_renderer_draw(&g_app.renderer,
									&g_app.scene,
									dt,
									elapsed,
									g_app.drag_index,
									g_app.drag_hit.point,
									g_app.drag_point,
									g_app.drag_enabled))
			{
				MessageBoxW(g_app.window,
							L"圖形裝置或 Swap Chain 發生錯誤。請查看 DebugView 中的 HRESULT 與裝置移除原因。",
							L"Filament Native - 繪製失敗",
							MB_OK | MB_ICONERROR);
				g_app.running = 0;
			}
		}
		previous_time = current_time;
	}

	silk_renderer_destroy(&g_app.renderer);
	silk_scene_destroy(&g_app.scene);
	return 0;
}