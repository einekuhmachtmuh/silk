#include "core_app.h"

#include <math.h>
#include <string.h>

static int silk_core_app_has_stocking_patch(const SilkCoreApp *app)
{
	return app != NULL &&
		(app->stocking_leg_patch.initialized == 1 ||
			app->stocking_rise_patch.initialized == 1);
}

static int silk_core_app_active_stocking_side(const SilkCoreApp *app)
{
	if (app != NULL && app->stocking_leg_patch.initialized == 1)
		return app->stocking_leg_patch.side;
	if (app != NULL && app->stocking_rise_patch.initialized == 1)
		return app->stocking_rise_patch.anchor_chart_index == 0u ? -1 : 1;
	return 1;
}


static int silk_core_app_park_stocking_patch(SilkCoreApp *app)
{
	int has_leg_patch;
	int has_rise_patch;

	if (app == NULL ||
		(app->stocking_drag.initialized != 0 &&
			app->stocking_drag.initialized != 1) ||
		(app->stocking_drag.held != 0 && app->stocking_drag.held != 1) ||
		(app->stocking_drag.solver_initialized != 0 &&
			app->stocking_drag.solver_initialized != 1) ||
		(app->stocking_drag.initialized == 0 &&
			(app->stocking_drag.held != 0 ||
				app->stocking_drag.solver_initialized != 0)))
		return 0;

	if ((app->stocking_leg_patch.initialized != 0 &&
			app->stocking_leg_patch.initialized != 1) ||
		(app->stocking_rise_patch.initialized != 0 &&
			app->stocking_rise_patch.initialized != 1))
		return 0;

	has_leg_patch = app->stocking_leg_patch.initialized == 1;
	has_rise_patch = app->stocking_rise_patch.initialized == 1;
	if (!has_leg_patch && !has_rise_patch)
		return app->stocking_drag.initialized == 0 &&
			app->stocking_drag.held == 0;

	if (has_leg_patch == has_rise_patch ||
		app->stocking_drag.initialized != 1 ||
		app->stocking_drag.held != 0)
		return 0;

	if (!silk_stocking_park_released_patch(
			&app->stocking_leg_patch,
			&app->stocking_rise_patch,
			&app->stocking_drag,
			app->scene.stockings))
		return 0;

	app->stocking_drag_origin_body_local = (SilkVec3){0.0f, 0.0f, 0.0f};
	return 1;
}

