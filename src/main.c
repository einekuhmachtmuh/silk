#include "app.h"
#include "debug.h"

static SilkApp silk_main_app;

int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR command_line, int show)
{
	LARGE_INTEGER frequency, previous_time, current_time;
	MSG message;
	(void)previous;
	(void)command_line;

	SILK_DEBUG_CONSOLE_INIT();

	ZeroMemory(&silk_main_app, sizeof(silk_main_app));
	if (!silk_win32_set_executable_directory())
	{
#ifdef SILK_DEBUG
		SILK_DEBUG_LOG_W(L"Silk: executable-adjacent shader or textures directory is missing.\n");
#endif
		MessageBoxW(NULL,
					L"找不到執行檔同目錄下的 shader 或 textures 資料夾。",
					L"Filament Native - 資源路徑錯誤",
					MB_OK | MB_ICONERROR);
		return 1;
	}
	silk_main_app.instance = instance;
	silk_main_app.drag_index = UINT32_MAX;

	SILK_DEBUG_CPU_BEGIN(scene_build_timer);
	if (!silk_scene_build(&silk_main_app.scene))
	{
#ifdef SILK_DEBUG
		SILK_DEBUG_LOG_W(L"Silk: scene construction failed.\n");
#endif
		MessageBoxW(
			NULL, L"場景建立失敗。請查看 DebugView 中的具體模組錯誤訊息。", L"Filament Native", MB_OK | MB_ICONERROR);
		silk_scene_destroy(&silk_main_app.scene);
		return 1;
	}

	SILK_DEBUG_CPU_END(scene_build_timer, "startup.scene_build.cpu");

	if (!silk_win32_create_window(&silk_main_app))
	{
#ifdef SILK_DEBUG
		SILK_DEBUG_LOG_W(L"Silk: Win32 window creation failed.\n");
#endif
		MessageBoxW(NULL, L"無法建立 Win32 視窗。", L"Filament Native", MB_OK | MB_ICONERROR);
		silk_scene_destroy(&silk_main_app.scene);
		return 1;
	}
	ShowWindow(silk_main_app.window, show);
	UpdateWindow(silk_main_app.window);

	SILK_DEBUG_CPU_BEGIN(renderer_init_timer);
	if (!silk_renderer_init(&silk_main_app.renderer, silk_main_app.window, &silk_main_app.scene))
	{
#ifdef SILK_DEBUG
		SILK_DEBUG_LOG_A("Silk: D3D11 renderer initialization failed.\n");
#endif
		DestroyWindow(silk_main_app.window);
		silk_scene_destroy(&silk_main_app.scene);
		return 2;
	}

	SILK_DEBUG_CPU_END(renderer_init_timer, "startup.renderer_init.cpu");

	if (!QueryPerformanceFrequency(&frequency) || frequency.QuadPart <= 0 || !QueryPerformanceCounter(&previous_time))
	{
		SILK_DEBUG_LOG_A("Silk: QueryPerformanceCounter initialization failed.\n");
		MessageBoxW(
			silk_main_app.window, L"無法初始化高精度計時器。", L"Filament Native - 計時器錯誤", MB_OK | MB_ICONERROR);
		silk_renderer_destroy(&silk_main_app.renderer);
		DestroyWindow(silk_main_app.window);
		silk_scene_destroy(&silk_main_app.scene);
		return 2;
	}
	silk_main_app.running = 1;

	while (silk_main_app.running)
	{
		SILK_DEBUG_CPU_BEGIN(message_pump_timer);
		while (PeekMessageW(&message, NULL, 0u, 0u, PM_REMOVE))
		{
			if (message.message == WM_QUIT)
			{
				silk_main_app.running = 0;
				break;
			}
			TranslateMessage(&message);
			DispatchMessageW(&message);
		}
		SILK_DEBUG_CPU_END(message_pump_timer, "main.message_pump.cpu");
		if (!silk_main_app.running)
			break;

		if (IsIconic(silk_main_app.window))
		{
			WaitMessage();
			if (!QueryPerformanceCounter(&previous_time))
			{
				SILK_DEBUG_LOG_A("Silk: QueryPerformanceCounter failed while minimized.\n");
				silk_main_app.running = 0;
				break;
			}
			continue;
		}

		if (!QueryPerformanceCounter(&current_time))
		{
			SILK_DEBUG_LOG_A("Silk: QueryPerformanceCounter failed during frame timing.\n");
			MessageBoxW(
				silk_main_app.window, L"讀取高精度計時器失敗。", L"Filament Native - 計時器錯誤", MB_OK | MB_ICONERROR);
			silk_main_app.running = 0;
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
			if (silk_main_app.drag_enabled == 2)
			{
				silk_main_app.drag_settle_time += dt;
				if (silk_main_app.drag_settle_time >= .98f)
				{
					silk_main_app.drag_enabled = 0;
					silk_main_app.drag_index = UINT32_MAX;
					silk_stitch_end_patch(&silk_main_app.scene);
				}
			}
			SILK_DEBUG_CPU_BEGIN(skirt_update_timer);
			silk_skirt_update(&silk_main_app.scene,
							  dt,
							  elapsed,
							  1.0f,
							  silk_main_app.drag_enabled != 0,
							  silk_main_app.drag_enabled == 1,
							  silk_main_app.drag_hit.point,
							  silk_main_app.drag_delta);
			SILK_DEBUG_CPU_END(skirt_update_timer, "scene.skirt_update.cpu");
			SILK_DEBUG_CPU_BEGIN(renderer_draw_timer);
			if (!silk_renderer_draw(&silk_main_app.renderer,
									&silk_main_app.scene,
									dt,
									elapsed,
									silk_main_app.drag_index,
									silk_main_app.drag_hit.point,
									silk_main_app.drag_point,
									silk_main_app.drag_enabled))
			{
				#ifdef SILK_DEBUG
				SILK_DEBUG_LOG_W(L"Silk: renderer draw failed; inspect the HRESULT and device-removal diagnostics.\n");
				#endif
				MessageBoxW(silk_main_app.window,
							L"圖形裝置或 Swap Chain 發生錯誤。請查看 DebugView 中的 HRESULT 與裝置移除原因。",
							L"Filament Native - 繪製失敗",
							MB_OK | MB_ICONERROR);
				silk_main_app.running = 0;
			}
			SILK_DEBUG_CPU_END(renderer_draw_timer, "frame.renderer_draw.cpu");
			SILK_DEBUG_FRAME_REPORT(&silk_main_app.renderer);
		}
		previous_time = current_time;
	}

	SILK_DEBUG_FINAL_REPORT(&silk_main_app.renderer);
	silk_renderer_destroy(&silk_main_app.renderer);
	silk_scene_destroy(&silk_main_app.scene);
	return 0;
}