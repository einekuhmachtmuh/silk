#include "core_app.h"
#include "renderer_pick.h"
#include "renderer_scene.h"
#include "renderer/vulkan/scene_abi.h"
#include "renderer/vulkan/scene_geometry_pack.h"
#include "renderer/vulkan/scene_frame_uniform.h"
#include "jobs.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int silk_test_check(int condition, const char *label)
{
	if (condition)
		return 1;

	fprintf(stderr, "FAIL: %s\n", label);
	return 0;
}

static int silk_test_pick_equal(
	const SilkRendererPick *left,
	const SilkRendererPick *right)
{
	size_t index;

	if (left->disposition != right->disposition ||
		left->surface != right->surface ||
		left->triangle_index != right->triangle_index ||
		left->ray_distance != right->ray_distance ||
		left->position.x != right->position.x ||
		left->position.y != right->position.y ||
		left->position.z != right->position.z ||
		left->normal.x != right->normal.x ||
		left->normal.y != right->normal.y ||
		left->normal.z != right->normal.z ||
		left->uv[0] != right->uv[0] ||
		left->uv[1] != right->uv[1])
		return 0;

	for (index = 0u; index < 3u; ++index)
	{
		if (left->vertex_indices[index] != right->vertex_indices[index] ||
			left->barycentric[index] != right->barycentric[index])
			return 0;
	}

	return 1;
}

static int silk_test_pointer_ray_zoom_range(void)
{
	SilkCamera camera;
	SilkRendererRay center_ray;
	SilkRendererRay offset_ray;
	SilkRendererRay unchanged_ray;
	double horizontal_offset;
	double expected_offset;
	const float pointer_x = 960.0f;
	const float center_x = 640.0f;
	const float center_y = 360.0f;
	const float viewport_width = 1280.0f;
	const float viewport_height = 720.0f;

	if (!silk_camera_initialize(&camera))
		return silk_test_check(0, "initialize camera for pointer-ray zoom regression");

	if (!silk_camera_zoom_by_factor_at(
			&camera, 0.5f, center_x, center_y,
			viewport_width, viewport_height) ||
		!silk_renderer_build_pointer_ray(
			&camera, center_x, center_y,
			viewport_width, viewport_height, &center_ray) ||
		!silk_renderer_build_pointer_ray(
			&camera, pointer_x, center_y,
			viewport_width, viewport_height, &offset_ray))
	{
		return silk_test_check(0, "pointer ray accepts a positive zoom factor below one");
	}

	horizontal_offset =
		(offset_ray.origin[0] - center_ray.origin[0]) * camera.right.x +
		(offset_ray.origin[1] - center_ray.origin[1]) * camera.right.y +
		(offset_ray.origin[2] - center_ray.origin[2]) * camera.right.z;
	expected_offset =
		((double)camera.overview_height / (double)camera.zoom_factor) *
		((double)pointer_x - (double)center_x) / (double)viewport_height;
	if (!silk_test_check(
			fabs(horizontal_offset - expected_offset) < 1.0e-6,
			"pointer ray uses orthographic view height below the former minimum"))
	{
		return 0;
	}

	if (!silk_camera_zoom_by_factor_at(
			&camera, 20.0f, center_x, center_y,
			viewport_width, viewport_height) ||
		camera.zoom_factor != 10.0f ||
		!silk_renderer_build_pointer_ray(
			&camera, center_x, center_y,
			viewport_width, viewport_height, &center_ray) ||
		!silk_renderer_build_pointer_ray(
			&camera, pointer_x, center_y,
			viewport_width, viewport_height, &offset_ray))
	{
		return silk_test_check(0, "pointer ray accepts a zoom factor above eight");
	}

	horizontal_offset =
		(offset_ray.origin[0] - center_ray.origin[0]) * camera.right.x +
		(offset_ray.origin[1] - center_ray.origin[1]) * camera.right.y +
		(offset_ray.origin[2] - center_ray.origin[2]) * camera.right.z;
	expected_offset =
		((double)camera.overview_height / (double)camera.zoom_factor) *
		((double)pointer_x - (double)center_x) / (double)viewport_height;
	if (!silk_test_check(
			fabs(horizontal_offset - expected_offset) < 1.0e-7,
			"pointer ray uses orthographic view height above the former maximum"))
	{
		return 0;
	}

	memset(&offset_ray, 0x5A, sizeof(offset_ray));
	unchanged_ray = offset_ray;
	camera.zoom_factor = 0.0f;
	if (!silk_test_check(
			!silk_renderer_build_pointer_ray(
				&camera, pointer_x, center_y,
				viewport_width, viewport_height, &offset_ray) &&
			memcmp(&offset_ray, &unchanged_ray, sizeof(offset_ray)) == 0,
			"pointer ray rejects a non-positive zoom factor failure-atomically"))
	{
		return 0;
	}

	return 1;
}

