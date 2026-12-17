#include "app.h"
#include "debug.h"

#include <wchar.h>

static LRESULT CALLBACK silk_win32_window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	SilkApp *app = (SilkApp *)GetWindowLongPtrW(window, GWLP_USERDATA);

	if (message == WM_NCCREATE)
	{
		CREATESTRUCTW *creation = (CREATESTRUCTW *)lparam;
		LONG_PTR previous_data;

		app = (SilkApp *)creation->lpCreateParams;
		if (app == NULL)
			return FALSE;

		SetLastError(ERROR_SUCCESS);
		previous_data = SetWindowLongPtrW(window, GWLP_USERDATA, (LONG_PTR)app);
		if (previous_data == 0 && GetLastError() != ERROR_SUCCESS)
		{
			silk_debug_report_failure("SetWindowLongPtrW(GWLP_USERDATA)", E_FAIL, GetLastError());
			return FALSE;
		}
	}

	switch (message)
	{
		case WM_ERASEBKGND:
			return 1;

		case WM_SIZE:
			if (app != NULL)
			{
				if (wparam == SIZE_MINIMIZED)
				{
					app->minimized = 1;
				}
				else
				{
					app->minimized = 0;
					app->renderer.pending_width = (UINT)LOWORD(lparam);
					app->renderer.pending_height = (UINT)HIWORD(lparam);
					app->renderer.resize_pending = 1;
				}
			}
			return 0;

		case WM_CLOSE:
			SILK_DEBUG_LOG("window close requested; stopping the main loop.\n");
			if (app != NULL)
				app->running = 0;
			if (!DestroyWindow(window))
			{
				DWORD error_code = GetLastError();
				silk_debug_report_failure("DestroyWindow(WM_CLOSE)", E_FAIL, error_code);
				PostQuitMessage(0);
			}
			return 0;

		case WM_DESTROY:
			SILK_DEBUG_LOG("window destroyed; posting WM_QUIT.\n");
			if (app != NULL)
				app->running = 0;
			PostQuitMessage(0);
			return 0;

		default:
			return DefWindowProcW(window, message, wparam, lparam);
	}
}

int silk_win32_create_window(SilkApp *app)
{
	static const wchar_t class_name[] = L"SilkNativeD3D11Window";
	WNDCLASSEXW window_class;
	RECT window_rect = {0, 0, 1280, 900};
	DWORD window_style = WS_OVERLAPPEDWINDOW;
	ATOM class_atom;
	HWND window;

	if (app == NULL || app->instance == NULL)
	{
		silk_debug_report_failure("silk_win32_create_window arguments", E_INVALIDARG, ERROR_SUCCESS);
		return 0;
	}

	ZeroMemory(&window_class, sizeof(window_class));
	window_class.cbSize = sizeof(window_class);
	window_class.style = CS_HREDRAW | CS_VREDRAW;
	window_class.lpfnWndProc = silk_win32_window_proc;
	window_class.hInstance = app->instance;
	window_class.hCursor = LoadCursorW(NULL, IDC_ARROW);
	window_class.hbrBackground = NULL;
	window_class.lpszClassName = class_name;

	if (window_class.hCursor == NULL)
	{
		silk_debug_report_failure("LoadCursorW(IDC_ARROW)", E_FAIL, GetLastError());
		return 0;
	}

	class_atom = RegisterClassExW(&window_class);
	if (class_atom == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
	{
		silk_debug_report_failure("RegisterClassExW", E_FAIL, GetLastError());
		return 0;
	}

	if (!AdjustWindowRectEx(&window_rect, window_style, FALSE, 0u))
	{
		silk_debug_report_failure("AdjustWindowRectEx", E_FAIL, GetLastError());
		return 0;
	}

	window = CreateWindowExW(0u,
							 class_name,
							 L"Silk Native - Direct3D 11.1",
							 window_style,
							 CW_USEDEFAULT,
							 CW_USEDEFAULT,
							 window_rect.right - window_rect.left,
							 window_rect.bottom - window_rect.top,
							 NULL,
							 NULL,
							 app->instance,
							 app);
	if (window == NULL)
	{
		silk_debug_report_failure("CreateWindowExW", E_FAIL, GetLastError());
		return 0;
	}

	app->window = window;
	return 1;
}

int silk_win32_set_executable_directory(void)
{
	wchar_t executable_path[32768];
	DWORD capacity = (DWORD)(sizeof(executable_path) / sizeof(executable_path[0]));
	DWORD path_length;
	DWORD attributes;
	DWORD index;
	int has_directory_separator = 0;

	path_length = GetModuleFileNameW(NULL, executable_path, capacity);
	if (path_length == 0u)
	{
		silk_debug_report_failure("GetModuleFileNameW", E_FAIL, GetLastError());
		return 0;
	}
	if (path_length >= capacity)
	{
		silk_debug_report_failure("GetModuleFileNameW path buffer", HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER), ERROR_INSUFFICIENT_BUFFER);
		return 0;
	}

	for (index = path_length; index > 0u; --index)
	{
		if (executable_path[index - 1u] == L'\\' || executable_path[index - 1u] == L'/')
		{
			executable_path[index - 1u] = L'\0';
			has_directory_separator = 1;
			break;
		}
	}

	if (!has_directory_separator)
	{
		silk_debug_report_failure("Resolve executable directory", E_INVALIDARG, ERROR_SUCCESS);
		return 0;
	}
	if (!SetCurrentDirectoryW(executable_path))
	{
		silk_debug_report_failure("SetCurrentDirectoryW(executable directory)", E_FAIL, GetLastError());
		return 0;
	}

	attributes = GetFileAttributesW(L"shader");
	if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0u)
	{
		DWORD error_code = attributes == INVALID_FILE_ATTRIBUTES ? GetLastError() : ERROR_DIRECTORY;
		silk_debug_report_failure("Executable-adjacent shader/ directory", E_FAIL, error_code);
		return 0;
	}

	attributes = GetFileAttributesW(L"textures");
	if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0u)
	{
		DWORD error_code = attributes == INVALID_FILE_ATTRIBUTES ? GetLastError() : ERROR_DIRECTORY;
		silk_debug_report_failure("Executable-adjacent textures/ directory", E_FAIL, error_code);
		return 0;
	}

	return 1;
}
