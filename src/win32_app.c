#include "app.h"
#include "debug.h"
#include "renderer_pick.h"
#include "silk_math.h"

#include <wchar.h>
#include <windowsx.h>

static void silk_win32_end_camera_gesture(HWND window, SilkApp *app, int release_capture)
{
	if (app == NULL)
		return;
	silk_pointer_state_end_camera_gesture(
		&app->left_button_state, &app->camera_gesture);
	SetCursor(LoadCursorW(NULL, IDC_ARROW));
	if (release_capture && GetCapture() == window)
		ReleaseCapture();
}

static int silk_win32_begin_left_button_press(
	HWND window,
	SilkApp *app,
	int pointer_x,
	int pointer_y)
{
	if (window == NULL || app == NULL ||
		!silk_pointer_state_begin_left(
			&app->left_button_state, &app->camera_gesture, 0))
	{
		return 0;
	}
	app->pointer_x = pointer_x;
	app->pointer_y = pointer_y;
	SetCapture(window);
	SetFocus(window);
	if (GetCapture() != window)
	{
		silk_pointer_state_cancel(
			&app->left_button_state, &app->camera_gesture);
		silk_debug_report_failure(
			"SetCapture(left-button gesture)", E_FAIL, ERROR_SUCCESS);
		return 0;
	}
	return 1;
}

static void silk_win32_end_stocking_interaction(
	HWND window,
	SilkApp *app,
	int release_capture,
	int preserve_for_settling)
{
	SilkStockingDrag *drag;

	if (app == NULL)
		return;

	if (app->left_button_state == SILK_LEFT_BUTTON_STATE_STOCKING_DRAG)
		silk_pointer_state_end_left(
			&app->left_button_state, &app->camera_gesture);
	drag = &app->stocking_interaction.drag;
	if (preserve_for_settling && drag->initialized == 1)
	{
		if (drag->held == 1)
		{
			SILK_DEBUG_LOG(
				"stocking drag released: raw_delta=%.7g tension=%.7g target=(%.7g,%.7g,%.7g); CPU patch retained for release settling.\n",
				(double)drag->raw_delta_length,
				(double)drag->raw_tension,
				(double)drag->target_body_local.x,
				(double)drag->target_body_local.y,
				(double)drag->target_body_local.z);
			if (!silk_stocking_end_drag(drag))
				silk_debug_report_failure("silk_stocking_end_drag(pointer release)", E_FAIL, ERROR_SUCCESS);
		}
		SetCursor(LoadCursorW(NULL, IDC_ARROW));
	}
	else
	{
		silk_stocking_destroy_patch(&app->stocking_interaction.leg_patch);
		silk_stocking_destroy_rise_patch(&app->stocking_interaction.rise_patch);
		ZeroMemory(&app->stocking_interaction, sizeof(app->stocking_interaction));
		SetCursor(LoadCursorW(NULL, IDC_ARROW));
	}

	if (release_capture && window != NULL && GetCapture() == window)
		ReleaseCapture();
}

static int silk_win32_stocking_drag_is_held(const SilkApp *app)
{
	return app != NULL &&
		app->stocking_interaction.kind != SILK_STOCKING_INTERACTION_NONE &&
		app->stocking_interaction.drag.initialized == 1 &&
		app->stocking_interaction.drag.held == 1;
}

/*
 * End a left-button gesture exactly as WM_LBUTTONUP would. The NONE case is
 * deliberately a no-op so an unrelated left-up cannot terminate right PAN.
 */
static int silk_win32_skirt_drag_is_held(const SilkApp *app)
{
	return app != NULL &&
		app->skirt_drag.initialized == 1 &&
		app->skirt_drag.held == 1;
}

static void silk_win32_end_skirt_interaction(
	HWND window,
	SilkApp *app,
	int release_capture)
{
	if (app == NULL)
		return;

	if (app->left_button_state == SILK_LEFT_BUTTON_STATE_SKIRT_DRAG)
		silk_pointer_state_end_left(
			&app->left_button_state, &app->camera_gesture);
	if (app->skirt_drag.initialized == 1 &&
		!silk_skirt_end_drag(
			&app->scene.skirt_simulation, &app->skirt_drag))
		silk_debug_report_failure(
			"silk_skirt_end_drag(pointer release)", E_FAIL, ERROR_SUCCESS);
	SetCursor(LoadCursorW(NULL, IDC_ARROW));
	if (release_capture && window != NULL && GetCapture() == window)
		ReleaseCapture();
}