static int silk_test_input_owner_classification(void)
{
	SilkRendererPick pick = {0};

	if (!silk_test_check(
			silk_core_app_classify_pick_owner(NULL) == SILK_CORE_INPUT_OWNER_INVALID,
			"null pick fails closed"))
		return 0;

	pick.disposition = SILK_RENDERER_PICK_DISPOSITION_NONE;
	pick.surface = SILK_RENDERER_PICK_SURFACE_NONE;
	if (!silk_test_check(
			silk_core_app_classify_pick_owner(&pick) == SILK_CORE_INPUT_OWNER_CAMERA,
			"background belongs to camera"))
		return 0;

	pick.disposition = SILK_RENDERER_PICK_DISPOSITION_STOCKING;
	pick.surface = SILK_RENDERER_PICK_SURFACE_STOCKING_LEFT;
	if (!silk_test_check(
			silk_core_app_classify_pick_owner(&pick) == SILK_CORE_INPUT_OWNER_STOCKING_DRAG,
			"stocking hit reserves hosiery owner"))
		return 0;

	pick.disposition = SILK_RENDERER_PICK_DISPOSITION_BLOCKED;
	pick.surface = SILK_RENDERER_PICK_SURFACE_SKIRT;
	if (!silk_test_check(
			silk_core_app_classify_pick_owner(&pick) == SILK_CORE_INPUT_OWNER_SKIRT_DRAG,
			"outer skirt reserves skirt owner"))
		return 0;

	pick.surface = SILK_RENDERER_PICK_SURFACE_WAISTBAND;
	if (!silk_test_check(
			silk_core_app_classify_pick_owner(&pick) == SILK_CORE_INPUT_OWNER_BLOCKED,
			"waistband blocks camera takeover"))
		return 0;

	pick.surface = SILK_RENDERER_PICK_SURFACE_HEM_FACING;
	if (!silk_test_check(
			silk_core_app_classify_pick_owner(&pick) == SILK_CORE_INPUT_OWNER_BLOCKED,
			"hem-facing blocks camera takeover"))
		return 0;

	pick.surface = SILK_RENDERER_PICK_SURFACE_BRIEFS;
	if (!silk_test_check(
			silk_core_app_classify_pick_owner(&pick) == SILK_CORE_INPUT_OWNER_BLOCKED,
			"body/briefs block camera takeover"))
		return 0;

	pick.disposition = SILK_RENDERER_PICK_DISPOSITION_NONE;
	if (!silk_test_check(
			silk_core_app_classify_pick_owner(&pick) == SILK_CORE_INPUT_OWNER_INVALID,
			"inconsistent disposition/surface pair fails closed"))
		return 0;

	return 1;
}


static int silk_test_body_swing_response(void)
{
	SilkBodySwing swing = {0};

	if (!silk_test_check(
			silk_body_swing_step(
				&swing,
				SILK_CORE_FIXED_STEP_SECONDS,
				1,
				(SilkVec3){0.20f, 0.10f, 0.0f},
				0.5f),
			"advance held body swing on one fixed substep"))
		return 0;
	if (!silk_test_check(
			swing.offset_x > 0.0 && swing.offset_y > 0.0 &&
			swing.velocity_x > 0.0 && swing.velocity_y > 0.0 &&
			swing.tension == 0.5,
		"held stocking target drives finite body swing and tension"))
		return 0;
	if (!silk_test_check(
			silk_body_swing_step(
				&swing,
				SILK_CORE_FIXED_STEP_SECONDS,
				0,
				(SilkVec3){0.0f, 0.0f, 0.0f},
				0.0f) &&
			swing.tension < 0.5,
		"released body swing decays its stored pull tension"))
		return 0;

	return 1;
}


static int silk_test_body_pose_reflex(SilkCoreApp *app)
{
	double reflex_balance = 0.0;
	int geometry_changed = 0;

	if (!silk_test_check(
			silk_body_pose_advance_reflex(
				&app->body_pose, 0.055, 1, 0.5f, -1) &&
			silk_body_pose_advance_reflex(
				&app->body_pose, 0.055, 1, 0.5f, -1) &&
			silk_body_pose_get_reflex_balance(&app->body_pose, &reflex_balance) &&
			fabs(reflex_balance) > 0.0,
		"display-clock reflex develops a signed bilateral response"))
		return 0;
	if (!silk_test_check(
			silk_body_pose_apply(
				&app->body_pose, &app->scene, NULL, NULL, &geometry_changed) &&
			geometry_changed == 1,
		"body pose atomically updates both leg charts and colliders"))
		return 0;

	return 1;
}


static int silk_test_make_stocking_pick(
	const SilkStockingMesh *mesh,
	SilkRendererPick *pick)
{
	size_t triangle;

	if (mesh == NULL || pick == NULL ||
		mesh->positions == NULL || mesh->uvs == NULL ||
		mesh->indices == NULL || mesh->vertex_count == 0u ||
		mesh->index_count < 3u || mesh->index_count % 3u != 0u)
		return 0;

	for (triangle = 0u; triangle < mesh->index_count / 3u; ++triangle)
	{
		SilkRendererPick candidate = {0};
		double position[3] = {0.0, 0.0, 0.0};
		double uv[2] = {0.0, 0.0};
		size_t corner;
		int valid = 1;

		candidate.disposition = SILK_RENDERER_PICK_DISPOSITION_STOCKING;
		candidate.surface = mesh->side < 0
			? SILK_RENDERER_PICK_SURFACE_STOCKING_LEFT
			: SILK_RENDERER_PICK_SURFACE_STOCKING_RIGHT;
		candidate.triangle_index = triangle;
		candidate.ray_distance = 1.0f;
		candidate.normal = (SilkVec3){0.0f, 0.0f, 1.0f};

		for (corner = 0u; corner < 3u; ++corner)
		{
			const size_t offset = triangle * 3u + corner;
			const uint32_t vertex = mesh->indices[offset];
			SilkVec3 point;

			if ((size_t)vertex >= mesh->vertex_count)
			{
				valid = 0;
				break;
			}

			point = mesh->positions[vertex];
			if (!isfinite(point.x) || !isfinite(point.y) || !isfinite(point.z) ||
				!isfinite(mesh->uvs[(size_t)vertex * 2u]) ||
				!isfinite(mesh->uvs[(size_t)vertex * 2u + 1u]))
			{
				valid = 0;
				break;
			}

			candidate.vertex_indices[corner] = vertex;
			candidate.barycentric[corner] = 1.0f / 3.0f;
			position[0] += (double)point.x / 3.0;
			position[1] += (double)point.y / 3.0;
			position[2] += (double)point.z / 3.0;
			uv[0] += (double)mesh->uvs[(size_t)vertex * 2u] / 3.0;
			uv[1] += (double)mesh->uvs[(size_t)vertex * 2u + 1u] / 3.0;
		}

		if (!valid)
			continue;

		candidate.position = (SilkVec3){
			(float)position[0], (float)position[1], (float)position[2]};
		candidate.uv[0] = (float)uv[0];
		candidate.uv[1] = (float)uv[1];
		if (candidate.position.y < 0.5f ||
			candidate.position.y > SILK_STOCKING_RISE_THRESHOLD_Y ||
			candidate.uv[0] < 0.0f || candidate.uv[0] > 1.0f ||
			candidate.uv[1] < 0.0f || candidate.uv[1] > 1.0f)
			continue;

		*pick = candidate;
		return 1;
	}

	return 0;
}

