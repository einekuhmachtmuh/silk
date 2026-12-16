#define COBJMACROS
#define WIDL_C_INLINE_WRAPPERS
#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "renderer.h"

static SilkRenderer silk_main_renderer;
static BOOL silk_main_resize_pending;

static void silk_main_report_win32_error(const char *stage, DWORD error_code)
{
	char system_message[512];
	char message[768];
	DWORD length;

	length = FormatMessageA(
		FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
		NULL,
		error_code,
		0,
		system_message,
		(DWORD)sizeof(system_message),
		NULL);

	if (length == 0u)
	{
		snprintf(system_message, sizeof(system_message), "No system message is available.");
	}

	snprintf(
		message,
		sizeof(message),
		"%s failed. Win32 error: %lu.\r\n%s",
		stage,
		(unsigned long)error_code,
		system_message);

	MessageBoxA(NULL, message, "Silk startup error", MB_OK | MB_ICONERROR);
}

static LRESULT CALLBACK silk_main_window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	switch (message)
	{
		case WM_SIZE:
			silk_main_resize_pending = (wparam != SIZE_MINIMIZED);
			return 0;

		case WM_ERASEBKGND:
			return 1;

		case WM_PAINT:
		{
			PAINTSTRUCT paint;
			BeginPaint(window, &paint);
			EndPaint(window, &paint);
			return 0;
		}

		case WM_CLOSE:
			DestroyWindow(window);
			return 0;

		case WM_DESTROY:
			PostQuitMessage(0);
			return 0;

		default:
			return DefWindowProcA(window, message, wparam, lparam);
	}
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous_instance, LPSTR command_line, int show_command)
{
	const char *class_name = "SilkNativeD3D12Window";
	WNDCLASSEXA window_class;
	HWND window;
	RECT window_rect = {0, 0, 1440, 960};
	MSG message;
	BOOL running = TRUE;
	int exit_code = 0;

	(void)previous_instance;
	(void)command_line;

	memset(&window_class, 0, sizeof(window_class));
	window_class.cbSize = sizeof(window_class);
	window_class.style = CS_HREDRAW | CS_VREDRAW;
	window_class.lpfnWndProc = silk_main_window_proc;
	window_class.hInstance = instance;
	window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
	window_class.lpszClassName = class_name;

	if (RegisterClassExA(&window_class) == 0u)
	{
		silk_main_report_win32_error("RegisterClassExA", GetLastError());
		return 1;
	}

	if (!AdjustWindowRectEx(&window_rect, WS_OVERLAPPEDWINDOW, FALSE, 0u))
	{
		silk_main_report_win32_error("AdjustWindowRectEx", GetLastError());
		UnregisterClassA(class_name, instance);
		return 1;
	}

	window = CreateWindowExA(
		0u,
		class_name,
		"Silk | Native Direct3D 12",
		WS_OVERLAPPEDWINDOW,
		CW_USEDEFAULT,
		CW_USEDEFAULT,
		window_rect.right - window_rect.left,
		window_rect.bottom - window_rect.top,
		NULL,
		NULL,
		instance,
		NULL);

	if (window == NULL)
	{
		silk_main_report_win32_error("CreateWindowExA", GetLastError());
		UnregisterClassA(class_name, instance);
		return 1;
	}

	ShowWindow(window, show_command);
	UpdateWindow(window);

	{
		RECT client_rect;

		if (!GetClientRect(window, &client_rect))
		{
			silk_main_report_win32_error("GetClientRect", GetLastError());
			DestroyWindow(window);
			UnregisterClassA(class_name, instance);
			return 1;
		}

		if (!silk_renderer_init(
				&silk_main_renderer,
				window,
				(UINT)(client_rect.right - client_rect.left),
				(UINT)(client_rect.bottom - client_rect.top)))
		{
			MessageBoxA(
				window,
				silk_renderer_get_error(&silk_main_renderer),
				"Silk Direct3D 12 initialization failed",
				MB_OK | MB_ICONERROR);
			silk_renderer_destroy(&silk_main_renderer);
			DestroyWindow(window);
			UnregisterClassA(class_name, instance);
			return 1;
		}
	}

	silk_main_resize_pending = FALSE;

	while (running)
	{
		while (PeekMessageA(&message, NULL, 0u, 0u, PM_REMOVE))
		{
			if (message.message == WM_QUIT)
			{
				exit_code = (int)message.wParam;
				running = FALSE;
				break;
			}

			TranslateMessage(&message);
			DispatchMessageA(&message);
		}

		if (!running)
		{
			break;
		}

		if (IsIconic(window))
		{
			WaitMessage();
			continue;
		}

		if (silk_main_resize_pending)
		{
			RECT client_rect;

			silk_main_resize_pending = FALSE;
			if (!GetClientRect(window, &client_rect))
			{
				silk_main_report_win32_error("GetClientRect during resize", GetLastError());
				exit_code = 1;
				break;
			}

			if (client_rect.right > client_rect.left && client_rect.bottom > client_rect.top)
			{
				if (!silk_renderer_resize(
						&silk_main_renderer,
						(UINT)(client_rect.right - client_rect.left),
						(UINT)(client_rect.bottom - client_rect.top)))
				{
					MessageBoxA(
						window,
						silk_renderer_get_error(&silk_main_renderer),
						"Silk Direct3D 12 resize failed",
						MB_OK | MB_ICONERROR);
					exit_code = 1;
					break;
				}
			}
		}

		if (!silk_renderer_draw(&silk_main_renderer))
		{
			MessageBoxA(
				window,
				silk_renderer_get_error(&silk_main_renderer),
				"Silk Direct3D 12 rendering failed",
				MB_OK | MB_ICONERROR);
			exit_code = 1;
			break;
		}
	}

	silk_renderer_destroy(&silk_main_renderer);
	if (IsWindow(window))
	{
		DestroyWindow(window);
	}
	UnregisterClassA(class_name, instance);
	return exit_code;
}