static int silk_core_app_fixed_step(SilkCoreApp *app)
{
	int has_leg_patch;
	int has_rise_patch;
	SilkSkirtStockingPull stocking_pull = {0};
	const SilkSkirtStockingPull *stocking_pull_pointer = NULL;
	double wind_time;
	const int stocking_held = app != NULL &&
		app->stocking_drag.initialized == 1 && app->stocking_drag.held == 1;
	const SilkVec3 swing_target = stocking_held
		? app->stocking_drag.target_body_local
		: (SilkVec3){0.0f, 0.0f, 0.0f};
	const float swing_tension = stocking_held
		? app->stocking_drag.tension
		: 0.0f;

	if (app == NULL || app->initialized != 1 ||
		(app->stocking_leg_patch.initialized != 0 &&
			app->stocking_leg_patch.initialized != 1) ||
		(app->stocking_rise_patch.initialized != 0 &&
			app->stocking_rise_patch.initialized != 1) ||
		(app->stocking_drag.initialized != 0 &&
			app->stocking_drag.initialized != 1) ||
		(app->stocking_drag.held != 0 && app->stocking_drag.held != 1) ||
		(app->stocking_drag.solver_initialized != 0 &&
			app->stocking_drag.solver_initialized != 1) ||
		(app->stocking_drag.initialized == 0 &&
			(app->stocking_drag.held != 0 ||
				app->stocking_drag.solver_initialized != 0)) ||
		(app->skirt_drag.initialized != 0 &&
			app->skirt_drag.initialized != 1) ||
		(app->skirt_drag.held != 0 && app->skirt_drag.held != 1) ||
		(app->skirt_drag.initialized == 0 &&
			app->skirt_drag.held != 0) ||
		(app->skirt_drag.initialized == 1 &&
			app->skirt_drag.held != 1) ||
		(app->stocking_drag.held == 1 &&
			app->active_drag_owner != SILK_CORE_INPUT_OWNER_STOCKING_DRAG) ||
		(app->skirt_drag.initialized == 1 &&
			app->active_drag_owner != SILK_CORE_INPUT_OWNER_SKIRT_DRAG) ||
		(app->active_drag_owner == SILK_CORE_INPUT_OWNER_STOCKING_DRAG &&
			app->stocking_drag.held != 1) ||
		(app->active_drag_owner == SILK_CORE_INPUT_OWNER_SKIRT_DRAG &&
			app->skirt_drag.initialized != 1) ||
		(app->active_drag_owner == SILK_CORE_INPUT_OWNER_NONE &&
			(app->stocking_drag.held != 0 ||
				app->skirt_drag.initialized != 0)))
		return 0;

	wind_time =
		app->simulation_time_seconds + SILK_CORE_FIXED_STEP_SECONDS;
	if (!isfinite(wind_time) ||
		!silk_skirt_clear_collision_contact(&app->scene.skirt_hull) ||
		!silk_body_swing_step(
			&app->body_swing,
			SILK_CORE_FIXED_STEP_SECONDS,
			stocking_held,
			swing_target,
			swing_tension))
		return 0;

	has_leg_patch = app->stocking_leg_patch.initialized == 1;
	has_rise_patch = app->stocking_rise_patch.initialized == 1;
	if (has_leg_patch == has_rise_patch &&
		(has_leg_patch || app->stocking_drag.initialized != 0))
		return 0;

	if (app->stocking_drag.initialized == 1)
	{
		if (app->stocking_drag.held != 0 && app->stocking_drag.held != 1)
			return 0;
		stocking_pull.held = app->stocking_drag.held;
		stocking_pull.origin = app->stocking_drag_origin_body_local;
		stocking_pull.target = app->stocking_drag.target_body_local;
		stocking_pull_pointer = &stocking_pull;
	}

	if (has_leg_patch || has_rise_patch)
	{
		if (!silk_stocking_step_cpu_reference(
				&app->stocking_leg_patch,
				&app->stocking_rise_patch,
				&app->stocking_drag,
				app->scene.stockings,
				&app->scene.leg_colliders,
				&app->scene.skirt_hull,
				(float)SILK_CORE_FIXED_STEP_SECONDS))
			return 0;
	}

	if (app->skirt_drag.initialized == 1)
	{
		if (!silk_skirt_step_cpu_reference_with_drag(
				&app->scene.skirt_simulation,
				&app->scene.skirt_hull,
				stocking_pull_pointer,
				&app->skirt_drag,
				wind_time,
				1.0f))
			return 0;
	}
	else
	{
		if (app->skirt_drag.initialized != 0 ||
			!silk_skirt_step_cpu_reference(
				&app->scene.skirt_simulation,
				&app->scene.skirt_hull,
				stocking_pull_pointer,
				wind_time,
				1.0f))
			return 0;
	}

	app->simulation_time_seconds = wind_time;
	return 1;
}