static int silk_test_make_skirt_pick(
	const SilkGeometryMesh *mesh,
	SilkRendererPick *pick)
{
	size_t triangle;

	if (mesh == NULL || pick == NULL ||
		mesh->positions == NULL || mesh->indices == NULL ||
		mesh->vertex_count == 0u ||
		mesh->index_count < 3u || mesh->index_count % 3u != 0u)
		return 0;

	for (triangle = 0u; triangle < mesh->index_count / 3u; ++triangle)
	{
		SilkRendererPick candidate = {0};
		double position[3] = {0.0, 0.0, 0.0};
		size_t corner;
		int valid = 1;

		candidate.disposition = SILK_RENDERER_PICK_DISPOSITION_BLOCKED;
		candidate.surface = SILK_RENDERER_PICK_SURFACE_SKIRT;
		candidate.triangle_index = triangle;
		candidate.ray_distance = 1.0f;
		candidate.normal = (SilkVec3){0.0f, 0.0f, 1.0f};

		for (corner = 0u; corner < 3u; ++corner)
		{
			const size_t offset = triangle * 3u + corner;
			const uint32_t vertex = mesh->indices[offset];
			const SilkVec3 point =
				(size_t)vertex < mesh->vertex_count
					? mesh->positions[vertex]
					: (SilkVec3){0.0f, 0.0f, 0.0f};

			if ((size_t)vertex >= mesh->vertex_count ||
				!isfinite(point.x) || !isfinite(point.y) || !isfinite(point.z))
			{
				valid = 0;
				break;
			}

			candidate.vertex_indices[corner] = vertex;
			candidate.barycentric[corner] = 1.0f / 3.0f;
			position[0] += (double)point.x / 3.0;
			position[1] += (double)point.y / 3.0;
			position[2] += (double)point.z / 3.0;
		}

		if (!valid)
			continue;

		candidate.position = (SilkVec3){
			(float)position[0], (float)position[1], (float)position[2]};
		*pick = candidate;
		return 1;
	}

	return 0;
}

static int silk_test_core_drag_and_fixed_step(SilkCoreApp *app)
{
	SilkRendererPick drag_pick = {0};
	const double half_step = SILK_CORE_FIXED_STEP_SECONDS * 0.5;

	if (!silk_test_check(
			silk_test_make_stocking_pick(&app->scene.stockings[0], &drag_pick),
			"construct a valid ordinary left-stocking triangle hit"))
		return 0;
	if (!silk_test_check(
			silk_core_app_classify_pick_owner(&drag_pick) ==
				SILK_CORE_INPUT_OWNER_STOCKING_DRAG,
			"ordinary stocking hit selects stocking drag backend"))
		return 0;
	if (!silk_test_check(
			silk_core_app_begin_drag(
				app, SILK_CORE_INPUT_OWNER_STOCKING_DRAG, &drag_pick),
			"build ordinary stocking patch and begin drag"))
		return 0;
	if (!silk_test_check(
			app->stocking_leg_patch.initialized == 1 &&
			app->stocking_rise_patch.initialized == 0 &&
			app->stocking_drag.initialized == 1 &&
			app->stocking_drag.held == 1,
			"ordinary stocking drag owns exactly one initialized patch"))
		return 0;
	if (!silk_test_check(
			silk_core_app_validate(app),
			"validate active stocking drag ownership"))
		return 0;
	if (!silk_test_check(
			silk_core_app_update_drag_target(
				app, SILK_CORE_INPUT_OWNER_STOCKING_DRAG,
				640.0f, 360.0f, 1280.0f, 720.0f),
			"update captured stocking target without re-picking"))
		return 0;
	if (!silk_test_check(
			silk_core_app_advance_frame(app, half_step) &&
			app->last_frame_substep_count == 0u &&
			isfinite(app->animation_time_seconds) &&
			isfinite((double)app->body_transform.rotation_z_radians),
			"fixed-step accumulator retains a half step"))
		return 0;
	if (!silk_test_check(
			silk_core_app_advance_frame(app, half_step) &&
			app->last_frame_substep_count == 1u,
			"two display deltas produce exactly one 1/90 s step"))
		return 0;
	if (!silk_test_check(
			silk_core_app_update_derived_data(app),
			"refresh stocking derived data after fixed substeps"))
		return 0;
	if (!silk_test_check(
			silk_core_app_end_drag(app) &&
			app->stocking_drag.initialized == 1 &&
			app->stocking_drag.held == 0 &&
			app->active_drag_owner == SILK_CORE_INPUT_OWNER_NONE,
			"release stocking target while retaining patch for settling"))
		return 0;

	if (!silk_test_check(
			silk_test_make_skirt_pick(
				&app->scene.skirt_simulation.render_mesh, &drag_pick),
			"construct a valid outer-skirt render triangle hit"))
		return 0;
	if (!silk_test_check(
			silk_core_app_begin_drag(
				app, SILK_CORE_INPUT_OWNER_SKIRT_DRAG, &drag_pick),
			"park released stocking patch and begin outer-skirt pin drag"))
		return 0;
	if (!silk_test_check(
			app->stocking_leg_patch.initialized == 0 &&
			app->stocking_rise_patch.initialized == 0 &&
			app->stocking_drag.initialized == 0 &&
			app->skirt_drag.initialized == 1 &&
			app->skirt_drag.held == 1,
			"skirt drag replaces and parks the prior stocking patch"))
		return 0;
	if (!silk_test_check(
			silk_core_app_validate(app),
			"validate active skirt pin ownership"))
		return 0;
	if (!silk_test_check(
			silk_core_app_update_drag_target(
				app, SILK_CORE_INPUT_OWNER_SKIRT_DRAG,
				640.0f, 360.0f, 1280.0f, 720.0f),
			"update captured skirt pin target"))
		return 0;
	if (!silk_test_check(
			silk_core_app_advance_frame(
				app, SILK_CORE_FIXED_STEP_SECONDS) &&
			app->last_frame_substep_count == 1u,
			"advance skirt constraints through one fixed step"))
		return 0;
	if (!silk_test_check(
			silk_core_app_update_derived_data(app),
			"flush dynamic skirt render geometry after solver step"))
		return 0;
	if (!silk_test_check(
			silk_core_app_end_drag(app) &&
			app->skirt_drag.initialized == 0 &&
			app->active_drag_owner == SILK_CORE_INPUT_OWNER_NONE,
			"release and destroy active skirt pins"))
		return 0;
	if (!silk_test_check(
			silk_core_app_advance_frame(
				app, SILK_CORE_FIXED_STEP_SECONDS) &&
			silk_core_app_update_derived_data(app),
			"continue skirt settling after pin release"))
		return 0;
	if (!silk_test_check(
			silk_core_app_validate(app),
			"validate core after both drag backends"))
		return 0;

	return 1;
}


