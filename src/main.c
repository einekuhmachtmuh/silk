#include "silk.h"
#include <windowsx.h>
#include <math.h>

typedef struct SilkApp
{
	HINSTANCE instance;
	HWND window;
	SilkRenderer renderer;
	SilkSceneData scene;
	uint32_t drag_index;
	int drag_enabled;
	int skirt_drag;
	int camera_drag;
	SilkPickHit drag_hit;
	SilkVec3 drag_delta;
	int drag_origin_x;
	int drag_origin_y;
	float drag_yaw;
	float drag_pitch;
	float drag_settle_time;
	SilkVec3 drag_point;
	int running;
} SilkApp;

static SilkApp g_app;

static float silk_clampf(float value, float lo, float hi)
{
	return value < lo ? lo : (value > hi ? hi : value);
}

static LRESULT CALLBACK silk_window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	SilkApp *app = (SilkApp *)GetWindowLongPtrW(window, GWLP_USERDATA);

	if (message == WM_NCCREATE)
	{
		CREATESTRUCTW *create = (CREATESTRUCTW *)lparam;
		app = (SilkApp *)create->lpCreateParams;
		SetWindowLongPtrW(window, GWLP_USERDATA, (LONG_PTR)app);
	}

	switch (message)
	{
		case WM_ERASEBKGND:
			return 1;
		case WM_SIZE:
			if (app != NULL && app->renderer.initialized && wparam != SIZE_MINIMIZED)
				silk_renderer_resize(&app->renderer, (UINT)LOWORD(lparam), (UINT)HIWORD(lparam));
			return 0;
		case WM_LBUTTONDOWN:
			if (app != NULL && app->renderer.initialized)
			{
				const int x = GET_X_LPARAM(lparam);
				const int y = GET_Y_LPARAM(lparam);
				SetCapture(window);
				silk_stitch_end_patch(&app->scene);
				app->drag_enabled = 0;
				app->drag_index = UINT32_MAX;
				app->skirt_drag = 0;
				app->drag_delta = (SilkVec3){0.0f, 0.0f, 0.0f};
				app->drag_settle_time = 0.0f;
				app->camera_drag = 0;
				app->drag_origin_x = x;
				app->drag_origin_y = y;
				if (silk_renderer_pick_surface(&app->renderer, &app->scene, x, y, &app->drag_hit))
				{
					if (app->drag_hit.surface == SILK_PICK_STOCKING)
					{
						app->drag_index = app->drag_hit.particle_index;
						app->drag_enabled = 1;
						silk_stitch_begin_patch(&app->scene, app->drag_index, app->drag_hit.point);
						app->drag_point = silk_renderer_drag_target(&app->renderer, app->drag_hit.point, 0, 0);
					}
					else if (app->drag_hit.surface == SILK_PICK_SKIRT)
					{
						app->skirt_drag =
							silk_skirt_begin_drag(&app->scene, app->drag_hit.triangle, app->drag_hit.barycentric);
					}
				}
				else
				{
					app->camera_drag = 1;
					app->drag_yaw = app->renderer.yaw;
					app->drag_pitch = app->renderer.pitch;
				}
			}
			return 0;
		case WM_MOUSEMOVE:
			if (app != NULL && (wparam & MK_LBUTTON) != 0)
			{
				const int x = GET_X_LPARAM(lparam);
				const int y = GET_Y_LPARAM(lparam);
				if (app->drag_enabled == 1 && app->drag_index != UINT32_MAX)
				{
					/* Only the stocking grab anchor crosses the CPU/GPU boundary. */
					app->drag_point = silk_renderer_drag_target(
						&app->renderer, app->drag_hit.point, x - app->drag_origin_x, y - app->drag_origin_y);
					app->drag_delta.x = app->drag_point.x - app->drag_hit.point.x;
					app->drag_delta.y = app->drag_point.y - app->drag_hit.point.y;
					app->drag_delta.z = app->drag_point.z - app->drag_hit.point.z;
				}
				else if (app->skirt_drag)
				{
					app->drag_delta =
						silk_renderer_skirt_drag_delta(&app->renderer, x - app->drag_origin_x, y - app->drag_origin_y);
					silk_skirt_move_drag(&app->scene, app->drag_delta);
				}
				else if (app->camera_drag)
				{
					app->renderer.yaw = app->drag_yaw + (float)(x - app->drag_origin_x) * 0.008f;
					app->renderer.pitch =
						silk_clampf(app->drag_pitch + (float)(y - app->drag_origin_y) * 0.006f, -0.58f, 0.58f);
				}
			}
			return 0;
		case WM_LBUTTONUP:
			if (app != NULL)
			{
				if (app->drag_enabled == 1)
				{
					app->drag_enabled = 2;
					app->drag_settle_time = 0.0f;
				}
				else
				{
					app->drag_enabled = 0;
					app->drag_index = UINT32_MAX;
				}
				if (app->skirt_drag)
					silk_skirt_release_drag(&app->scene);
				app->skirt_drag = 0;
				app->camera_drag = 0;
				ReleaseCapture();
			}
			return 0;
		case WM_MOUSEWHEEL:
			if (app != NULL)
			{
				const short delta = (short)HIWORD(wparam);
				app->renderer.distance = silk_clampf(app->renderer.distance * (delta > 0 ? 0.90f : 1.11f), 1.0f, 15.0f);
			}
			return 0;
		case WM_KEYDOWN:
			if (wparam == VK_ESCAPE)
			{
				DestroyWindow(window);
				return 0;
			}
			return 0;
		case WM_DESTROY:
			PostQuitMessage(0);
			return 0;
		default:
			return DefWindowProcW(window, message, wparam, lparam);
	}
}