int silk_core_app_validate(const SilkCoreApp *app)
{
	SilkRendererRay ray;
	double reflex_balance;
	int has_leg_patch;
	int has_rise_patch;
	int has_stocking_patch;

	if (app == NULL ||
		app->initialized != 1 ||
		!silk_scene_validate_geometry(&app->scene) ||
		app->body_pose.initialized != 1 || app->body_pose.state == NULL ||
		!silk_body_pose_get_reflex_balance(&app->body_pose, &reflex_balance) ||
		!isfinite(app->animation_time_seconds) || app->animation_time_seconds < 0.0 ||
		!isfinite(app->body_swing.offset_x) ||
		!isfinite(app->body_swing.offset_y) ||
		!isfinite(app->body_swing.velocity_x) ||
		!isfinite(app->body_swing.velocity_y) ||
		!isfinite(app->body_swing.tension) || app->body_swing.tension < 0.0 ||
		!isfinite(app->body_transform.rotation_z_radians) ||
		!isfinite(app->body_transform.translation_x) ||
		!isfinite(app->simulation_time_seconds) ||
		!isfinite(app->fixed_step_accumulator_seconds) ||
		app->fixed_step_accumulator_seconds < 0.0 ||
		app->fixed_step_accumulator_seconds >= SILK_CORE_FIXED_STEP_SECONDS + 1.0e-12 ||
		(app->stocking_leg_patch.initialized != 0 &&
			app->stocking_leg_patch.initialized != 1) ||
		(app->stocking_rise_patch.initialized != 0 &&
			app->stocking_rise_patch.initialized != 1) ||
		(app->stocking_drag.initialized != 0 &&
			app->stocking_drag.initialized != 1) ||
		(app->stocking_drag.held != 0 && app->stocking_drag.held != 1) ||
		(app->stocking_drag.solver_initialized != 0 &&
			app->stocking_drag.solver_initialized != 1) ||
		(app->stocking_drag.initialized == 0 &&
			app->stocking_drag.held != 0) ||
		(app->skirt_drag.initialized != 0 && app->skirt_drag.initialized != 1) ||
		(app->skirt_drag.held != 0 && app->skirt_drag.held != 1) ||
		(app->skirt_drag.initialized == 0 && app->skirt_drag.held != 0) ||
		(app->skirt_drag.initialized == 1 && app->skirt_drag.held != 1))
		return 0;

	has_leg_patch = app->stocking_leg_patch.initialized == 1;
	has_rise_patch = app->stocking_rise_patch.initialized == 1;
	has_stocking_patch = has_leg_patch || has_rise_patch;
	if (has_leg_patch && has_rise_patch)
		return 0;

	if (app->active_drag_owner == SILK_CORE_INPUT_OWNER_STOCKING_DRAG)
	{
		if (app->stocking_drag.initialized != 1 ||
			app->stocking_drag.held != 1 ||
			!has_stocking_patch ||
			app->skirt_drag.initialized != 0 ||
			app->skirt_drag.held != 0)
			return 0;
	}
	else if (app->active_drag_owner == SILK_CORE_INPUT_OWNER_SKIRT_DRAG)
	{
		if (app->skirt_drag.initialized != 1 ||
			app->skirt_drag.held != 1 ||
			app->stocking_drag.initialized != 0 ||
			app->stocking_drag.held != 0 ||
			has_stocking_patch)
			return 0;
	}
	else if (app->active_drag_owner == SILK_CORE_INPUT_OWNER_NONE)
	{
		if (app->stocking_drag.held != 0 ||
			app->skirt_drag.initialized != 0 ||
			app->skirt_drag.held != 0 ||
			has_stocking_patch !=
				(app->stocking_drag.initialized == 1))
			return 0;
	}
	else
	{
		return 0;
	}

	return silk_renderer_build_pointer_ray(
		&app->camera,
		0.0f,
		0.0f,
		1.0f,
		1.0f,
		&ray);
}

int silk_core_app_initialize(SilkCoreApp *app)
{
	SilkCoreApp temporary = {0};

	if (app == NULL || app->initialized != 0)
		return 0;

	if (!silk_camera_initialize(&temporary.camera) ||
		!silk_scene_build_geometry(&temporary.scene) ||
		!silk_body_pose_initialize(&temporary.body_pose, &temporary.scene))
		goto failure;

	temporary.body_transform.rotation_z_radians = 0.0f;
	temporary.body_transform.translation_x = 0.0f;
	temporary.initialized = 1;

	*app = temporary;

	/*
	 * silk_scene_build_geometry() rebases this borrowed pointer to its result
	 * address. Moving the enclosing SilkCoreApp requires one more rebase.
	 */
	app->scene.skirt_simulation.rest_geometry =
		&app->scene.skirt_rest_geometry;

	if (!silk_core_app_validate(app))
	{
		silk_core_app_destroy(app);
		return 0;
	}

	return 1;

failure:
	silk_body_pose_destroy(&temporary.body_pose);
	silk_scene_destroy_geometry(&temporary.scene);
	memset(&temporary, 0, sizeof(temporary));
	return 0;
}