static int silk_test_vk_scene_frame_uniform(const SilkCoreApp *app)
{
	SilkVkFrameUniform uniform = {0};
	SilkVkFrameUniform unchanged;
	const SilkBodyTransform body_transform = {0.031f, -0.08f};
	float row_major_view_projection[16];
	float expected_body_model[16] = {0.0f};
	const float light_direction[3] = {0.25f, -0.75f, 0.50f};
	const float zero_light_direction[3] = {0.0f, 0.0f, 0.0f};
	const double sample_position[4] = {0.37, -0.81, 1.23, 1.0};
	const double body_cosine = cos((double)body_transform.rotation_z_radians);
	const double body_sine = sin((double)body_transform.rotation_z_radians);
	size_t component;
	size_t row;

	if (app == NULL ||
		!silk_test_check(
			silk_camera_build_orthographic_mvp(
				&app->camera,
				16.0f / 9.0f,
				SILK_CAMERA_RENDER_NEAR_PLANE,
				SILK_CAMERA_RENDER_FAR_PLANE,
				row_major_view_projection),
			"build row-vector camera MVP for frame uniform comparison"))
	{
		return 0;
	}

	if (!silk_test_check(
			silk_vk_scene_frame_uniform_build(
				&app->camera,
				&body_transform,
				16.0f / 9.0f,
				light_direction,
				0.22f,
				0.78f,
				&uniform),
			"build validated Vulkan std140 frame uniform"))
	{
		return 0;
	}

	for (component = 0u; component < 16u; ++component)
	{
		if (uniform.view_projection[component] != row_major_view_projection[component])
			return silk_test_check(0, "row-major camera bytes map to GLSL column-major transpose");
	}

	for (component = 0u; component < 4u; ++component)
	{
		double row_vector_result = 0.0;
		double glsl_column_vector_result = 0.0;

		for (row = 0u; row < 4u; ++row)
		{
			row_vector_result +=
				sample_position[row] *
				(double)row_major_view_projection[row * 4u + component];
			glsl_column_vector_result +=
				(double)uniform.view_projection[row * 4u + component] *
				sample_position[row];
		}

		if (!silk_test_check(
				fabs(row_vector_result - glsl_column_vector_result) < 1.0e-6,
				"GLSL column-vector transform matches the CPU row-vector camera transform"))
		{
			return 0;
		}
	}

	expected_body_model[0] = (float)body_cosine;
	expected_body_model[1] = (float)body_sine;
	expected_body_model[4] = (float)-body_sine;
	expected_body_model[5] = (float)body_cosine;
	expected_body_model[10] = 1.0f;
	expected_body_model[12] = body_transform.translation_x;
	expected_body_model[15] = 1.0f;
	for (component = 0u; component < 16u; ++component)
	{
		if (!silk_test_check(
				fabs((double)uniform.body_model[component] -
					(double)expected_body_model[component]) < 1.0e-6,
				"body_model matches the source Z-rotation/world-X group transform"))
		{
			return 0;
		}
	}

	{
		const double expected_world_position[3] = {
			body_cosine * sample_position[0] -
				body_sine * sample_position[1] +
				(double)body_transform.translation_x,
			body_sine * sample_position[0] +
				body_cosine * sample_position[1],
			sample_position[2]
		};

		for (component = 0u; component < 3u; ++component)
		{
			double glsl_world_component = 0.0;

			for (row = 0u; row < 4u; ++row)
			{
				glsl_world_component += sample_position[row] *
					(double)uniform.body_model[row * 4u + component];
			}

			if (!silk_test_check(
					fabs(expected_world_position[component] -
						glsl_world_component) < 1.0e-6,
					"GLSL body model matches the source CPU group transform"))
			{
				return 0;
			}
		}
	}

	{
		const double expected_camera_position[3] = {
			(double)app->camera.focus.x -
				(double)app->camera.forward.x * (double)app->camera.distance,
			(double)app->camera.focus.y -
				(double)app->camera.forward.y * (double)app->camera.distance,
			(double)app->camera.focus.z -
				(double)app->camera.forward.z * (double)app->camera.distance
		};
		for (component = 0u; component < 3u; ++component)
		{
			if (!silk_test_check(
					fabs((double)uniform.camera_position[component] -
						expected_camera_position[component]) < 1.0e-6,
					"frame uniform camera position matches focus - forward * distance"))
				return 0;
		}
		if (!silk_test_check(
				uniform.camera_position[3] == 1.0f,
				"frame uniform camera position uses a point homogeneous coordinate"))
			return 0;
	}

	if (!silk_test_check(
			uniform.light_direction[0] == light_direction[0] &&
			uniform.light_direction[1] == light_direction[1] &&
			uniform.light_direction[2] == light_direction[2] &&
			uniform.light_direction[3] == 0.0f &&
			uniform.lighting[0] == 0.22f &&
			uniform.lighting[1] == 0.78f &&
			uniform.lighting[2] == 0.0f &&
			uniform.lighting[3] == 0.0f,
			"frame uniform fills direction and std140 lighting fields"))
	{
		return 0;
	}

	memset(&unchanged, 0xA5, sizeof(unchanged));
	uniform = unchanged;
	if (!silk_test_check(
			!silk_vk_scene_frame_uniform_build(
				&app->camera,
				&body_transform,
				16.0f / 9.0f,
				zero_light_direction,
				0.22f,
				0.78f,
				&uniform) &&
			memcmp(&uniform, &unchanged, sizeof(uniform)) == 0,
			"zero light direction is rejected without modifying frame uniform output"))
	{
		return 0;
	}

	uniform = unchanged;
	if (!silk_test_check(
			!silk_vk_scene_frame_uniform_build(
				&app->camera,
				&body_transform,
				0.0f,
				light_direction,
				0.22f,
				0.78f,
				&uniform) &&
			memcmp(&uniform, &unchanged, sizeof(uniform)) == 0,
			"invalid viewport aspect is rejected failure-atomically"))
	{
		return 0;
	}

	{
		SilkBodyTransform invalid_body_transform = body_transform;
		invalid_body_transform.rotation_z_radians = NAN;
		if (!silk_test_check(
				!silk_vk_scene_frame_uniform_build(
					&app->camera,
					&invalid_body_transform,
					16.0f / 9.0f,
					light_direction,
					0.22f,
					0.78f,
					&uniform) &&
				memcmp(&uniform, &unchanged, sizeof(uniform)) == 0,
				"non-finite body transform is rejected failure-atomically"))
		{
			return 0;
		}
	}

	return 1;
}

