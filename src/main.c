#include "app.h"
#include "debug.h"
#include "jobs.h"

#include <float.h>
#include <math.h>
#include <stdint.h>

static void silk_main_show_error(const wchar_t *title, const wchar_t *message)
{
	MessageBoxW(NULL, message, title, MB_OK | MB_ICONERROR);
}


static int silk_main_update_body_transform(
	SilkApp *app,
	double elapsed_animation_seconds)
{
	double reflex_balance;
	double rotation;

	if (app == NULL || !isfinite(elapsed_animation_seconds) ||
		elapsed_animation_seconds < 0.0 ||
		!silk_body_pose_get_reflex_balance(&app->body_pose, &reflex_balance) ||
		!isfinite(app->body_swing.offset_x))
		return 0;

	rotation = -(double)app->body_swing.offset_x * 0.54 +
		reflex_balance * 0.018;
	if (rotation < -0.045)
		rotation = -0.045;
	else if (rotation > 0.045)
		rotation = 0.045;

	rotation += sin(elapsed_animation_seconds * 0.77) * 0.0022;
	if (!isfinite(rotation) || fabs(rotation) > (double)FLT_MAX)
		return 0;

	app->body_transform.rotation_z_radians = (float)rotation;
	app->body_transform.translation_x = (float)(sin(rotation) * 0.22);
	return isfinite((double)app->body_transform.translation_x);
}