int silk_core_app_pick(
	const SilkCoreApp *app,
	float pointer_x_pixels,
	float pointer_y_pixels,
	float viewport_width_pixels,
	float viewport_height_pixels,
	SilkRendererPick *result)
{
	if (app == NULL || app->initialized != 1 || result == NULL)
		return 0;

	return silk_renderer_pick_surface(
		&app->scene,
		&app->camera,
		&app->body_transform,
		pointer_x_pixels,
		pointer_y_pixels,
		viewport_width_pixels,
		viewport_height_pixels,
		result);
}

SilkCoreInputOwner silk_core_app_classify_pick_owner(const SilkRendererPick *pick)
{
	switch (silk_renderer_pick_classify_region(pick))
	{
		case SILK_RENDERER_PICK_REGION_BACKGROUND:
			return SILK_CORE_INPUT_OWNER_CAMERA;
		case SILK_RENDERER_PICK_REGION_STOCKING:
			return SILK_CORE_INPUT_OWNER_STOCKING_DRAG;
		case SILK_RENDERER_PICK_REGION_SKIRT:
			/* Only the visible outer skirt is directly draggable. */
			return pick != NULL &&
				pick->surface == SILK_RENDERER_PICK_SURFACE_SKIRT
				? SILK_CORE_INPUT_OWNER_SKIRT_DRAG
				: SILK_CORE_INPUT_OWNER_BLOCKED;
		case SILK_RENDERER_PICK_REGION_OTHER:
			return SILK_CORE_INPUT_OWNER_BLOCKED;
		case SILK_RENDERER_PICK_REGION_INVALID:
		default:
			return SILK_CORE_INPUT_OWNER_INVALID;
	}
}

int silk_core_app_begin_drag(
	SilkCoreApp *app,
	SilkCoreInputOwner owner,
	const SilkRendererPick *pick)
{
	if (app == NULL || app->initialized != 1 || pick == NULL ||
		app->active_drag_owner != SILK_CORE_INPUT_OWNER_NONE ||
		(owner != SILK_CORE_INPUT_OWNER_STOCKING_DRAG &&
			owner != SILK_CORE_INPUT_OWNER_SKIRT_DRAG) ||
		silk_core_app_classify_pick_owner(pick) != owner ||
		app->skirt_drag.initialized != 0 ||
		!silk_core_app_park_stocking_patch(app))
		return 0;

	if (owner == SILK_CORE_INPUT_OWNER_STOCKING_DRAG)
	{
		SilkStockingPatch leg_patch = {0};
		SilkStockingRisePatch rise_patch = {0};
		SilkStockingDrag drag = {0};
		size_t chart_index;

		if (pick->surface == SILK_RENDERER_PICK_SURFACE_STOCKING_LEFT)
			chart_index = 0u;
		else if (pick->surface == SILK_RENDERER_PICK_SURFACE_STOCKING_RIGHT)
			chart_index = 1u;
		else
			return 0;

		if (pick->position.y > (float)SILK_STOCKING_RISE_THRESHOLD_Y)
		{
			if (!silk_stocking_build_rise_patch_from_captured_hit(
					&app->scene.rise_stitches,
					app->scene.stockings,
					pick,
					&rise_patch) ||
				!silk_stocking_begin_drag_with_transform(
					pick,
					app->camera.forward,
					&app->body_transform,
					&drag))
			{
				silk_stocking_destroy_rise_patch(&rise_patch);
				return 0;
			}
		}
		else
		{
			if (!silk_stocking_build_leg_patch_from_captured_hit(
					&app->scene.profiles,
					&app->scene.stockings[chart_index],
					pick,
					&leg_patch) ||
				!silk_stocking_begin_drag_with_transform(
					pick,
					app->camera.forward,
					&app->body_transform,
					&drag))
			{
				silk_stocking_destroy_patch(&leg_patch);
				return 0;
			}
		}

		app->stocking_leg_patch = leg_patch;
		app->stocking_rise_patch = rise_patch;
		app->stocking_drag = drag;
		app->stocking_drag_origin_body_local = pick->position;
	}
	else
	{
		SilkSkirtDrag drag = {0};

		if (!silk_skirt_begin_drag(
				&app->scene.skirt_simulation,
				pick,
				app->camera.forward,
				&app->body_transform,
				&drag))
			return 0;
		app->skirt_drag = drag;
	}

	app->active_drag_owner = owner;
	return 1;
}

