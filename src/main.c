#include "app.h"
#include "debug.h"

#include <stdint.h>

static void silk_main_show_error(const wchar_t *title, const wchar_t *message)
{
	MessageBoxW(NULL, message, title, MB_OK | MB_ICONERROR);
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous_instance, LPSTR command_line, int show_command)
{
	SilkApp app;
	LARGE_INTEGER qpc_frequency;
	LARGE_INTEGER previous_ticks;
	LARGE_INTEGER current_ticks;
	MSG message;
	int exit_code = 0;

	(void)previous_instance;
	(void)command_line;
	ZeroMemory(&app, sizeof(app));
	app.instance = instance;
	app.body_orientation = (SilkQuaternion){0.0f, 0.0f, 0.0f, 1.0f};

	SILK_DEBUG_INITIALIZE();

	if (!silk_win32_set_executable_directory())
	{
		silk_main_show_error(L"Silk Native - runtime path error",
							 L"The executable-adjacent shader/ or textures/ directory is missing or unavailable.");
		exit_code = 1;
		goto shutdown;
	}

	SILK_DEBUG_OPEN_LOG();

	if (!silk_camera_initialize(&app.camera))
	{
		silk_debug_report_failure("silk_camera_initialize", E_FAIL, ERROR_SUCCESS);
		silk_main_show_error(L"Silk Native - camera error", L"Unable to initialize the diagnostic camera.");
		exit_code = 1;
		goto shutdown;
	}

	if (!silk_scene_build_geometry(&app.scene))
	{
		silk_debug_report_failure("silk_scene_build_geometry", E_FAIL, ERROR_SUCCESS);
		silk_main_show_error(L"Silk Native - scene error", L"CPU scene geometry construction or validation failed. See diagnostics.");
		exit_code = 1;
		goto shutdown;
	}
	SILK_DEBUG_LOG("CPU scene geometry built and validated; renderer will upload the immutable rest meshes.\n");

	if (!silk_win32_create_window(&app))
	{
		silk_main_show_error(L"Silk Native - window creation error", L"Win32 window creation failed. See diagnostics.");
		exit_code = 1;
		goto shutdown;
	}

	if (!silk_renderer_initialize(&app.renderer, app.window, &app.scene))
	{
		silk_main_show_error(L"Silk Native - D3D11 initialization error",
							 L"Direct3D 11.1 initialization failed. See HRESULT and device diagnostics.");
		exit_code = 2;
		goto shutdown;
	}

	ShowWindow(app.window, show_command);
	UpdateWindow(app.window);

	if (!QueryPerformanceFrequency(&qpc_frequency) || qpc_frequency.QuadPart <= 0)
	{
		silk_debug_report_failure("QueryPerformanceFrequency(frame clock)", E_FAIL, GetLastError());
		silk_main_show_error(L"Silk Native - clock error", L"Unable to initialize QueryPerformanceCounter.");
		exit_code = 2;
		goto shutdown;
	}

	if (!QueryPerformanceCounter(&previous_ticks))
	{
		silk_debug_report_failure("QueryPerformanceCounter(initial frame clock)", E_FAIL, GetLastError());
		silk_main_show_error(L"Silk Native - clock error", L"Unable to read QueryPerformanceCounter.");
		exit_code = 2;
		goto shutdown;
	}

	app.running = 1;
	while (app.running)
	{
		{
			SILK_DEBUG_CPU_BEGIN(message_pump_timer);
			while (app.running && PeekMessageW(&message, NULL, 0u, 0u, PM_REMOVE))
			{
				if (message.message == WM_QUIT)
				{
					SILK_DEBUG_LOG("message pump received WM_QUIT.\n");
					app.running = 0;
					break;
				}
				TranslateMessage(&message);
				DispatchMessageW(&message);
			}
			SILK_DEBUG_CPU_END(message_pump_timer, "app.message_pump");
		}

		if (!app.running)
		{
			SILK_DEBUG_LOG("main loop observed shutdown request.\n");
			break;
		}

		if (app.minimized)
		{
			DWORD wait_result = MsgWaitForMultipleObjectsEx(0u, NULL, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
			if (wait_result == WAIT_FAILED)
			{
				DWORD error_code = GetLastError();
				silk_debug_report_failure("MsgWaitForMultipleObjectsEx(minimized message pump)", E_FAIL, error_code);
				exit_code = 3;
				app.running = 0;
				break;
			}
			if (!QueryPerformanceCounter(&previous_ticks))
			{
				silk_debug_report_failure("QueryPerformanceCounter(after minimize)", E_FAIL, GetLastError());
				exit_code = 3;
				app.running = 0;
			}
			continue;
		}

		if (!silk_renderer_apply_pending_resize(&app.renderer))
		{
			silk_main_show_error(L"Silk Native - resize error",
								 L"Swap-chain resize or render-target recreation failed. See diagnostics.");
			exit_code = 3;
			break;
		}

		if (!QueryPerformanceCounter(&current_ticks))
		{
			silk_debug_report_failure("QueryPerformanceCounter(frame clock)", E_FAIL, GetLastError());
			silk_main_show_error(L"Silk Native - clock error", L"QueryPerformanceCounter failed during the frame loop.");
			exit_code = 3;
			break;
		}

		if (current_ticks.QuadPart < previous_ticks.QuadPart)
		{
			SILK_DEBUG_LOG("QPC moved backwards; clamping this frame interval to zero.\n");
			current_ticks = previous_ticks;
		}

		{
			double frame_dt_seconds = (double)(current_ticks.QuadPart - previous_ticks.QuadPart) /
									  (double)qpc_frequency.QuadPart;
			if (frame_dt_seconds > 0.055)
				frame_dt_seconds = 0.055;

			(void)frame_dt_seconds;
		}

		{
			SILK_DEBUG_CPU_BEGIN(renderer_frame_timer);
			if (!silk_renderer_draw_frame(&app.renderer, &app.camera))
			{
				SILK_DEBUG_CPU_END(renderer_frame_timer, "renderer.static_geometry");
				silk_main_show_error(L"Silk Native - rendering error",
									 L"Direct3D rendering or Present failed. See HRESULT and device-removal diagnostics.");
				exit_code = 4;
				break;
			}
			SILK_DEBUG_CPU_END(renderer_frame_timer, "renderer.static_geometry");
		}

		++app.frame_count;
		previous_ticks = current_ticks;
	}

shutdown:
	silk_win32_cancel_pointer_interaction(app.window, &app);
	SILK_DEBUG_LOG("shutdown: renderer cleanup begin.\n");
	silk_renderer_destroy(&app.renderer);
	SILK_DEBUG_LOG("shutdown: renderer cleanup complete.\n");
	if (app.scene.initialized)
	{
		SILK_DEBUG_LOG("shutdown: CPU scene cleanup begin.\n");
		silk_scene_destroy_geometry(&app.scene);
		SILK_DEBUG_LOG("shutdown: CPU scene cleanup complete.\n");
	}
	if (app.window != NULL && IsWindow(app.window))
	{
		if (!DestroyWindow(app.window))
		{
			DWORD error_code = GetLastError();
			silk_debug_report_failure("DestroyWindow(shutdown)", E_FAIL, error_code);
			if (exit_code == 0)
				exit_code = 5;
		}
	}

	SILK_DEBUG_LOG("shutdown: writing diagnostic summary.\n");
	SILK_DEBUG_WRITE_SUMMARY(app.frame_count);
	SILK_DEBUG_SHUTDOWN();
	return exit_code;
}