static void silk_win32_end_left_button_press(
	HWND window,
	SilkApp *app,
	int release_capture)
{
	if (app == NULL)
		return;

	switch (app->left_button_state)
	{
		case SILK_LEFT_BUTTON_STATE_CAMERA_ORBIT:
			silk_win32_end_camera_gesture(window, app, 0);
			break;

		case SILK_LEFT_BUTTON_STATE_STOCKING_DRAG:
			silk_win32_end_stocking_interaction(window, app, 0, 1);
			break;

		case SILK_LEFT_BUTTON_STATE_SKIRT_DRAG:
			silk_win32_end_skirt_interaction(window, app, 0);
			break;

		case SILK_LEFT_BUTTON_STATE_CONSUMED:
			silk_pointer_state_end_left(
				&app->left_button_state, &app->camera_gesture);
			SetCursor(LoadCursorW(NULL, IDC_ARROW));
			break;

		case SILK_LEFT_BUTTON_STATE_NONE:
		default:
			return;
	}

	if (release_capture && window != NULL && GetCapture() == window)
		ReleaseCapture();
}

/* End right-button PAN exactly as WM_RBUTTONUP would. */
static void silk_win32_end_right_button_press(
	HWND window,
	SilkApp *app,
	int release_capture)
{
	if (app == NULL || app->camera_gesture != SILK_CAMERA_GESTURE_PAN)
		return;

	silk_pointer_state_end_right(
		&app->left_button_state, &app->camera_gesture);
	SetCursor(LoadCursorW(NULL, IDC_ARROW));
	if (release_capture && window != NULL && GetCapture() == window)
		ReleaseCapture();
}

void silk_win32_cancel_pointer_interaction(HWND window, SilkApp *app)
{
	if (app == NULL)
		return;

	/*
	 * Losing focus/capture is equivalent to releasing both physical mouse
	 * buttons. Run both owner-specific release transitions, then release the
	 * shared Win32 capture once after the state is consistent.
	 */
	silk_win32_end_left_button_press(window, app, 0);
	silk_win32_end_right_button_press(window, app, 0);

	/* Recover safely if an earlier failure left an inconsistent owner pair. */
	if (app->camera_gesture != SILK_CAMERA_GESTURE_NONE)
		silk_win32_end_camera_gesture(window, app, 0);
	if (silk_win32_stocking_drag_is_held(app))
		silk_win32_end_stocking_interaction(window, app, 0, 1);
	if (app->skirt_drag.initialized == 1)
		silk_win32_end_skirt_interaction(window, app, 0);

	/* Cancellation always leaves no left owner or camera movement active. */
	silk_pointer_state_cancel(
		&app->left_button_state, &app->camera_gesture);

	if (window != NULL && GetCapture() == window)
		ReleaseCapture();
}

/*
 * A released patch remains solver-owned while settling. A later stocking hit
 * may explicitly park it before constructing a replacement patch; other
 * regions remain available to their normal camera/consumed routing.
 */
static int silk_win32_stocking_release_is_settling(const SilkApp *app)
{
	return app != NULL &&
		app->stocking_interaction.kind != SILK_STOCKING_INTERACTION_NONE &&
		app->stocking_interaction.drag.initialized == 1 &&
		app->stocking_interaction.drag.held == 0;
}

static int silk_win32_stocking_interaction_blocks_camera(const SilkApp *app)
{
	return app != NULL &&
		app->stocking_interaction.kind != SILK_STOCKING_INTERACTION_NONE &&
		!silk_win32_stocking_release_is_settling(app);
}

static int silk_win32_client_size(HWND window, int *width, int *height)
{
	RECT client_rect;
	if (width == NULL || height == NULL || !GetClientRect(window, &client_rect))
		return 0;
	*width = (int)(client_rect.right - client_rect.left);
	*height = (int)(client_rect.bottom - client_rect.top);
	return *width > 0 && *height > 0;
}