int silk_core_app_update_drag_target(
	SilkCoreApp *app,
	SilkCoreInputOwner owner,
	float pointer_x_pixels,
	float pointer_y_pixels,
	float viewport_width_pixels,
	float viewport_height_pixels)
{
	if (app == NULL || app->initialized != 1 ||
		owner != app->active_drag_owner ||
		(viewport_width_pixels <= 0.0f) ||
		(viewport_height_pixels <= 0.0f))
		return 0;

	if (owner == SILK_CORE_INPUT_OWNER_STOCKING_DRAG)
	{
		return silk_stocking_update_drag_target(
			&app->camera,
			pointer_x_pixels,
			pointer_y_pixels,
			viewport_width_pixels,
			viewport_height_pixels,
			&app->body_transform,
			&app->stocking_drag);
	}
	if (owner == SILK_CORE_INPUT_OWNER_SKIRT_DRAG)
	{
		return silk_skirt_update_drag_target(
			&app->camera,
			pointer_x_pixels,
			pointer_y_pixels,
			viewport_width_pixels,
			viewport_height_pixels,
			&app->body_transform,
			&app->skirt_drag);
	}
	return 0;
}

int silk_core_app_end_drag(SilkCoreApp *app)
{
	if (app == NULL || app->initialized != 1)
		return 0;

	if (app->active_drag_owner == SILK_CORE_INPUT_OWNER_NONE)
		return app->stocking_drag.held == 0 &&
			app->skirt_drag.initialized == 0 &&
			app->skirt_drag.held == 0;

	if (app->active_drag_owner == SILK_CORE_INPUT_OWNER_STOCKING_DRAG)
	{
		if (!silk_stocking_end_drag(&app->stocking_drag))
			return 0;
	}
	else if (app->active_drag_owner == SILK_CORE_INPUT_OWNER_SKIRT_DRAG)
	{
		if (!silk_skirt_end_drag(
				&app->scene.skirt_simulation,
				&app->skirt_drag))
			return 0;
	}
	else
	{
		return 0;
	}

	app->active_drag_owner = SILK_CORE_INPUT_OWNER_NONE;
	return 1;
}