static int silk_test_vk_scene_geometry_pack(
	const SilkRendererSceneGeometry *geometry)
{
	SilkVkSceneGeometry packed = {0};
	SilkVkSceneGeometry failed_pack = {0};
	SilkRendererSceneGeometry invalid_geometry;
	uint32_t *invalid_indices = NULL;
	SilkVec3 *invalid_positions = NULL;
	float *invalid_uvs = NULL;
	float *invalid_height = NULL;
	float *invalid_stretch = NULL;
	size_t invalid_index_bytes;
	size_t invalid_position_bytes;
	int succeeded = 0;

	if (!silk_test_check(
			silk_vk_scene_pack_geometry(geometry, &packed),
			"pack CPU mesh inventory into owned Vulkan scene ABI vertices"))
		goto cleanup;
	if (!silk_test_check(
			silk_vk_scene_validate_geometry(&packed) &&
			packed.mesh_count == SILK_RENDERER_SCENE_MESH_COUNT &&
			packed.vertex_count > 0u && packed.index_count > 0u,
			"packed scene validates all mesh ranges and local index streams"))
		goto cleanup;
	if (!silk_test_check(
			packed.mesh_ranges[0].first_index == 0u &&
			packed.mesh_ranges[0].vertex_offset == 0 &&
			packed.mesh_ranges[0].vertex_count == geometry->meshes[0].vertex_count &&
			packed.mesh_ranges[0].index_count == geometry->meshes[0].index_count &&
			packed.vertices[0].position[0] == geometry->meshes[0].positions[0].x &&
			packed.vertices[0].position[1] == geometry->meshes[0].positions[0].y &&
			packed.vertices[0].position[2] == geometry->meshes[0].positions[0].z &&
			packed.vertices[0].normal[0] == geometry->meshes[0].normals[0].x &&
			packed.vertices[0].normal[1] == geometry->meshes[0].normals[0].y &&
			packed.vertices[0].normal[2] == geometry->meshes[0].normals[0].z &&
			packed.vertices[0].uv[0] == geometry->meshes[0].uvs[0] &&
			packed.vertices[0].uv[1] == geometry->meshes[0].uvs[1] &&
			packed.vertices[0].auxiliary[0] == 0.0f &&
			packed.vertices[0].auxiliary[1] == 0.0f &&
			packed.vertices[0].auxiliary[2] == 0.0f &&
			packed.vertices[0].auxiliary[3] == 0.0f &&
			packed.mesh_ranges[1].vertex_layout == SILK_RENDERER_SCENE_VERTEX_LAYOUT_ABDOMEN_HEIGHT &&
			packed.vertices[packed.mesh_ranges[1].vertex_offset].uv[0] == geometry->meshes[1].uvs[0] &&
			packed.vertices[packed.mesh_ranges[1].vertex_offset].auxiliary[0] == geometry->meshes[1].height_above_band[0] &&
			packed.vertices[packed.mesh_ranges[1].vertex_offset].auxiliary[1] == 0.0f &&
			packed.mesh_ranges[9].vertex_layout == SILK_RENDERER_SCENE_VERTEX_LAYOUT_HOSIERY &&
			packed.vertices[packed.mesh_ranges[9].vertex_offset].uv[0] == geometry->meshes[9].uvs[0] &&
			packed.vertices[packed.mesh_ranges[9].vertex_offset].auxiliary[0] == geometry->meshes[9].rest_wale[0].x &&
			packed.vertices[packed.mesh_ranges[9].vertex_offset].auxiliary[1] == geometry->meshes[9].rest_wale[0].y &&
			packed.vertices[packed.mesh_ranges[9].vertex_offset].auxiliary[2] == geometry->meshes[9].rest_wale[0].z &&
			packed.vertices[packed.mesh_ranges[9].vertex_offset].auxiliary[3] == geometry->meshes[9].stretch[0] &&
			packed.indices[0] == geometry->meshes[0].indices[0],
			"ABI-v2 packs UV, abdomen height and hosiery rest-wale/stretch streams"))
		goto cleanup;
	if (!silk_test_check(
			(const void *)packed.vertices !=
				(const void *)geometry->meshes[0].positions &&
			packed.mesh_ranges[1].vertex_offset ==
				(int32_t)packed.mesh_ranges[0].vertex_count &&
			packed.mesh_ranges[1].first_index ==
				packed.mesh_ranges[0].index_count,
			"packed vertices are separately owned and mesh ranges are contiguous"))
		goto cleanup;

	invalid_geometry = *geometry;
	if (geometry->meshes[0].index_count > SIZE_MAX / sizeof(*invalid_indices))
		goto cleanup;
	invalid_index_bytes =
		geometry->meshes[0].index_count * sizeof(*invalid_indices);
	invalid_indices = (uint32_t *)malloc(invalid_index_bytes);
	if (invalid_indices == NULL)
		goto cleanup;
	memcpy(
		invalid_indices,
		geometry->meshes[0].indices,
		invalid_index_bytes);
	invalid_indices[0] = (uint32_t)geometry->meshes[0].vertex_count;
	invalid_geometry.meshes[0].indices = invalid_indices;
	if (!silk_test_check(
			!silk_vk_scene_pack_geometry(&invalid_geometry, &failed_pack) &&
			failed_pack.vertices == NULL && failed_pack.indices == NULL &&
			failed_pack.vertex_count == 0u && failed_pack.index_count == 0u,
			"out-of-range local index is rejected without publishing partial output"))
		goto cleanup;
	free(invalid_indices);
	invalid_indices = NULL;

	invalid_geometry = *geometry;
	if (geometry->meshes[0].vertex_count > SIZE_MAX / sizeof(*invalid_positions))
		goto cleanup;
	invalid_position_bytes =
		geometry->meshes[0].vertex_count * sizeof(*invalid_positions);
	invalid_positions = (SilkVec3 *)malloc(invalid_position_bytes);
	if (invalid_positions == NULL)
		goto cleanup;
	memcpy(
		invalid_positions,
		geometry->meshes[0].positions,
		invalid_position_bytes);
	invalid_positions[0].x = NAN;
	invalid_geometry.meshes[0].positions = invalid_positions;
	if (!silk_test_check(
			!silk_vk_scene_pack_geometry(&invalid_geometry, &failed_pack) &&
			failed_pack.vertices == NULL && failed_pack.indices == NULL &&
			failed_pack.vertex_count == 0u && failed_pack.index_count == 0u,
			"non-finite consumed vertex data is rejected failure-atomically"))
		goto cleanup;

	invalid_geometry = *geometry;
	if (geometry->meshes[0].vertex_count > SIZE_MAX / (2u * sizeof(*invalid_uvs)))
		goto cleanup;
	invalid_uvs = (float *)malloc(
		geometry->meshes[0].vertex_count * 2u * sizeof(*invalid_uvs));
	if (invalid_uvs == NULL)
		goto cleanup;
	memcpy(
		invalid_uvs,
		geometry->meshes[0].uvs,
		geometry->meshes[0].vertex_count * 2u * sizeof(*invalid_uvs));
	invalid_uvs[0] = NAN;
	invalid_geometry.meshes[0].uvs = invalid_uvs;
	if (!silk_test_check(
			!silk_vk_scene_pack_geometry(&invalid_geometry, &failed_pack) &&
			failed_pack.vertices == NULL && failed_pack.indices == NULL &&
			failed_pack.vertex_count == 0u && failed_pack.index_count == 0u,
			"non-finite UV stream is rejected failure-atomically"))
		goto cleanup;
	free(invalid_uvs);
	invalid_uvs = NULL;

	invalid_geometry = *geometry;
	if (geometry->meshes[1].height_above_band_count > SIZE_MAX / sizeof(*invalid_height))
		goto cleanup;
	invalid_height = (float *)malloc(
		geometry->meshes[1].height_above_band_count * sizeof(*invalid_height));
	if (invalid_height == NULL)
		goto cleanup;
	memcpy(
		invalid_height,
		geometry->meshes[1].height_above_band,
		geometry->meshes[1].height_above_band_count * sizeof(*invalid_height));
	invalid_height[0] = NAN;
	invalid_geometry.meshes[1].height_above_band = invalid_height;
	if (!silk_test_check(
			!silk_vk_scene_pack_geometry(&invalid_geometry, &failed_pack) &&
			failed_pack.vertices == NULL && failed_pack.indices == NULL &&
			failed_pack.vertex_count == 0u && failed_pack.index_count == 0u,
			"non-finite abdomen-height auxiliary data is rejected failure-atomically"))
		goto cleanup;
	free(invalid_height);
	invalid_height = NULL;

	invalid_geometry = *geometry;
	if (geometry->meshes[9].vertex_count > SIZE_MAX / sizeof(*invalid_stretch))
		goto cleanup;
	invalid_stretch = (float *)malloc(
		geometry->meshes[9].vertex_count * sizeof(*invalid_stretch));
	if (invalid_stretch == NULL)
		goto cleanup;
	memcpy(
		invalid_stretch,
		geometry->meshes[9].stretch,
		geometry->meshes[9].vertex_count * sizeof(*invalid_stretch));
	invalid_stretch[0] = NAN;
	invalid_geometry.meshes[9].stretch = invalid_stretch;
	if (!silk_test_check(
			!silk_vk_scene_pack_geometry(&invalid_geometry, &failed_pack) &&
			failed_pack.vertices == NULL && failed_pack.indices == NULL &&
			failed_pack.vertex_count == 0u && failed_pack.index_count == 0u,
			"non-finite HOSIERY auxiliary stretch is rejected failure-atomically"))
		goto cleanup;

	succeeded = 1;

cleanup:
	free(invalid_indices);
	free(invalid_positions);
	free(invalid_uvs);
	free(invalid_height);
	free(invalid_stretch);
	silk_vk_scene_destroy_geometry(&packed);
	if (succeeded &&
		!silk_test_check(
			packed.vertices == NULL && packed.indices == NULL &&
			packed.vertex_count == 0u && packed.index_count == 0u &&
			packed.mesh_count == 0u,
			"packed scene destroy releases ownership and resets the object"))
	{
		return 0;
	}
	return succeeded;
}