static LRESULT CALLBACK silk_win32_window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	SilkApp *app = (SilkApp *)GetWindowLongPtrW(window, GWLP_USERDATA);
	SilkPointerMoveAction pointer_move_action = SILK_POINTER_MOVE_NONE;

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

		case WM_LBUTTONDOWN:
			if (app == NULL ||
				!silk_pointer_state_can_begin(
					&app->left_button_state,
					&app->camera_gesture,
					silk_win32_stocking_interaction_blocks_camera(app)))
			{
				return 0;
			}

			/*
			 * Acquire a single left-button owner before classifying the hit.
			 * CONSUMED is the safe default: invalid/blocked/settling hits cannot
			 * fall through to orbit, and no second area test runs before button-up.
			 */
			{
				const int release_settling =
					silk_win32_stocking_release_is_settling(app);
				SilkRendererPick pick = {0};
				SilkRendererPickRegion pick_region;
				const int pointer_x = GET_X_LPARAM(lparam);
				const int pointer_y = GET_Y_LPARAM(lparam);
				int client_width;
				int client_height;

				if (!silk_win32_begin_left_button_press(
						window, app, pointer_x, pointer_y))
					return 0;

				if (!app->renderer.initialized ||
					app->renderer.resize_pending ||
					!silk_win32_client_size(window, &client_width, &client_height) ||
					(UINT)client_width != app->renderer.width ||
					(UINT)client_height != app->renderer.height ||
					pointer_x < 0 || pointer_y < 0 ||
					pointer_x >= client_width || pointer_y >= client_height)
				{
					SILK_DEBUG_LOG(
						"left pointer press captured but hit-test skipped: renderer viewport is not current.\n");
					return 0;
				}

				if (!silk_renderer_pick_surface(
						&app->scene,
						&app->camera,
						&app->body_transform,
						(float)pointer_x,
						(float)pointer_y,
						(float)client_width,
						(float)client_height,
						&pick))
				{
					silk_debug_report_failure(
						"silk_renderer_pick_surface(left pointer)", E_FAIL, ERROR_SUCCESS);
					return 0;
				}

				pick_region = silk_renderer_pick_classify_region(&pick);

				if (pick_region == SILK_RENDERER_PICK_REGION_SKIRT)
				{
					/* Only the visible outer skirt accepts a direct drag. */
					if (pick.surface != SILK_RENDERER_PICK_SURFACE_SKIRT ||
						!silk_skirt_begin_drag(
							&app->scene.skirt_simulation,
							&pick,
							app->camera.forward,
							&app->body_transform,
							&app->skirt_drag))
					{
						SILK_DEBUG_LOG(
							"left pointer locked on non-draggable skirt surface=%u triangle=%llu; press consumed until button-up.\n",
							(unsigned int)pick.surface,
							(unsigned long long)pick.triangle_index);
						return 0;
					}
					if (!silk_pointer_state_begin_skirt_drag(
							&app->left_button_state, &app->camera_gesture))
					{
						SILK_DEBUG_LOG(
							"skirt drag owner transition rejected; releasing the new pin set.\n");
						silk_win32_end_skirt_interaction(window, app, 0);
						return 0;
					}
					SetCursor(LoadCursorW(NULL, IDC_HAND));
					SILK_DEBUG_LOG(
						"outer skirt drag selected: triangle=%llu pins=%zu; independent skirt owner locked until release.\n",
						(unsigned long long)pick.triangle_index,
						app->skirt_drag.pin_count);
					return 0;
				}

				if (pick_region == SILK_RENDERER_PICK_REGION_BACKGROUND ||
					pick_region == SILK_RENDERER_PICK_REGION_OTHER)
				{
					if (!silk_pointer_state_begin_orbit(
							&app->left_button_state, &app->camera_gesture))
					{
						SILK_DEBUG_LOG("camera orbit owner transition rejected; left press remains consumed.\n");
						return 0;
					}
					SetCursor(LoadCursorW(NULL, IDC_SIZEALL));
					SILK_DEBUG_LOG(
						"left pointer classified outside hosiery/skirt region=%u surface=%u; camera orbit owner locked until button-up.\n",
						(unsigned int)pick_region,
						(unsigned int)pick.surface);
					return 0;
				}

				if (pick_region != SILK_RENDERER_PICK_REGION_STOCKING)
				{
					SILK_DEBUG_LOG(
						"left pointer hit classification invalid (disposition=%u surface=%u); press remains consumed until button-up.\n",
						(unsigned int)pick.disposition,
						(unsigned int)pick.surface);
					return 0;
				}

				if (pick_region == SILK_RENDERER_PICK_REGION_STOCKING)
				{
					size_t chart_index;
					int patch_built = 0;

					if (release_settling)
					{
						if (!silk_stocking_park_released_patch(
								&app->stocking_interaction.leg_patch,
								&app->stocking_interaction.rise_patch,
								&app->stocking_interaction.drag,
								app->scene.stockings))
						{
							silk_debug_report_failure(
								"silk_stocking_park_released_patch(re-grab)",
								E_FAIL, ERROR_SUCCESS);
							return 0;
						}

						/*
						 * Match silk.html beginGrab(): retain this press's hit/contact
						 * data, park the previous patch, then build its replacement.
						 */
						ZeroMemory(&app->stocking_interaction,
							sizeof(app->stocking_interaction));
						app->stocking_render_upload_pending = 1;
						SILK_DEBUG_LOG(
							"released stocking patch parked for immediate re-grab; rebuilding from the captured hit.\n");
					}

					if (pick.surface == SILK_RENDERER_PICK_SURFACE_STOCKING_LEFT)
						chart_index = 0u;
					else if (pick.surface == SILK_RENDERER_PICK_SURFACE_STOCKING_RIGHT)
						chart_index = 1u;
					else
					{
						SILK_DEBUG_LOG(
							"stocking pick has unsupported surface=%u; left press consumed until button-up.\n",
							(unsigned int)pick.surface);
						return 0;
					}

					if (pick.position.y >= 0.02f && pick.position.y <= 2.72f)
					{
						patch_built = release_settling ?
							silk_stocking_build_leg_patch_from_captured_hit(
								&app->scene.profiles,
								&app->scene.stockings[chart_index],
								&pick,
								&app->stocking_interaction.leg_patch) :
							silk_stocking_build_leg_patch(
								&app->scene.profiles,
								&app->scene.stockings[chart_index],
								&pick,
								&app->stocking_interaction.leg_patch);
						if (patch_built)
							app->stocking_interaction.kind =
								SILK_STOCKING_INTERACTION_LEG_PATCH;
					}
					else if (pick.position.y > 2.72f)
					{
						patch_built = release_settling ?
							silk_stocking_build_rise_patch_from_captured_hit(
								&app->scene.rise_stitches,
								app->scene.stockings,
								&pick,
								&app->stocking_interaction.rise_patch) :
							silk_stocking_build_rise_patch(
								&app->scene.rise_stitches,
								app->scene.stockings,
								&pick,
								&app->stocking_interaction.rise_patch);
						if (patch_built)
							app->stocking_interaction.kind =
								SILK_STOCKING_INTERACTION_RISE_PATCH;
					}

					if (!patch_built)
					{
						SILK_DEBUG_LOG(
							"stocking patch selection rejected: surface=%u y=%.7g triangle=%llu; left press consumed until button-up.\n",
							(unsigned int)pick.surface,
							(double)pick.position.y,
							(unsigned long long)pick.triangle_index);
						return 0;
					}

					app->stocking_interaction.pick = pick;
					if (!silk_stocking_begin_drag_with_transform(
							&pick,
							app->camera.forward,
							&app->body_transform,
							&app->stocking_interaction.drag))
					{
						silk_debug_report_failure(
							"silk_stocking_begin_drag", E_FAIL, ERROR_SUCCESS);
						silk_stocking_destroy_patch(
							&app->stocking_interaction.leg_patch);
						silk_stocking_destroy_rise_patch(
							&app->stocking_interaction.rise_patch);
						ZeroMemory(&app->stocking_interaction,
							sizeof(app->stocking_interaction));
						return 0;
					}

					if (!silk_pointer_state_begin_stocking_drag(
							&app->left_button_state, &app->camera_gesture))
					{
						SILK_DEBUG_LOG("stocking drag owner transition rejected; left press remains consumed.\n");
						silk_win32_end_stocking_interaction(window, app, 0, 0);
						return 0;
					}
					SetCursor(LoadCursorW(NULL, IDC_HAND));
					if (app->stocking_interaction.kind ==
						SILK_STOCKING_INTERACTION_LEG_PATCH)
					{
						SILK_DEBUG_LOG(
							"stocking leg patch selected: side=%d nodes=%zu neighbors=%zu; left-button owner locked until release.\n",
							app->stocking_interaction.leg_patch.side,
							app->stocking_interaction.leg_patch.node_count,
							app->stocking_interaction.leg_patch.neighbor_count);
					}
					else
					{
						SILK_DEBUG_LOG(
							"stocking rise patch selected: nodes=%zu copies=%zu neighbors=%zu; left-button owner locked until release.\n",
							app->stocking_interaction.rise_patch.node_count,
							app->stocking_interaction.rise_patch.copy_count,
							app->stocking_interaction.rise_patch.neighbor_count);
					}
					return 0;
				}

				SILK_DEBUG_LOG("left stocking region dispatch unexpectedly fell through; press remains consumed.\n");
				return 0;
			}

		case WM_RBUTTONDOWN:
			if (app == NULL ||
				!silk_pointer_state_begin_pan(
					&app->left_button_state,
					&app->camera_gesture,
					silk_win32_stocking_interaction_blocks_camera(app)))
			{
				return 0;
			}
			app->pointer_x = GET_X_LPARAM(lparam);
			app->pointer_y = GET_Y_LPARAM(lparam);
			SetCapture(window);
			SetFocus(window);
			if (GetCapture() != window)
			{
				silk_debug_report_failure("SetCapture(camera gesture)", E_FAIL, GetLastError());
				silk_win32_end_camera_gesture(window, app, 0);
				return 0;
			}
			SetCursor(LoadCursorW(NULL, IDC_SIZEALL));
			return 0;

		case WM_MOUSEMOVE:
			if (app != NULL)
			{
				pointer_move_action = silk_pointer_state_move_action(
					&app->left_button_state,
					&app->camera_gesture,
					silk_win32_stocking_drag_is_held(app),
					silk_win32_skirt_drag_is_held(app));
			}
			if (pointer_move_action == SILK_POINTER_MOVE_CONSUMED)
				return 0;
			if (pointer_move_action == SILK_POINTER_MOVE_STOCKING_DRAG)
			{
				int client_width;
				int client_height;

				app->pointer_x = GET_X_LPARAM(lparam);
				app->pointer_y = GET_Y_LPARAM(lparam);
				SetCursor(LoadCursorW(NULL, IDC_HAND));
				if (app->renderer.initialized &&
					!app->renderer.resize_pending &&
					silk_win32_client_size(window, &client_width, &client_height) &&
					(UINT)client_width == app->renderer.width &&
					(UINT)client_height == app->renderer.height &&
					!silk_stocking_update_drag_target(
						&app->camera,
						(float)app->pointer_x,
						(float)app->pointer_y,
						(float)client_width,
						(float)client_height,
						&app->body_transform,
						&app->stocking_interaction.drag))
				{
					SILK_DEBUG_LOG("stocking drag target update rejected; previous target retained.\n");
				}
				return 0;
			}
			if (pointer_move_action == SILK_POINTER_MOVE_SKIRT_DRAG)
			{
				int client_width;
				int client_height;

				app->pointer_x = GET_X_LPARAM(lparam);
				app->pointer_y = GET_Y_LPARAM(lparam);
				SetCursor(LoadCursorW(NULL, IDC_HAND));
				if (app->renderer.initialized &&
					!app->renderer.resize_pending &&
					silk_win32_client_size(window, &client_width, &client_height) &&
					(UINT)client_width == app->renderer.width &&
					(UINT)client_height == app->renderer.height &&
					!silk_skirt_update_drag_target(
						&app->camera,
						(float)app->pointer_x,
						(float)app->pointer_y,
						(float)client_width,
						(float)client_height,
						&app->body_transform,
						&app->skirt_drag))
					SILK_DEBUG_LOG("skirt drag target update rejected; previous target retained.\n");
				return 0;
			}
			if (app != NULL &&
				pointer_move_action == SILK_POINTER_MOVE_CAMERA_GESTURE)
			{
				int x = GET_X_LPARAM(lparam);
				int y = GET_Y_LPARAM(lparam);
				int dx = x - app->pointer_x;
				int dy = y - app->pointer_y;
				int client_width;
				int client_height;
				app->pointer_x = x;
				app->pointer_y = y;
				SetCursor(LoadCursorW(NULL, IDC_SIZEALL));
				if ((dx == 0 && dy == 0) ||
					!silk_win32_client_size(window, &client_width, &client_height))
					return 0;

				if (app->camera_gesture == SILK_CAMERA_GESTURE_ROTATE)
				{
					if (!silk_camera_rotate_by_pointer_delta(
							&app->camera, (float)dx, (float)dy, (float)client_width))
					{
						silk_debug_report_failure(
							"silk_camera_rotate_by_pointer_delta(mouse move)",
							E_FAIL, ERROR_SUCCESS);
					}
				}
				else if (app->camera_gesture == SILK_CAMERA_GESTURE_PAN)
				{
					if (!silk_camera_pan(&app->camera, (float)dx, (float)dy, (float)client_height))
						silk_debug_report_failure("silk_camera_pan(mouse move)", E_FAIL, ERROR_SUCCESS);
				}
				return 0;
			}
			break;

		case WM_MOUSEWHEEL:
			if (app != NULL &&
				silk_pointer_state_can_begin(
					&app->left_button_state,
					&app->camera_gesture,
					silk_win32_stocking_interaction_blocks_camera(app)))
			{
				POINT pointer = {GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
				int client_width;
				int client_height;
				int wheel_delta = GET_WHEEL_DELTA_WPARAM(wparam);

				if (!ScreenToClient(window, &pointer))
				{
					silk_debug_report_failure("ScreenToClient(WM_MOUSEWHEEL)", E_FAIL, GetLastError());
					break;
				}
				if (!silk_win32_client_size(window, &client_width, &client_height) ||
					pointer.x < 0 || pointer.y < 0 ||
					pointer.x >= client_width || pointer.y >= client_height)
					break;
				if (wheel_delta != 0 &&
					!silk_camera_zoom_at(
						&app->camera,
						(float)wheel_delta,
						(float)pointer.x,
						(float)pointer.y,
						(float)client_width,
						(float)client_height))
					silk_debug_report_failure("silk_camera_zoom_at(mouse wheel)", E_FAIL, ERROR_SUCCESS);
				return 0;
			}
			break;

		case WM_LBUTTONUP:
			if (app != NULL)
				silk_win32_end_left_button_press(window, app, 1);
			return 0;

		case WM_RBUTTONUP:
			if (app != NULL)
				silk_win32_end_right_button_press(window, app, 1);
			return 0;

		case WM_CAPTURECHANGED:
			if (app != NULL && (HWND)lparam != window)
				silk_win32_cancel_pointer_interaction(window, app);
			return 0;

		case WM_CANCELMODE:
		case WM_KILLFOCUS:
			if (app != NULL)
				silk_win32_cancel_pointer_interaction(window, app);
			return 0;

		case WM_ACTIVATEAPP:
			if (wparam == FALSE && app != NULL)
				silk_win32_cancel_pointer_interaction(window, app);
			break;

		case WM_CONTEXTMENU:
			return 0;

		case WM_KEYDOWN:
			if (wparam == VK_ESCAPE)
			{
				PostMessageW(window, WM_CLOSE, 0u, 0);
				return 0;
			}
			break;

		case WM_SETCURSOR:
			if (app != NULL && LOWORD(lparam) == HTCLIENT)
			{
				if (app->left_button_state == SILK_LEFT_BUTTON_STATE_CONSUMED)
				{
					SetCursor(LoadCursorW(NULL, IDC_ARROW));
					return TRUE;
				}
				if (silk_win32_stocking_drag_is_held(app) ||
					silk_win32_skirt_drag_is_held(app))
				{
					SetCursor(LoadCursorW(NULL, IDC_HAND));
					return TRUE;
				}
				if (app->camera_gesture != SILK_CAMERA_GESTURE_NONE)
				{
					SetCursor(LoadCursorW(NULL, IDC_SIZEALL));
					return TRUE;
				}
				if (app->stocking_interaction.kind != SILK_STOCKING_INTERACTION_NONE)
				{
					SetCursor(LoadCursorW(NULL, IDC_ARROW));
					return TRUE;
				}
			}
			break;

		case WM_SIZE:
			if (app != NULL)
			{
				/*
				 * Cancel only a Silk-owned gesture. WM_SIZE also occurs in the
				 * system's non-client sizing loop, where idle capture is not ours.
				 */
				if (silk_pointer_state_has_active_owner(
						&app->left_button_state,
						&app->camera_gesture,
						silk_win32_stocking_drag_is_held(app)))
				{
					silk_win32_cancel_pointer_interaction(window, app);
				}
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
			if (app != NULL)
				silk_win32_cancel_pointer_interaction(window, app);
			SILK_DEBUG_LOG("window close requested; leaving HWND alive until renderer cleanup.\n");
			if (app != NULL)
				app->running = 0;
			PostQuitMessage(0);
			return 0;

		case WM_DESTROY:
			if (app != NULL)
				silk_win32_cancel_pointer_interaction(window, app);
			SILK_DEBUG_LOG("window destroyed; posting WM_QUIT.\n");
			if (app != NULL)
				app->running = 0;
			PostQuitMessage(0);
			return 0;

		default:
			break;
	}

	return DefWindowProcW(window, message, wparam, lparam);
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

#ifdef SILK_DEBUG
static int silk_win32_input_test_check(int condition, const char *label)
{
	if (!condition)
	{
		SILK_DEBUG_LOG("Win32 input integration FAIL: %s\n", label);
		return 0;
	}

	SILK_DEBUG_LOG("Win32 input integration PASS: %s\n", label);
	return 1;
}

int silk_win32_run_input_integration_tests(void)
{
	static const wchar_t test_class_name[] = L"SilkNativeD3D11InputTestWindow";
	SilkApp app;
	WNDCLASSEXW window_class;
	HINSTANCE instance = GetModuleHandleW(NULL);
	HWND window = NULL;
	HWND focus_control = NULL;
	HWND previous_foreground = GetForegroundWindow();
	HWND previous_focus = NULL;
	POINT wheel_point;
	POINT outside_point;
	int client_width;
	int client_height;
	int passed = 0;
	int total = 0;
	int success = 0;
	int test_class_registered = 0;

	ZeroMemory(&app, sizeof(app));
	app.instance = instance;
	if (instance == NULL || !silk_camera_initialize(&app.camera))
	{
		SILK_DEBUG_LOG("Win32 input integration FAIL: test instance or camera initialization.\n");
		return 0;
	}

	ZeroMemory(&window_class, sizeof(window_class));
	window_class.cbSize = sizeof(window_class);
	window_class.style = CS_HREDRAW | CS_VREDRAW;
	window_class.lpfnWndProc = silk_win32_window_proc;
	window_class.hInstance = instance;
	window_class.hCursor = LoadCursorW(NULL, IDC_ARROW);
	window_class.lpszClassName = test_class_name;
	if (window_class.hCursor == NULL)
		goto cleanup;

	{
		ATOM class_atom = RegisterClassExW(&window_class);
		if (class_atom == 0)
		{
			if (GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
				goto cleanup;
		}
		else
		{
			test_class_registered = 1;
		}
	}

	window = CreateWindowExW(
		0u,
		test_class_name,
		L"Silk Debug Win32 input integration",
		WS_OVERLAPPEDWINDOW,
		CW_USEDEFAULT,
		CW_USEDEFAULT,
		520,
		380,
		NULL,
		NULL,
		instance,
		&app);
	if (window == NULL)
		goto cleanup;
	app.window = window;

	focus_control = CreateWindowExW(
		0u,
		L"EDIT",
		L"",
		WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
		8,
		8,
		120,
		24,
		window,
		NULL,
		instance,
		NULL);
	if (focus_control == NULL)
		goto cleanup;

	/*
	 * SetCapture is restricted to the foreground window. The isolated test
	 * HWND is therefore shown and activated before exercising capture.
	 */
	ShowWindow(window, SW_SHOW);
	UpdateWindow(window);
	if (GetForegroundWindow() != window)
		SetForegroundWindow(window);
	if (GetForegroundWindow() != window)
	{
		SILK_DEBUG_LOG(
			"Win32 input integration FAIL: Windows did not grant foreground activation to the isolated test window.\n");
		goto cleanup;
	}

#define SILK_WIN32_INPUT_TEST_CHECK(expression, label) \
	do \
	{ \
		++total; \
		if (!silk_win32_input_test_check((expression), (label))) \
			goto cleanup; \
		++passed; \
	} while (0)

	SILK_WIN32_INPUT_TEST_CHECK(
		GetCapture() != window &&
		app.left_button_state == SILK_LEFT_BUTTON_STATE_NONE &&
		app.camera_gesture == SILK_CAMERA_GESTURE_NONE,
		"isolated window starts without a pointer owner or capture");

	SendMessageW(window, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(24, 40));
	SILK_WIN32_INPUT_TEST_CHECK(
		GetCapture() == window &&
		app.left_button_state == SILK_LEFT_BUTTON_STATE_CONSUMED,
		"left press acquires the real HWND capture and a press-scoped owner");

	SendMessageW(window, WM_RBUTTONDOWN, MK_RBUTTON, MAKELPARAM(32, 48));
	SILK_WIN32_INPUT_TEST_CHECK(
		GetCapture() == window &&
		app.left_button_state == SILK_LEFT_BUTTON_STATE_CONSUMED &&
		app.camera_gesture == SILK_CAMERA_GESTURE_NONE,
		"right pan cannot begin while the left gesture owns the pointer");

	SendMessageW(window, WM_LBUTTONUP, 0u, MAKELPARAM(24, 40));
	SILK_WIN32_INPUT_TEST_CHECK(
		GetCapture() != window &&
		app.left_button_state == SILK_LEFT_BUTTON_STATE_NONE,
		"left release clears only its owner and releases the HWND capture");

	SendMessageW(window, WM_RBUTTONDOWN, MK_RBUTTON, MAKELPARAM(30, 50));
	SILK_WIN32_INPUT_TEST_CHECK(
		GetCapture() == window &&
		app.camera_gesture == SILK_CAMERA_GESTURE_PAN,
		"right press begins camera pan and acquires capture");

	if (!silk_win32_client_size(window, &client_width, &client_height))
		goto cleanup;
	{
		const SilkVec3 previous_focus_position = app.camera.focus;
		SendMessageW(
			window,
			WM_MOUSEMOVE,
			MK_RBUTTON,
			MAKELPARAM(client_width + 18, client_height + 14));
		SILK_WIN32_INPUT_TEST_CHECK(
			app.camera.focus.x != previous_focus_position.x ||
			app.camera.focus.y != previous_focus_position.y ||
			app.camera.focus.z != previous_focus_position.z,
			"captured mouse movement outside the client area continues camera pan");
	}

	SendMessageW(window, WM_LBUTTONUP, 0u, MAKELPARAM(30, 50));
	SILK_WIN32_INPUT_TEST_CHECK(
		GetCapture() == window &&
		app.camera_gesture == SILK_CAMERA_GESTURE_PAN,
		"an unrelated left-button release cannot terminate right-button pan");

	SendMessageW(window, WM_RBUTTONUP, 0u, MAKELPARAM(30, 50));
	SILK_WIN32_INPUT_TEST_CHECK(
		GetCapture() != window &&
		app.camera_gesture == SILK_CAMERA_GESTURE_NONE,
		"right release ends pan and releases capture");

	wheel_point.x = client_width / 2;
	wheel_point.y = client_height / 2;
	if (!ClientToScreen(window, &wheel_point))
		goto cleanup;
	{
		const float zoom_before = app.camera.zoom_factor;
		SendMessageW(
			window,
			WM_MOUSEWHEEL,
			MAKEWPARAM(0u, WHEEL_DELTA),
			MAKELPARAM(wheel_point.x, wheel_point.y));
		SILK_WIN32_INPUT_TEST_CHECK(
			silk_math_is_finite_float(app.camera.zoom_factor) &&
			app.camera.zoom_factor > 0.0f &&
			app.camera.zoom_factor > zoom_before,
			"wheel screen coordinates are converted to client coordinates before zoom");
	}

	outside_point.x = client_width + 8;
	outside_point.y = client_height + 8;
	if (!ClientToScreen(window, &outside_point))
		goto cleanup;
	{
		const float zoom_before = app.camera.zoom_factor;
		SendMessageW(
			window,
			WM_MOUSEWHEEL,
			MAKEWPARAM(0u, WHEEL_DELTA),
			MAKELPARAM(outside_point.x, outside_point.y));
		SILK_WIN32_INPUT_TEST_CHECK(
			app.camera.zoom_factor == zoom_before,
			"wheel input outside the client area is ignored");
	}

	SendMessageW(window, WM_RBUTTONDOWN, MK_RBUTTON, MAKELPARAM(30, 50));
	SILK_WIN32_INPUT_TEST_CHECK(
		GetCapture() == window &&
		app.camera_gesture == SILK_CAMERA_GESTURE_PAN,
		"capture-loss fixture establishes an active pan");
	ReleaseCapture();
	SILK_WIN32_INPUT_TEST_CHECK(
		GetCapture() != window &&
		app.camera_gesture == SILK_CAMERA_GESTURE_NONE &&
		app.left_button_state == SILK_LEFT_BUTTON_STATE_NONE,
		"real ReleaseCapture delivers WM_CAPTURECHANGED and clears the active owner");

	SendMessageW(window, WM_RBUTTONDOWN, MK_RBUTTON, MAKELPARAM(30, 50));
	previous_focus = SetFocus(focus_control);
	SILK_WIN32_INPUT_TEST_CHECK(
		previous_focus == window &&
		GetFocus() == focus_control &&
		app.camera_gesture == SILK_CAMERA_GESTURE_NONE &&
		app.left_button_state == SILK_LEFT_BUTTON_STATE_NONE,
		"real SetFocus to a child control delivers WM_KILLFOCUS and cancels the gesture");

	SetFocus(window);
	SendMessageW(window, WM_RBUTTONDOWN, MK_RBUTTON, MAKELPARAM(30, 50));
	SendMessageW(window, WM_CANCELMODE, 0u, 0);
	SILK_WIN32_INPUT_TEST_CHECK(
		GetCapture() != window &&
		app.camera_gesture == SILK_CAMERA_GESTURE_NONE &&
		app.left_button_state == SILK_LEFT_BUTTON_STATE_NONE,
		"WM_CANCELMODE clears the active pointer owner");

	SendMessageW(window, WM_RBUTTONDOWN, MK_RBUTTON, MAKELPARAM(30, 50));
	SendMessageW(window, WM_ACTIVATEAPP, FALSE, 0);
	SILK_WIN32_INPUT_TEST_CHECK(
		GetCapture() != window &&
		app.camera_gesture == SILK_CAMERA_GESTURE_NONE &&
		app.left_button_state == SILK_LEFT_BUTTON_STATE_NONE,
		"WM_ACTIVATEAPP(FALSE) message path clears the active pointer owner");

	SendMessageW(window, WM_RBUTTONDOWN, MK_RBUTTON, MAKELPARAM(30, 50));
	if (!SetWindowPos(
		window,
		NULL,
		0,
		0,
		560,
		410,
		SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE))
	{
		goto cleanup;
	}
	SILK_WIN32_INPUT_TEST_CHECK(
		GetCapture() != window &&
		app.camera_gesture == SILK_CAMERA_GESTURE_NONE &&
		app.left_button_state == SILK_LEFT_BUTTON_STATE_NONE &&
		app.renderer.resize_pending != 0,
		"real SetWindowPos-generated WM_SIZE cancels an active gesture");

	/*
	 * During non-client sizing Windows may own capture without a Silk gesture.
	 * The production WM_SIZE branch must not release that idle capture.
	 */
	(void)SetCapture(window);
	if (GetCapture() != window)
		goto cleanup;
	if (!SetWindowPos(
		window,
		NULL,
		0,
		0,
		580,
		430,
		SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE))
	{
		goto cleanup;
	}
	SILK_WIN32_INPUT_TEST_CHECK(
		GetCapture() == window &&
		app.left_button_state == SILK_LEFT_BUTTON_STATE_NONE &&
		app.camera_gesture == SILK_CAMERA_GESTURE_NONE,
		"idle WM_SIZE preserves capture when no Silk gesture owns the pointer");

	ReleaseCapture();
	success = 1;

cleanup:
	if (GetCapture() == window)
		ReleaseCapture();
	if (window != NULL)
	{
		ShowWindow(window, SW_HIDE);
		DestroyWindow(window);
	}
	if (test_class_registered)
		UnregisterClassW(test_class_name, instance);
	if (IsWindow(previous_foreground))
		SetForegroundWindow(previous_foreground);

	if (success)
		SILK_DEBUG_LOG(
			"Win32 input integration: %d/%d checks passed. This automated replay covers message/capture/focus/resize routing; WM_ACTIVATEAPP(FALSE) is message-injected, not a physical Alt+Tab test.\n",
			passed,
			total);
	else
		SILK_DEBUG_LOG(
			"Win32 input integration FAILED after %d/%d checks; setup, foreground activation, or a message-path assertion failed.\n",
			passed,
			total);

#undef SILK_WIN32_INPUT_TEST_CHECK
	return success;
}
#endif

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
