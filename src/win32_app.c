#include "app.h"
#include "debug.h"

#include <windowsx.h>
#include <math.h>

static float silk_win32_clamp_float(float value, float lo, float hi)
{
	return value < lo ? lo : (value > hi ? hi : value);
}

static LRESULT CALLBACK silk_win32_window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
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
			if (app != NULL && app->camera_pan_active)
				return 0;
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
					if (app->drag_hit.surface == SILK_PICK_SURFACE_STOCKING)
					{
						app->drag_index = app->drag_hit.particle_index;
						app->drag_enabled = 1;
						silk_stitch_begin_patch(&app->scene, app->drag_index, app->drag_hit.point);
						app->drag_point =
							silk_renderer_calculate_drag_target(&app->renderer, app->drag_hit.point, 0, 0);
					}
					else if (app->drag_hit.surface == SILK_PICK_SURFACE_SKIRT)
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
			if (app != NULL && app->camera_pan_active)
			{
				const int x = GET_X_LPARAM(lparam);
				const int y = GET_Y_LPARAM(lparam);
				const int delta_x = x - app->camera_pan_origin_x;
				const int delta_y = y - app->camera_pan_origin_y;

				app->camera_pan_origin_x = x;
				app->camera_pan_origin_y = y;
				silk_renderer_pan_camera(&app->renderer, delta_x, delta_y);
			}
			else if (app != NULL && (wparam & MK_LBUTTON) != 0)
			{
				const int x = GET_X_LPARAM(lparam);
				const int y = GET_Y_LPARAM(lparam);
				if (app->drag_enabled == 1 && app->drag_index != UINT32_MAX)
				{
					/* Only the stocking grab anchor crosses the CPU/GPU boundary. */
					app->drag_point = silk_renderer_calculate_drag_target(
						&app->renderer, app->drag_hit.point, x - app->drag_origin_x, y - app->drag_origin_y);
					app->drag_delta.x = app->drag_point.x - app->drag_hit.point.x;
					app->drag_delta.y = app->drag_point.y - app->drag_hit.point.y;
					app->drag_delta.z = app->drag_point.z - app->drag_hit.point.z;
				}
				else if (app->skirt_drag)
				{
					app->drag_delta = silk_renderer_calculate_skirt_drag_delta(
						&app->renderer, x - app->drag_origin_x, y - app->drag_origin_y);
					silk_skirt_move_drag(&app->scene, app->drag_delta);
				}
				else if (app->camera_drag)
				{
					app->renderer.yaw = app->drag_yaw + (float)(x - app->drag_origin_x) * 0.008f;
					app->renderer.pitch =
						silk_renderer_clamp_camera_pitch(app->drag_pitch + (float)(y - app->drag_origin_y) * 0.006f);
				}
			}
			return 0;
		case WM_LBUTTONUP:
			if (app != NULL && app->camera_pan_active)
				return 0;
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
		case WM_RBUTTONDOWN:
			if (app != NULL && app->renderer.initialized && !app->camera_pan_active && app->drag_enabled != 1 &&
				!app->skirt_drag && !app->camera_drag)
			{
				SetCapture(window);
				if (GetCapture() == window)
				{
					app->camera_pan_active = 1;
					app->camera_pan_origin_x = GET_X_LPARAM(lparam);
					app->camera_pan_origin_y = GET_Y_LPARAM(lparam);
				}
				else
					SILK_DEBUG_LOG_A("Silk input: mouse capture failed; camera pan was not started.\n");
			}
			return 0;
		case WM_RBUTTONUP:
			if (app != NULL && app->camera_pan_active)
			{
				app->camera_pan_active = 0;
				if (GetCapture() == window)
					ReleaseCapture();
			}
			return 0;
		case WM_CAPTURECHANGED:
			if (app != NULL)
				app->camera_pan_active = 0;
			return 0;
		case WM_CANCELMODE:
		case WM_KILLFOCUS:
			if (app != NULL && app->camera_pan_active)
			{
				app->camera_pan_active = 0;
				if (GetCapture() == window)
					ReleaseCapture();
			}
			return 0;
		case WM_MOUSEWHEEL:
			if (app != NULL)
			{
				const short delta = (short)HIWORD(wparam);
				app->renderer.distance =
					silk_win32_clamp_float(app->renderer.distance * (delta > 0 ? 0.90f : 1.11f), 1.0f, 15.0f);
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

int silk_win32_create_window(SilkApp *app)
{
	WNDCLASSEXW wc;
	RECT rect = {0, 0, 1280, 900};
	DWORD style = WS_OVERLAPPEDWINDOW;
	const wchar_t *class_name = L"SilkNativeD3D11Window";

	ZeroMemory(&wc, sizeof(wc));
	wc.cbSize = sizeof(wc);
	wc.style = CS_HREDRAW | CS_VREDRAW;
	wc.lpfnWndProc = silk_win32_window_proc;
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

int silk_win32_set_executable_directory(void)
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
	if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0u)
	{
		SILK_DEBUG_LOG_A("Silk: executable-adjacent shader directory is missing.\n");
		return 0;
	}

	attributes = GetFileAttributesW(L"textures");
	if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0u)
	{
		SILK_DEBUG_LOG_A("Silk: executable-adjacent textures directory is missing.\n");
		return 0;
	}
	return 1;
}