static int silk_test_renderer_hosiery_order(void)
{
	SilkCamera camera;
	SilkRendererSceneMeshRole far_role = SILK_RENDERER_SCENE_MESH_HOSIERY_RIGHT;
	SilkRendererSceneMeshRole near_role = SILK_RENDERER_SCENE_MESH_HOSIERY_LEFT;

	if (!silk_test_check(
			silk_camera_initialize(&camera),
			"initialize camera for hosiery ordering regression"))
		return 0;
	if (!silk_test_check(
			silk_renderer_scene_hosiery_order(&camera, &far_role, &near_role) &&
			far_role == SILK_RENDERER_SCENE_MESH_HOSIERY_LEFT &&
			near_role == SILK_RENDERER_SCENE_MESH_HOSIERY_RIGHT,
			"default camera keeps left hosiery far and right hosiery near"))
		return 0;
	if (!silk_test_check(
			silk_camera_rotate(&camera, 1.57079632679f, 0.0f) &&
			silk_renderer_scene_hosiery_order(&camera, &far_role, &near_role) &&
			far_role == SILK_RENDERER_SCENE_MESH_HOSIERY_LEFT &&
			near_role == SILK_RENDERER_SCENE_MESH_HOSIERY_RIGHT,
			"quarter yaw preserves the original right-near ordering"))
		return 0;
	if (!silk_test_check(
			silk_camera_rotate(&camera, 1.57079632679f, 0.0f) &&
			silk_renderer_scene_hosiery_order(&camera, &far_role, &near_role) &&
			far_role == SILK_RENDERER_SCENE_MESH_HOSIERY_RIGHT &&
			near_role == SILK_RENDERER_SCENE_MESH_HOSIERY_LEFT,
			"half turn swaps hosiery far and near roles"))
		return 0;
	if (!silk_test_check(
			silk_camera_roll(&camera, 0.41f) &&
			silk_renderer_scene_hosiery_order(&camera, &far_role, &near_role) &&
			far_role == SILK_RENDERER_SCENE_MESH_HOSIERY_RIGHT &&
			near_role == SILK_RENDERER_SCENE_MESH_HOSIERY_LEFT,
			"camera roll does not change horizontal hosiery sorting"))
		return 0;
	if (!silk_test_check(
			silk_camera_rotate(&camera, 0.0f, -1.56079632679f) &&
			silk_renderer_scene_hosiery_order(&camera, &far_role, &near_role) &&
			far_role == SILK_RENDERER_SCENE_MESH_HOSIERY_RIGHT &&
			near_role == SILK_RENDERER_SCENE_MESH_HOSIERY_LEFT,
			"near-vertical pitch preserves tracked world-up HOSIERY ordering"))
		return 0;

	return 1;
}