static int silk_main_fixed_substep(SilkApp *app, double wind_time_seconds)
{
	SilkStockingInteraction *interaction;
	SilkSkirtStockingPull stocking_pull;
	const SilkSkirtStockingPull *stocking_pull_pointer = NULL;

	if (app == NULL || app->scene.initialized != 1)
		return 0;

	{
		int contact_cleared;
		SILK_DEBUG_CPU_BEGIN(skirt_contact_clear_timer);
		contact_cleared =
			silk_skirt_clear_collision_contact(&app->scene.skirt_hull);
		SILK_DEBUG_CPU_END(skirt_contact_clear_timer, "skirt.contact_clear");
		if (!contact_cleared)
		{
			silk_debug_report_failure("silk_skirt_clear_collision_contact(fixed substep)", E_FAIL, ERROR_SUCCESS);
			return 0;
		}
	}

	interaction = &app->stocking_interaction;
	if (interaction->kind == SILK_STOCKING_INTERACTION_LEG_PATCH ||
		interaction->kind == SILK_STOCKING_INTERACTION_RISE_PATCH)
	{
		if (interaction->drag.initialized != 1)
		{
			silk_debug_report_failure("active stocking interaction lost its drag state", E_FAIL, ERROR_SUCCESS);
			return 0;
		}
	}
	else if (interaction->kind != SILK_STOCKING_INTERACTION_NONE)
	{
		silk_debug_report_failure("invalid stocking interaction kind", E_INVALIDARG, ERROR_SUCCESS);
		return 0;
	}

	{
		const int held = interaction->kind != SILK_STOCKING_INTERACTION_NONE ?
			interaction->drag.held : 0;
		const SilkVec3 target_body_local =
			held == 1 ? interaction->drag.target_body_local :
				(SilkVec3){0.0f, 0.0f, 0.0f};
		const float held_tension =
			held == 1 ? interaction->drag.tension : 0.0f;
		int swing_step_succeeded;

		SILK_DEBUG_CPU_BEGIN(body_swing_timer);
		swing_step_succeeded = silk_body_swing_step(
			&app->body_swing,
			(double)SILK_SKIRT_FIXED_STEP_SECONDS,
			held,
			target_body_local,
			held_tension);
		SILK_DEBUG_CPU_END(body_swing_timer, "body.swing.fixed_step");
		if (!swing_step_succeeded)
		{
			silk_debug_report_failure("silk_body_swing_step(fixed substep)", E_FAIL, ERROR_SUCCESS);
			return 0;
		}
	}

	if (interaction->kind == SILK_STOCKING_INTERACTION_LEG_PATCH ||
		interaction->kind == SILK_STOCKING_INTERACTION_RISE_PATCH)
	{
		stocking_pull.held = interaction->drag.held;
		stocking_pull.origin = interaction->pick.position;
		stocking_pull.target = interaction->drag.target_body_local;
		stocking_pull_pointer = &stocking_pull;

		{
			int stocking_step_succeeded;
			SILK_DEBUG_CPU_BEGIN(stocking_step_timer);
			stocking_step_succeeded = silk_stocking_step_cpu_reference(
				interaction->kind == SILK_STOCKING_INTERACTION_LEG_PATCH
					? &interaction->leg_patch : NULL,
				interaction->kind == SILK_STOCKING_INTERACTION_RISE_PATCH
					? &interaction->rise_patch : NULL,
				&interaction->drag,
				app->scene.stockings,
				&app->scene.leg_colliders,
				&app->scene.skirt_hull,
				(float)SILK_SKIRT_FIXED_STEP_SECONDS);
			SILK_DEBUG_CPU_END(stocking_step_timer, "stocking.fixed_step");
			if (!stocking_step_succeeded)
			{
				silk_debug_report_failure("silk_stocking_step_cpu_reference(fixed substep)", E_FAIL, ERROR_SUCCESS);
				return 0;
			}
		}
	}
	/*
	 * A non-NULL stocking pull keeps the skirt awake during release settling;
	 * held=false suppresses the pull force while preserving that wake interval.
	 */
	{
		int skirt_step_succeeded;
		SILK_DEBUG_CPU_BEGIN(skirt_step_timer);
		skirt_step_succeeded = silk_skirt_step_cpu_reference(
			&app->scene.skirt_simulation,
			&app->scene.skirt_hull,
			stocking_pull_pointer,
			wind_time_seconds,
			1.0f);
		SILK_DEBUG_CPU_END(skirt_step_timer, "skirt.fixed_step");
		if (!skirt_step_succeeded)
		{
			silk_debug_report_failure("silk_skirt_step_cpu_reference(fixed substep)", E_FAIL, ERROR_SUCCESS);
			return 0;
		}
	}

	if (stocking_pull_pointer != NULL && interaction->drag.initialized == 0)
	{
		/* The stocking solver parked and destroyed the patch after release settling. */
		ZeroMemory(interaction, sizeof(*interaction));
		SILK_DEBUG_LOG("stocking release settling completed; CPU patch returned to its rest state.\n");
	}

	return 1;
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous_instance, LPSTR command_line, int show_command)
{
	SilkApp app;
	LARGE_INTEGER qpc_frequency;
	LARGE_INTEGER previous_ticks;
	LARGE_INTEGER current_ticks;
	MSG message;
	double simulation_accumulator_seconds = 0.0;
	double wind_clock_seconds = 0.0;
	double display_clock_seconds = 0.0;
	int exit_code = 0;

	(void)previous_instance;
	(void)command_line;
	ZeroMemory(&app, sizeof(app));
	app.instance = instance;
	app.body_transform = (SilkBodyTransform){0.0f, 0.0f};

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

	if (!silk_jobs_init(0u))
		SILK_DEBUG_LOG("CPU job pool unavailable; independent work will use caller-thread fallback.\n");
	else
		SILK_DEBUG_LOG("CPU job pool initialized: %u background workers plus caller thread.\n",
			silk_jobs_worker_count());

	if (!silk_scene_build_geometry(&app.scene))
	{
		silk_debug_report_failure("silk_scene_build_geometry", E_FAIL, ERROR_SUCCESS);
		silk_main_show_error(L"Silk Native - scene error", L"CPU scene geometry construction or validation failed. See diagnostics.");
		exit_code = 1;
		goto shutdown;
	}
	if (!silk_body_pose_initialize(&app.body_pose, &app.scene))
	{
		silk_debug_report_failure("silk_body_pose_initialize", E_FAIL, ERROR_SUCCESS);
		silk_main_show_error(
			L"Silk Native - body pose error",
			L"Source-derived leg-pose baselines or staging buffers could not be initialized.");
		exit_code = 1;
		goto shutdown;
	}
	SILK_DEBUG_LOG("CPU scene geometry and bilateral body-pose baselines initialized; leg skin, hosiery and skirt vertex streams are ready for dynamic updates.\n");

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
			const double fixed_step_seconds = SILK_SKIRT_FIXED_STEP_SECONDS;
			const double frame_dt_seconds =
				(double)(current_ticks.QuadPart - previous_ticks.QuadPart) /
				(double)qpc_frequency.QuadPart;
			unsigned int fixed_step_count = 0u;
			int stocking_state_changed = 0;
			int body_pose_changed = 0;
			int simulation_failed = 0;
			double clamped_frame_dt_seconds = frame_dt_seconds;

			/* Keep visual phase time independent from the clamped physics clock. */
			display_clock_seconds += frame_dt_seconds;

			if (clamped_frame_dt_seconds > 0.055)
				clamped_frame_dt_seconds = 0.055;

			/*
			 * The source reflex state advances once per display frame, before the
			 * fixed-step batch. Geometry, collision centres and CPU picking are
			 * committed together; the GPU streams are uploaded after simulation.
			 */
			{
				SilkStockingInteraction *interaction =
					&app.stocking_interaction;
				const int held =
					interaction->kind != SILK_STOCKING_INTERACTION_NONE &&
					interaction->drag.initialized == 1 &&
					interaction->drag.held == 1;
				const float tension =
					held ? interaction->drag.tension : 0.0f;
				int active_side = 1;
				SilkStockingPatch *leg_patch = NULL;
				SilkStockingRisePatch *rise_patch = NULL;

				if (interaction->kind == SILK_STOCKING_INTERACTION_LEG_PATCH)
				{
					leg_patch = &interaction->leg_patch;
					active_side = interaction->leg_patch.side;
				}
				else if (interaction->kind == SILK_STOCKING_INTERACTION_RISE_PATCH)
				{
					rise_patch = &interaction->rise_patch;
					active_side =
						interaction->rise_patch.anchor_chart_index == 0u ? -1 : 1;
				}

				if (!silk_body_pose_advance_reflex(
						&app.body_pose,
						clamped_frame_dt_seconds,
						held,
						tension,
						active_side) ||
					!silk_body_pose_apply(
						&app.body_pose,
						&app.scene,
						leg_patch,
						rise_patch,
						&body_pose_changed))
				{
					silk_debug_report_failure(
						"silk_body_pose_advance_reflex/apply",
						E_FAIL, ERROR_SUCCESS);
					silk_main_show_error(
						L"Silk Native - body pose error",
						L"Source-derived reflex pose could not be applied atomically to both leg charts.");
					exit_code = 4;
					break;
				}
				if (body_pose_changed)
				{
					app.leg_skin_render_upload_pending = 1;
					app.stocking_render_upload_pending = 1;
					stocking_state_changed = 1;
				}
			}

			wind_clock_seconds += clamped_frame_dt_seconds;
			simulation_accumulator_seconds += clamped_frame_dt_seconds;

			SILK_DEBUG_CPU_BEGIN(fixed_step_batch_timer);
			while (simulation_accumulator_seconds >= fixed_step_seconds)
			{
				double wind_time_seconds =
					wind_clock_seconds - simulation_accumulator_seconds + fixed_step_seconds;

				if (wind_time_seconds < 0.0)
					wind_time_seconds = 0.0;

				if (app.stocking_interaction.kind != SILK_STOCKING_INTERACTION_NONE)
					stocking_state_changed = 1;

				if (!silk_main_fixed_substep(&app, wind_time_seconds))
				{
					simulation_failed = 1;
					break;
				}

				simulation_accumulator_seconds -= fixed_step_seconds;
				++fixed_step_count;
			}
			SILK_DEBUG_CPU_END(fixed_step_batch_timer, "simulation.fixed_step_batch");

			if (simulation_failed)
			{
				silk_main_show_error(
					L"Silk Native - simulation error",
					L"CPU body/stocking/skirt fixed-step simulation failed. See diagnostics.");
				exit_code = 4;
				break;
			}

			if (app.scene.skirt_simulation.dirty)
			{
				int skirt_flush_succeeded;
				SILK_DEBUG_CPU_BEGIN(skirt_flush_timer);
				skirt_flush_succeeded = silk_skirt_flush_render_mesh(
					&app.scene.skirt_simulation, &app.scene.skirt_hull);
				SILK_DEBUG_CPU_END(skirt_flush_timer, "skirt.render_flush");
				if (!skirt_flush_succeeded)
				{
					silk_debug_report_failure(
						"silk_skirt_flush_render_mesh(post-substep)",
						E_FAIL, ERROR_SUCCESS);
					silk_main_show_error(
						L"Silk Native - skirt flush error",
						L"Skirt simulation could not update its render mesh. See diagnostics.");
					exit_code = 4;
					break;
				}
				{
					int skirt_upload_succeeded;
					SILK_DEBUG_CPU_BEGIN(skirt_upload_timer);
					skirt_upload_succeeded =
						silk_renderer_update_skirt_meshes(&app.renderer, &app.scene);
					SILK_DEBUG_CPU_END(skirt_upload_timer, "skirt.render_upload");
					if (!skirt_upload_succeeded)
					{
						silk_main_show_error(
							L"Silk Native - skirt upload error",
							L"Dynamic skirt vertex-buffer upload failed. See diagnostics.");
						exit_code = 4;
						break;
					}
				}
			}

			if ((fixed_step_count != 0u || body_pose_changed) &&
				app.stocking_interaction.kind != SILK_STOCKING_INTERACTION_NONE &&
				app.stocking_interaction.drag.initialized == 1)
			{
				int stocking_derived_succeeded;
				SILK_DEBUG_CPU_BEGIN(stocking_derived_timer);
				stocking_derived_succeeded = silk_stocking_update_derived_data(
					&app.stocking_interaction.leg_patch,
					&app.stocking_interaction.rise_patch,
					&app.stocking_interaction.drag,
					app.scene.stockings,
					&app.scene.rise_stitches);
				SILK_DEBUG_CPU_END(stocking_derived_timer, "stocking.derived_data");
				if (!stocking_derived_succeeded)
				{
					silk_debug_report_failure("silk_stocking_update_derived_data(post-substep)", E_FAIL, ERROR_SUCCESS);
					silk_main_show_error(
						L"Silk Native - stocking derived-data error",
						L"Stocking strain, normals, seams or bounds could not be updated. See diagnostics.");
					exit_code = 4;
					break;
				}
			}

			/*
			 * Skin and hosiery bounds/picking are already committed on the CPU.
			 * Publish both dynamic leg-skin streams after the fixed-step batch.
			 */
			if (app.leg_skin_render_upload_pending)
			{
				if (!silk_renderer_update_leg_skin_meshes(
						&app.renderer, &app.scene))
				{
					silk_main_show_error(
						L"Silk Native - leg-skin upload error",
						L"Dynamic leg-skin vertex-buffer upload failed. See diagnostics.");
					exit_code = 4;
					break;
				}
				app.leg_skin_render_upload_pending = 0;
			}

			/*
			 * Keep nearest-hit picking and the diagnostic image on the same
			 * current-state stocking positions/normals. Upload once after all
			 * fixed substeps, never from inside the solver.
			 */
			if (stocking_state_changed || app.stocking_render_upload_pending)
			{
				int stocking_upload_succeeded;
				SILK_DEBUG_CPU_BEGIN(stocking_upload_timer);
				stocking_upload_succeeded =
					silk_renderer_update_stocking_meshes(&app.renderer, &app.scene);
				SILK_DEBUG_CPU_END(stocking_upload_timer, "stocking.render_upload");
				if (!stocking_upload_succeeded)
				{
					silk_main_show_error(
						L"Silk Native - stocking upload error",
						L"Dynamic stocking vertex-buffer upload failed. See diagnostics.");
					exit_code = 4;
					break;
				}
				app.stocking_render_upload_pending = 0;
			}
		}


		if (!silk_main_update_body_transform(&app, wind_clock_seconds))
		{
			silk_debug_report_failure(
				"silk_main_update_body_transform",
				E_FAIL, ERROR_SUCCESS);
			silk_main_show_error(
				L"Silk Native - body transform error",
				L"Source-derived body rotation or translation could not be evaluated.");
			exit_code = 4;
			break;
		}

		{
			SILK_DEBUG_CPU_BEGIN(renderer_frame_timer);
			if (!silk_renderer_draw_frame(
					&app.renderer, &app.camera, &app.body_transform, display_clock_seconds))
			{
				SILK_DEBUG_CPU_END(renderer_frame_timer, "renderer.diagnostic_pass");
				silk_main_show_error(L"Silk Native - rendering error",
									 L"Direct3D rendering or Present failed. See HRESULT and device-removal diagnostics.");
				exit_code = 4;
				break;
			}
			SILK_DEBUG_CPU_END(renderer_frame_timer, "renderer.diagnostic_pass");
		}

		++app.frame_count;
		previous_ticks = current_ticks;
	}

shutdown:
	silk_win32_cancel_pointer_interaction(app.window, &app);
	silk_stocking_destroy_patch(&app.stocking_interaction.leg_patch);
	silk_stocking_destroy_rise_patch(&app.stocking_interaction.rise_patch);
	ZeroMemory(&app.stocking_interaction, sizeof(app.stocking_interaction));
	SILK_DEBUG_LOG("shutdown: renderer cleanup begin.\n");
	silk_renderer_destroy(&app.renderer);
	SILK_DEBUG_LOG("shutdown: renderer cleanup complete.\n");
	/* No worker may retain a scene pointer when the CPU owners are released. */
	silk_jobs_shutdown();
	silk_body_pose_destroy(&app.body_pose);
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