static int silk_create_window(SilkApp *app)
{
	WNDCLASSEXW wc;
	RECT rect = {0, 0, 1280, 900};
	DWORD style = WS_OVERLAPPEDWINDOW;
	const wchar_t *class_name = L"SilkNativeD3D11Window";

	ZeroMemory(&wc, sizeof(wc));
	wc.cbSize = sizeof(wc);
	wc.style = CS_HREDRAW | CS_VREDRAW;
	wc.lpfnWndProc = silk_window_proc;
	wc.hInstance = app->instance;
	wc.hCursor = LoadCursorW(NULL, MAKEINTRESOURCEW(32512));
	wc.hbrBackground = NULL;
	wc.lpszClassName = class_name;
	if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
		return 0;

	AdjustWindowRect(&rect, style, FALSE);
	app->window = CreateWindowExW(0u,
								  class_name,
								  L"Filament Native - 墨黑 120D",
								  style,
								  CW_USEDEFAULT,
								  CW_USEDEFAULT,
								  rect.right - rect.left,
								  rect.bottom - rect.top,
								  NULL,
								  NULL,
								  app->instance,
								  app);
	return app->window != NULL;
}

static int silk_set_executable_directory(void)
{
	wchar_t path[MAX_PATH];
	DWORD length = GetModuleFileNameW(NULL, path, MAX_PATH);
	DWORD attributes;
	DWORD i;

	if (length == 0u || length >= MAX_PATH)
		return 0;
	for (i = length; i > 0u; --i)
	{
		if (path[i - 1u] == L'\\' || path[i - 1u] == L'/')
		{
			path[i - 1u] = L'\0';
			break;
		}
	}
	if (i == 0u || !SetCurrentDirectoryW(path))
		return 0;

	attributes = GetFileAttributesW(L"shader");
	return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0u;
}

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
					L"找不到執行檔同目錄下的 shader 資料夾。",
					L"Filament Native - Shader 路徑錯誤",
					MB_OK | MB_ICONERROR);
		return 1;
	}
	g_app.instance = instance;
	g_app.drag_index = UINT32_MAX;

	if (!silk_scene_build(&g_app.scene))
	{
		MessageBoxW(NULL, L"場景建立失敗。請查看 DebugView 中的具體模組錯誤訊息。", L"Filament Native", MB_OK | MB_ICONERROR);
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
				MessageBoxW(g_app.window, L"圖形裝置或 Swap Chain 發生錯誤。請查看 DebugView 中的 HRESULT 與裝置移除原因。", L"Filament Native - 繪製失敗", MB_OK | MB_ICONERROR);
				g_app.running = 0;
			}
		}
		previous_time = current_time;
	}

	silk_renderer_destroy(&g_app.renderer);
	silk_scene_destroy(&g_app.scene);
	return 0;
}