static int silk_test_renderer_scene_geometry(const SilkCoreApp *app)
{
	SilkRendererSceneGeometry geometry = {0};
	SilkRendererSceneGeometry snapshot;
	SilkSceneGeometry invalid_scene;
	const uint32_t dynamic_surface_flags =
		SILK_RENDERER_SCENE_MESH_FLAG_DYNAMIC_POSITIONS |
		SILK_RENDERER_SCENE_MESH_FLAG_DYNAMIC_NORMALS |
		SILK_RENDERER_SCENE_MESH_FLAG_DYNAMIC_BOUNDS;
	const uint32_t hosiery_flags =
		dynamic_surface_flags |
		SILK_RENDERER_SCENE_MESH_FLAG_DYNAMIC_AUXILIARY |
		SILK_RENDERER_SCENE_MESH_FLAG_TRANSPARENT |
		SILK_RENDERER_SCENE_MESH_FLAG_DOUBLE_SIDED |
		SILK_RENDERER_SCENE_MESH_FLAG_DEPTH_WRITE_DISABLED;

	if (app == NULL ||
		!silk_test_check(
			silk_renderer_scene_build_geometry(&app->scene, &geometry),
			"build CPU renderer geometry inventory"))
		return 0;

	if (!silk_test_check(
			geometry.mesh_count == SILK_RENDERER_SCENE_MESH_COUNT &&
			silk_renderer_scene_validate_geometry(&geometry),
			"inventory contains all 11 structurally valid scene meshes"))
		return 0;
	if (!silk_test_check(
			geometry.meshes[0].positions == app->scene.torso.yoke.positions &&
			geometry.meshes[1].positions == app->scene.torso.abdomen.positions &&
			geometry.meshes[1].height_above_band == app->scene.torso.height_above_band &&
			geometry.meshes[1].height_above_band_count == app->scene.torso.height_above_band_count,
			"torso inventory preserves yoke and abdomen attribute ownership"))
		return 0;
	if (!silk_test_check(
			geometry.meshes[2].positions == app->scene.leg_skin[0].positions &&
			geometry.meshes[3].positions == app->scene.leg_skin[1].positions &&
			geometry.meshes[2].side == -1 && geometry.meshes[3].side == 1 &&
			geometry.meshes[2].flags == dynamic_surface_flags &&
			geometry.meshes[3].flags == dynamic_surface_flags,
			"bilateral leg-skin streams preserve side and dynamic flags"))
		return 0;
	if (!silk_test_check(
			geometry.meshes[4].positions == app->scene.pelvic_saddle.positions &&
			geometry.meshes[5].positions == app->scene.briefs.positions &&
			geometry.meshes[6].positions == app->scene.skirt_simulation.render_mesh.positions &&
			geometry.meshes[7].positions == app->scene.skirt_simulation.hem_facing_mesh.positions &&
			geometry.meshes[8].positions == app->scene.skirt_rest_geometry.waistband_mesh.positions &&
			geometry.meshes[6].flags == dynamic_surface_flags &&
			geometry.meshes[7].flags == dynamic_surface_flags &&
			geometry.meshes[8].flags == 0u,
			"pelvic, briefs and skirt views map to their current CPU owners"))
		return 0;
	if (!silk_test_check(
			geometry.meshes[9].positions == app->scene.stockings[0].positions &&
			geometry.meshes[10].positions == app->scene.stockings[1].positions &&
			geometry.meshes[9].rest_positions == app->scene.stockings[0].rest_positions &&
			geometry.meshes[9].rest_normals == app->scene.stockings[0].rest_normals &&
			geometry.meshes[9].rest_wale == app->scene.stockings[0].rest_wale &&
			geometry.meshes[9].stretch == app->scene.stockings[0].stretch &&
			geometry.meshes[9].side == -1 && geometry.meshes[10].side == 1 &&
			geometry.meshes[9].flags == hosiery_flags &&
			geometry.meshes[10].flags == hosiery_flags,
			"hosiery inventory preserves rest/current streams and transparent state"))
		return 0;

	snapshot = geometry;
	invalid_scene = app->scene;
	invalid_scene.stockings[0].stretch = NULL;
	if (silk_renderer_scene_build_geometry(&invalid_scene, &geometry))
		return silk_test_check(0, "invalid source scene must be rejected");

	if (!silk_test_check(
			geometry.mesh_count == snapshot.mesh_count &&
				geometry.meshes[0].positions == snapshot.meshes[0].positions &&
				geometry.meshes[1].height_above_band == snapshot.meshes[1].height_above_band &&
				geometry.meshes[9].positions == snapshot.meshes[9].positions &&
				geometry.meshes[10].indices == snapshot.meshes[10].indices &&
				geometry.meshes[10].flags == snapshot.meshes[10].flags,
			"invalid source scene leaves the previous inventory unchanged"))
		return 0;

	return silk_test_vk_scene_geometry_pack(&geometry);
}