int silk_core_app_advance_frame(SilkCoreApp *app, double display_delta_seconds)
{
	double delta;
	double reflex_balance;
	SilkBodyTransform body_transform;
	size_t completed_steps = 0u;
	int pose_geometry_changed = 0;
	int stocking_held;
	float stocking_tension;
	int active_side;
	int has_leg_patch;
	int has_rise_patch;
	int has_stocking_patch;

	if (app == NULL || app->initialized != 1 ||
		!isfinite(display_delta_seconds) || display_delta_seconds < 0.0 ||
		!isfinite(app->simulation_time_seconds) ||
		!isfinite(app->animation_time_seconds) ||
		app->body_pose.initialized != 1 || app->body_pose.state == NULL ||
		!isfinite(app->body_swing.offset_x) ||
		!isfinite(app->body_swing.offset_y) ||
		!isfinite(app->body_swing.velocity_x) ||
		!isfinite(app->body_swing.velocity_y) ||
		!isfinite(app->body_swing.tension) || app->body_swing.tension < 0.0 ||
		!isfinite(app->fixed_step_accumulator_seconds) ||
		app->fixed_step_accumulator_seconds < 0.0 ||
		app->fixed_step_accumulator_seconds >=
			SILK_CORE_FIXED_STEP_SECONDS + 1.0e-12 ||
		(app->stocking_leg_patch.initialized != 0 &&
			app->stocking_leg_patch.initialized != 1) ||
		(app->stocking_rise_patch.initialized != 0 &&
			app->stocking_rise_patch.initialized != 1) ||
		(app->stocking_drag.initialized != 0 &&
			app->stocking_drag.initialized != 1) ||
		(app->stocking_drag.held != 0 && app->stocking_drag.held != 1) ||
		(app->stocking_drag.solver_initialized != 0 &&
			app->stocking_drag.solver_initialized != 1) ||
		(app->stocking_drag.initialized == 0 &&
			(app->stocking_drag.held != 0 ||
				app->stocking_drag.solver_initialized != 0)) ||
		(app->skirt_drag.initialized != 0 && app->skirt_drag.initialized != 1) ||
		(app->skirt_drag.held != 0 && app->skirt_drag.held != 1) ||
		(app->skirt_drag.initialized == 0 && app->skirt_drag.held != 0) ||
		(app->skirt_drag.initialized == 1 && app->skirt_drag.held != 1))
		return 0;

	has_leg_patch = app->stocking_leg_patch.initialized == 1;
	has_rise_patch = app->stocking_rise_patch.initialized == 1;
	has_stocking_patch = has_leg_patch || has_rise_patch;
	if ((has_leg_patch && has_rise_patch) ||
		has_stocking_patch != (app->stocking_drag.initialized == 1))
		return 0;

	if (app->active_drag_owner == SILK_CORE_INPUT_OWNER_STOCKING_DRAG)
	{
		if (app->stocking_drag.initialized != 1 ||
			app->stocking_drag.held != 1 || !has_stocking_patch ||
			app->skirt_drag.initialized != 0 || app->skirt_drag.held != 0)
			return 0;
	}
	else if (app->active_drag_owner == SILK_CORE_INPUT_OWNER_SKIRT_DRAG)
	{
		if (app->skirt_drag.initialized != 1 ||
			app->skirt_drag.held != 1 ||
			app->stocking_drag.initialized != 0 ||
			app->stocking_drag.held != 0 || has_stocking_patch)
			return 0;
	}
	else if (app->active_drag_owner == SILK_CORE_INPUT_OWNER_NONE)
	{
		if (app->stocking_drag.held != 0 ||
			app->skirt_drag.initialized != 0 || app->skirt_drag.held != 0)
			return 0;
	}
	else
	{
		return 0;
	}

	delta = fmin(display_delta_seconds, SILK_CORE_MAX_FRAME_DELTA_SECONDS);
	app->animation_time_seconds += delta;
	if (!isfinite(app->animation_time_seconds))
		return 0;

	stocking_held = app->stocking_drag.initialized == 1 &&
		app->stocking_drag.held == 1;
	stocking_tension = stocking_held ? app->stocking_drag.tension : 0.0f;
	active_side = silk_core_app_active_stocking_side(app);

	/*
	 * The legacy reflex controller is display-clock driven. Apply its bilateral
	 * geometry/collider transaction before fixed substeps so picking and both
	 * garment solvers observe the same pose epoch. Active patch displacement is
	 * preserved and its cached rest frame is rebased by body_pose.c.
	 */
	if (!silk_body_pose_advance_reflex(
			&app->body_pose,
			delta,
			stocking_held,
			stocking_tension,
			active_side) ||
		!silk_body_pose_apply(
			&app->body_pose,
			&app->scene,
			app->stocking_leg_patch.initialized == 1
				? &app->stocking_leg_patch
				: NULL,
			app->stocking_rise_patch.initialized == 1
				? &app->stocking_rise_patch
				: NULL,
			&pose_geometry_changed) ||
		(pose_geometry_changed != 0 && pose_geometry_changed != 1))
		return 0;

	app->fixed_step_accumulator_seconds += delta;
	if (!isfinite(app->fixed_step_accumulator_seconds))
		return 0;

	while (app->fixed_step_accumulator_seconds + 1.0e-12 >=
		SILK_CORE_FIXED_STEP_SECONDS)
	{
		if (!silk_core_app_fixed_step(app))
		{
			app->last_frame_substep_count = completed_steps;
			return 0;
		}

		app->fixed_step_accumulator_seconds -= SILK_CORE_FIXED_STEP_SECONDS;
		if (app->fixed_step_accumulator_seconds < 0.0)
			app->fixed_step_accumulator_seconds = 0.0;
		++completed_steps;
	}

	app->last_frame_substep_count = completed_steps;
	if (!silk_body_pose_get_reflex_balance(&app->body_pose, &reflex_balance) ||
		!silk_body_pose_evaluate_body_transform(
			app->body_swing.offset_x,
			reflex_balance,
			app->animation_time_seconds,
			&body_transform))
		return 0;

	/* Match the source display-frame update after all fixed substeps. */
	app->body_transform = body_transform;
	return 1;
}