int main(void)
{
	if (!silk_test_check(
			silk_vk_scene_abi_contract_version() == SILK_VK_SCENE_ABI_VERSION,
			"runtime ABI contract version matches the declared C vertex layout") ||
		!silk_test_pointer_ray_zoom_range() ||
		!silk_test_input_owner_classification() ||
		!silk_test_renderer_hosiery_order())
		return 1;
	SilkCoreApp app;
	SilkRendererPick pick;
	SilkRendererPick original_pick;
	int jobs_ready = 0;
	int succeeded = 0;

	memset(&app, 0, sizeof(app));
	memset(&pick, 0xA5, sizeof(pick));

	if (!silk_test_check(silk_jobs_init(1u), "initialize one-worker POSIX jobs pool"))
		goto cleanup;
	jobs_ready = 1;

	if (!silk_test_check(silk_core_app_initialize(&app), "initialize CPU scene core"))
		goto cleanup;
	if (!silk_test_check(silk_core_app_validate(&app), "validate CPU scene core"))
		goto cleanup;

	if (!silk_test_check(
			app.body_pose.initialized == 1 && app.body_pose.state != NULL &&
			app.scene.torso.initialized == 1 &&
			app.scene.leg_skin[0].vertex_count > 0u &&
			app.scene.leg_skin[1].vertex_count > 0u &&
			app.scene.stockings[0].vertex_count > 0u &&
			app.scene.stockings[1].vertex_count > 0u &&
			app.scene.briefs.vertex_count > 0u &&
			app.scene.skirt_simulation.initialized == 1,
			"all initial body/hosiery/briefs/skirt CPU geometry exists"))
		goto cleanup;

	if (!silk_test_body_swing_response())
		goto cleanup;
	if (!silk_test_body_pose_reflex(&app))
		goto cleanup;
	if (!silk_test_vk_scene_frame_uniform(&app))
		goto cleanup;

	if (!silk_test_check(
			silk_core_app_pick(&app, 640.0f, 360.0f, 1280.0f, 720.0f, &pick),
			"CPU picking accepts a valid viewport"))
		goto cleanup;
	if (!silk_test_check(
			silk_renderer_pick_classify_region(&pick) != SILK_RENDERER_PICK_REGION_INVALID,
			"CPU picker returns a consistent surface classification"))
		goto cleanup;

	original_pick = pick;
	if (!silk_test_check(
			!silk_core_app_pick(&app, 640.0f, 360.0f, 0.0f, 720.0f, &pick),
			"CPU picking rejects a zero-width viewport"))
		goto cleanup;
	if (!silk_test_check(
			silk_test_pick_equal(&pick, &original_pick),
			"failed CPU picking leaves caller output unchanged"))
		goto cleanup;

	if (!silk_test_check(
			!silk_core_app_initialize(&app),
			"second initialization is rejected for a live core"))
		goto cleanup;

	if (!silk_test_core_drag_and_fixed_step(&app))
		goto cleanup;
	if (!silk_test_renderer_scene_geometry(&app))
		goto cleanup;

	silk_core_app_destroy(&app);
	if (!silk_test_check(
			app.initialized == 0 && app.scene.initialized == 0,
			"destroy returns the core to its zero state"))
		goto cleanup;

	succeeded = 1;

cleanup:
	silk_core_app_destroy(&app);
	if (jobs_ready)
		silk_jobs_shutdown();

	if (!succeeded)
		return 1;

	puts("PASS: Android portable CPU core host tests.");
	return 0;
}