int silk_core_app_update_derived_data(SilkCoreApp *app)
{
	int has_leg_patch;
	int has_rise_patch;

	if (app == NULL || app->initialized != 1 ||
		(app->stocking_leg_patch.initialized != 0 &&
			app->stocking_leg_patch.initialized != 1) ||
		(app->stocking_rise_patch.initialized != 0 &&
			app->stocking_rise_patch.initialized != 1) ||
		(app->stocking_drag.initialized != 0 &&
			app->stocking_drag.initialized != 1) ||
		(app->stocking_drag.solver_initialized != 0 &&
			app->stocking_drag.solver_initialized != 1))
		return 0;

	has_leg_patch = app->stocking_leg_patch.initialized == 1;
	has_rise_patch = app->stocking_rise_patch.initialized == 1;
	if (has_leg_patch == has_rise_patch &&
		(has_leg_patch || app->stocking_drag.initialized != 0))
		return 0;

	if (has_leg_patch || has_rise_patch)
	{
		if (app->stocking_drag.initialized != 1)
			return 0;
		if (app->stocking_drag.solver_initialized == 1 &&
			!silk_stocking_update_derived_data(
				&app->stocking_leg_patch,
				&app->stocking_rise_patch,
				&app->stocking_drag,
				app->scene.stockings,
				&app->scene.rise_stitches))
			return 0;
	}

	if (app->scene.skirt_simulation.dirty != 0 &&
		!silk_skirt_flush_render_mesh(
			&app->scene.skirt_simulation,
			&app->scene.skirt_hull))
		return 0;

	return 1;
}

void silk_core_app_reset_frame_clock(SilkCoreApp *app)
{
	if (app == NULL || app->initialized != 1)
		return;

	app->fixed_step_accumulator_seconds = 0.0;
	app->last_frame_substep_count = 0u;
}

void silk_core_app_destroy(SilkCoreApp *app)
{
	if (app == NULL)
		return;

	if (app->initialized == 1)
		(void)silk_core_app_end_drag(app);

	if (app->stocking_drag.initialized == 1 &&
		app->stocking_drag.held == 1)
		(void)silk_stocking_end_drag(&app->stocking_drag);
	if (app->skirt_drag.initialized == 1)
		(void)silk_skirt_end_drag(
			&app->scene.skirt_simulation,
			&app->skirt_drag);

	if (silk_core_app_has_stocking_patch(app) &&
		app->stocking_drag.initialized == 1 &&
		app->stocking_drag.held == 0)
		(void)silk_stocking_park_released_patch(
			&app->stocking_leg_patch,
			&app->stocking_rise_patch,
			&app->stocking_drag,
			app->scene.stockings);

	silk_stocking_destroy_patch(&app->stocking_leg_patch);
	silk_stocking_destroy_rise_patch(&app->stocking_rise_patch);
	silk_body_pose_destroy(&app->body_pose);
	silk_scene_destroy_geometry(&app->scene);
	memset(app, 0, sizeof(*app));
}
