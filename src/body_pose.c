#include "body_pose.h"

#include <float.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct SilkBodyPoseState
{
	SilkVec3 *bind_skin_positions[2];
	SilkVec3 *stage_skin_positions[2];
	SilkVec3 *stage_skin_normals[2];
	SilkVec3 *bind_stocking_rest_positions[2];
	SilkVec3 *stage_stocking_rest_positions[2];
	SilkVec3 *stage_stocking_rest_normals[2];
	SilkVec3 *stage_stocking_positions[2];
	SilkVec3 *stage_stocking_normals[2];
	SilkVec3 *stage_stocking_rest_wale[2];
	SilkVec3 *stage_rise_rest_positions;
	size_t vertex_count[2];
	size_t rise_node_count;
	float pose_amount[2];
	float target_pose_amount[2];
	double reflex_value;
	double reflex_velocity;
	double reflex_onset;
	double reflex_excitation;
	double reflex_last_load;
	double reflex_following;
	double reflex_balance;
	int reflex_side;
} SilkBodyPoseState;

static double silk_body_pose_smooth(double lower, double upper, double value)
{
	double t;

	if (value <= lower)
	{
		return 0.0;
	}
	if (value >= upper)
	{
		return 1.0;
	}

	t = (value - lower) / (upper - lower);
	return t * t * (3.0 - 2.0 * t);
}

static int silk_body_pose_is_finite_vec3(SilkVec3 value)
{
	return isfinite((double)value.x) &&
		isfinite((double)value.y) &&
		isfinite((double)value.z);
}

int silk_body_pose_evaluate_body_transform(
	double swing_offset_x,
	double reflex_balance,
	double elapsed_animation_seconds,
	SilkBodyTransform *transform)
{
	SilkBodyTransform candidate;
	double rotation;

	if (transform == NULL ||
		!isfinite(swing_offset_x) ||
		!isfinite(reflex_balance) ||
		!isfinite(elapsed_animation_seconds) ||
		elapsed_animation_seconds < 0.0)
		return 0;

	rotation = -swing_offset_x * 0.54 + reflex_balance * 0.018;
	if (!isfinite(rotation))
		return 0;
	if (rotation < -0.045)
		rotation = -0.045;
	else if (rotation > 0.045)
		rotation = 0.045;

	rotation += sin(elapsed_animation_seconds * 0.77) * 0.0022;
	if (!isfinite(rotation) || fabs(rotation) > (double)FLT_MAX)
		return 0;

	candidate.rotation_z_radians = (float)rotation;
	candidate.translation_x = (float)(sin(rotation) * 0.22);
	if (!isfinite((double)candidate.rotation_z_radians) ||
		!isfinite((double)candidate.translation_x))
		return 0;

	*transform = candidate;
	return 1;
}


int silk_body_swing_step(
	SilkBodySwing *swing,
	double delta_seconds,
	int held,
	SilkVec3 target_body_local,
	float held_tension)
{
	SilkBodySwing candidate;
	double sway_x;
	double sway_y;

	if (swing == NULL ||
		!isfinite(delta_seconds) ||
		delta_seconds < 0.0 ||
		delta_seconds > 0.0550001 ||
		(held != 0 && held != 1) ||
		!silk_body_pose_is_finite_vec3(target_body_local) ||
		!isfinite((double)held_tension) ||
		held_tension < 0.0f ||
		!isfinite(swing->offset_x) ||
		!isfinite(swing->offset_y) ||
		!isfinite(swing->velocity_x) ||
		!isfinite(swing->velocity_y) ||
		!isfinite(swing->tension) ||
		swing->tension < 0.0)
	{
		return 0;
	}

	candidate = *swing;
	candidate.tension = held ?
		(double)held_tension :
		candidate.tension * exp(-delta_seconds * 9.0);
	sway_x = held ? (double)target_body_local.x * 0.065 : 0.0;
	sway_y = held ? (double)target_body_local.y * 0.05 : 0.0;

	candidate.velocity_x +=
		((sway_x - candidate.offset_x) * 62.0 -
			6.0 * candidate.velocity_x) * delta_seconds;
	candidate.velocity_y +=
		((sway_y - candidate.offset_y) * 62.0 -
			6.0 * candidate.velocity_y) * delta_seconds;
	candidate.offset_x += candidate.velocity_x * delta_seconds;
	candidate.offset_y += candidate.velocity_y * delta_seconds;

	if (!isfinite(candidate.offset_x) ||
		!isfinite(candidate.offset_y) ||
		!isfinite(candidate.velocity_x) ||
		!isfinite(candidate.velocity_y) ||
		!isfinite(candidate.tension) ||
		candidate.tension < 0.0)
	{
		return 0;
	}

	*swing = candidate;
	return 1;
}

static void silk_body_pose_release_state(SilkBodyPoseState *state)
{
	size_t chart_index;

	if (state == NULL)
	{
		return;
	}

	for (chart_index = 0u; chart_index < 2u; ++chart_index)
	{
		free(state->bind_skin_positions[chart_index]);
		free(state->stage_skin_positions[chart_index]);
		free(state->stage_skin_normals[chart_index]);
		free(state->bind_stocking_rest_positions[chart_index]);
		free(state->stage_stocking_rest_positions[chart_index]);
		free(state->stage_stocking_rest_normals[chart_index]);
		free(state->stage_stocking_positions[chart_index]);
		free(state->stage_stocking_normals[chart_index]);
		free(state->stage_stocking_rest_wale[chart_index]);
	}

	free(state->stage_rise_rest_positions);
	free(state);
}

static int silk_body_pose_allocate_chart(
	SilkBodyPoseState *state,
	size_t chart_index,
	const SilkSceneGeometry *scene)
{
	const SilkGeometryMesh *skin = &scene->leg_skin[chart_index];
	const SilkStockingMesh *stocking = &scene->stockings[chart_index];
	const size_t vertex_count = skin->vertex_count;
	size_t vertex_index;

	if (vertex_count == 0u ||
		vertex_count != stocking->vertex_count ||
		vertex_count > SIZE_MAX / sizeof(SilkVec3) ||
		skin->positions == NULL || skin->normals == NULL ||
		stocking->rest_positions == NULL || stocking->rest_normals == NULL ||
		stocking->positions == NULL || stocking->normals == NULL ||
		stocking->rest_wale == NULL)
	{
		return 0;
	}

	state->vertex_count[chart_index] = vertex_count;
	state->bind_skin_positions[chart_index] =
		(SilkVec3 *)malloc(vertex_count * sizeof(SilkVec3));
	state->stage_skin_positions[chart_index] =
		(SilkVec3 *)malloc(vertex_count * sizeof(SilkVec3));
	state->stage_skin_normals[chart_index] =
		(SilkVec3 *)malloc(vertex_count * sizeof(SilkVec3));
	state->bind_stocking_rest_positions[chart_index] =
		(SilkVec3 *)malloc(vertex_count * sizeof(SilkVec3));
	state->stage_stocking_rest_positions[chart_index] =
		(SilkVec3 *)malloc(vertex_count * sizeof(SilkVec3));
	state->stage_stocking_rest_normals[chart_index] =
		(SilkVec3 *)malloc(vertex_count * sizeof(SilkVec3));
	state->stage_stocking_positions[chart_index] =
		(SilkVec3 *)malloc(vertex_count * sizeof(SilkVec3));
	state->stage_stocking_normals[chart_index] =
		(SilkVec3 *)malloc(vertex_count * sizeof(SilkVec3));
	state->stage_stocking_rest_wale[chart_index] =
		(SilkVec3 *)malloc(vertex_count * sizeof(SilkVec3));
	if (state->bind_skin_positions[chart_index] == NULL ||
		state->stage_skin_positions[chart_index] == NULL ||
		state->stage_skin_normals[chart_index] == NULL ||
		state->bind_stocking_rest_positions[chart_index] == NULL ||
		state->stage_stocking_rest_positions[chart_index] == NULL ||
		state->stage_stocking_rest_normals[chart_index] == NULL ||
		state->stage_stocking_positions[chart_index] == NULL ||
		state->stage_stocking_normals[chart_index] == NULL ||
		state->stage_stocking_rest_wale[chart_index] == NULL)
	{
		return 0;
	}

	memcpy(
		state->bind_skin_positions[chart_index],
		skin->positions,
		vertex_count * sizeof(SilkVec3));
	memcpy(
		state->bind_stocking_rest_positions[chart_index],
		stocking->rest_positions,
		vertex_count * sizeof(SilkVec3));

	for (vertex_index = 0u; vertex_index < vertex_count; ++vertex_index)
	{
		if (!silk_body_pose_is_finite_vec3(
				state->bind_skin_positions[chart_index][vertex_index]) ||
			!silk_body_pose_is_finite_vec3(
				state->bind_stocking_rest_positions[chart_index][vertex_index]))
		{
			return 0;
		}
	}

	return 1;
}

int silk_body_pose_initialize(
	SilkBodyPose *pose,
	const SilkSceneGeometry *scene)
{
	SilkBodyPoseState *state;
	size_t chart_index;

	if (pose == NULL || pose->initialized != 0 || pose->state != NULL ||
		scene == NULL || !silk_scene_validate_geometry(scene))
	{
		return 0;
	}

	state = (SilkBodyPoseState *)calloc(1u, sizeof(*state));
	if (state == NULL)
	{
		return 0;
	}

	for (chart_index = 0u; chart_index < 2u; ++chart_index)
	{
		if (!silk_body_pose_allocate_chart(state, chart_index, scene))
		{
			silk_body_pose_release_state(state);
			return 0;
		}
	}

	state->rise_node_count = scene->rise_stitches.node_count;
	if (state->rise_node_count == 0u ||
		state->rise_node_count > SIZE_MAX / sizeof(SilkVec3))
	{
		silk_body_pose_release_state(state);
		return 0;
	}

	state->stage_rise_rest_positions = (SilkVec3 *)malloc(
		state->rise_node_count * sizeof(SilkVec3));
	if (state->stage_rise_rest_positions == NULL)
	{
		silk_body_pose_release_state(state);
		return 0;
	}

	state->reflex_side = 1;
	pose->state = state;
	pose->initialized = 1;
	return 1;
}

int silk_body_pose_advance_reflex(
	SilkBodyPose *pose,
	double delta_seconds,
	int held,
	float tension,
	int active_side)
{
	SilkBodyPoseState *state;
	int loaded;
	double elapsed_before;
	double load_rate;
	double load;
	double target;
	double omega;
	double error;
	double b;
	double exponential;

	if (pose == NULL || pose->initialized != 1 || pose->state == NULL ||
		!isfinite(delta_seconds) || delta_seconds < 0.0 || delta_seconds > 0.0550001 ||
		(held != 0 && held != 1) ||
		!isfinite((double)tension) || tension < 0.0f ||
		(active_side != -1 && active_side != 1))
	{
		return 0;
	}

	state = (SilkBodyPoseState *)pose->state;
	loaded = held && tension > 0.065f;
	elapsed_before = state->reflex_onset;
	state->reflex_onset = loaded ? state->reflex_onset + delta_seconds : 0.0;
	load_rate = loaded && delta_seconds > 0.0 ?
		fmax(0.0, ((double)tension - state->reflex_last_load) / delta_seconds) : 0.0;
	state->reflex_excitation = fmax(
		state->reflex_excitation * exp(-delta_seconds / 0.68),
		silk_body_pose_smooth(0.25, 1.6, load_rate));
	if (state->reflex_onset > 0.055 && elapsed_before <= 0.055)
	{
		state->reflex_excitation = 1.0;
	}
	if (loaded)
	{
		state->reflex_side = active_side;
	}
	state->reflex_last_load = loaded ? (double)tension : 0.0;

	load = loaded && state->reflex_onset > 0.055 ?
		silk_body_pose_smooth(0.065, 0.66, (double)tension) : 0.0;
	target = load * (0.49 + 0.51 * state->reflex_excitation);
	omega = target > state->reflex_value ? 18.0 : 8.7;
	error = state->reflex_value - target;
	b = state->reflex_velocity + omega * error;
	exponential = exp(-omega * delta_seconds);
	state->reflex_value = target +
		(error + b * delta_seconds) * exponential;
	state->reflex_velocity =
		(state->reflex_velocity - omega * b * delta_seconds) * exponential;

	if (state->reflex_value < 0.0)
	{
		state->reflex_value = 0.0;
	}
	else if (state->reflex_value > 1.0)
	{
		state->reflex_value = 1.0;
	}

	if (target == 0.0 && state->reflex_value < 0.0003 &&
		fabs(state->reflex_velocity) < 0.005)
	{
		state->reflex_value = 0.0;
		state->reflex_velocity = 0.0;
	}

	state->reflex_following +=
		(state->reflex_value * 0.88 - state->reflex_following) *
		(1.0 - exp(-delta_seconds * 8.2));
	state->reflex_balance +=
		((double)state->reflex_side * state->reflex_following -
			state->reflex_balance) *
		(1.0 - exp(-delta_seconds * 6.5));

	if (state->reflex_value == 0.0 && state->reflex_following < 0.0006)
	{
		state->reflex_following = 0.0;
		state->reflex_balance = 0.0;
	}

	state->target_pose_amount[0] =
		(float)(state->reflex_side < 0 ?
			state->reflex_value : state->reflex_following);
	state->target_pose_amount[1] =
		(float)(state->reflex_side > 0 ?
			state->reflex_value : state->reflex_following);
	return isfinite((double)state->target_pose_amount[0]) &&
		isfinite((double)state->target_pose_amount[1]);
}


int silk_body_pose_get_reflex_balance(const SilkBodyPose *pose, double *balance)
{
	const SilkBodyPoseState *state;
	double candidate;

	if (pose == NULL || pose->initialized != 1 || pose->state == NULL ||
		balance == NULL)
		return 0;

	state = (const SilkBodyPoseState *)pose->state;
	candidate = state->reflex_balance;
	if (!isfinite(candidate))
		return 0;

	*balance = candidate;
	return 1;
}


static int silk_body_pose_chart_has_active_patch(
	size_t chart_index,
	const SilkStockingPatch *leg_patch,
	const SilkStockingRisePatch *rise_patch)
{
	if (leg_patch != NULL && leg_patch->side == (chart_index == 0u ? -1 : 1))
	{
		return 1;
	}
	if (rise_patch != NULL &&
		(rise_patch->mesh_mask & (uint32_t)(1u << chart_index)) != 0u)
	{
		return 1;
	}
	return 0;
}

static int silk_body_pose_validate_colliders(
	const SilkLegColliders *colliders,
	const float pose_amount[2])
{
	size_t chart_index;

	if (colliders == NULL || colliders->initialized != 1)
	{
		return 0;
	}

	for (chart_index = 0u; chart_index < 2u; ++chart_index)
	{
		const SilkLegCollider *leg = &colliders->legs[chart_index];
		size_t row_index;

		if (leg->initialized != 1 ||
			leg->side != (chart_index == 0u ? -1 : 1) ||
			leg->rows == NULL ||
			leg->row_count !=
				(size_t)SILK_GEOMETRY_LEG_COLLIDER_ROW_COUNT ||
			!isfinite((double)pose_amount[chart_index]) ||
			pose_amount[chart_index] < 0.0f ||
			pose_amount[chart_index] > 1.0f)
		{
			return 0;
		}

		for (row_index = 0u; row_index < leg->row_count; ++row_index)
		{
			const SilkLegColliderRow *row = &leg->rows[row_index];
			const double center_x =
				(double)row->bind_center_x +
				(double)row->pose_travel_x * (double)pose_amount[chart_index];
			const double center_z =
				(double)row->bind_center_z +
				(double)row->pose_travel_z * (double)pose_amount[chart_index];

			if (!isfinite((double)row->bind_center_x) ||
				!isfinite((double)row->bind_center_z) ||
				!isfinite((double)row->pose_travel_x) ||
				!isfinite((double)row->pose_travel_z) ||
				!isfinite(center_x) || !isfinite(center_z) ||
				fabs(center_x) > (double)FLT_MAX ||
				fabs(center_z) > (double)FLT_MAX)
			{
				return 0;
			}
		}
	}

	return 1;
}

static int silk_body_pose_update_rest_wale(
	const SilkVec3 *positions,
	size_t vertex_count,
	SilkVec3 *rest_wale)
{
	const size_t columns = (size_t)SILK_GEOMETRY_LEG_GRID_COLUMNS;
	const size_t rows = (size_t)SILK_GEOMETRY_LEG_GRID_ROWS;
	const size_t stride = columns + 1u;
	size_t row_index;

	if (positions == NULL || rest_wale == NULL ||
		vertex_count != (rows + 1u) * stride)
	{
		return 0;
	}

	for (row_index = 0u; row_index <= rows; ++row_index)
	{
		const size_t lower_row = row_index > 0u ? row_index - 1u : row_index;
		const size_t upper_row = row_index < rows ? row_index + 1u : row_index;
		size_t column_index;

		for (column_index = 0u; column_index <= columns; ++column_index)
		{
			const size_t vertex_index = row_index * stride + column_index;
			const SilkVec3 lower = positions[lower_row * stride + column_index];
			const SilkVec3 upper = positions[upper_row * stride + column_index];
			double x = (double)upper.x - (double)lower.x;
			double y = (double)upper.y - (double)lower.y;
			double z = (double)upper.z - (double)lower.z;
			const double length = sqrt(x * x + y * y + z * z);

			if (!isfinite(length))
			{
				return 0;
			}
			if (length > 0.0)
			{
				const double inverse_length = 1.0 / length;
				x *= inverse_length;
				y *= inverse_length;
				z *= inverse_length;
			}
			else
			{
				x = 0.0;
				y = 0.0;
				z = 0.0;
			}

			rest_wale[vertex_index].x = (float)x;
			rest_wale[vertex_index].y = (float)y;
			rest_wale[vertex_index].z = (float)z;
		}
	}

	return 1;
}

int silk_body_pose_apply(
	SilkBodyPose *pose,
	SilkSceneGeometry *scene,
	SilkStockingPatch *leg_patch,
	SilkStockingRisePatch *rise_patch,
	int *geometry_changed)
{
	static const int scene_sides[2] = {-1, 1};
	SilkBodyPoseState *state;
	SilkVec3 skin_bounds_center[2];
	SilkVec3 stocking_rest_bounds_center[2];
	SilkVec3 stocking_bounds_center[2];
	float skin_bounds_radius[2] = {0.0f, 0.0f};
	float stocking_rest_bounds_radius[2] = {0.0f, 0.0f};
	float stocking_bounds_radius[2] = {0.0f, 0.0f};
	int chart_changed[2] = {0, 0};
	size_t chart_index;
	int any_changed = 0;

	if (pose == NULL || pose->initialized != 1 || pose->state == NULL ||
		scene == NULL || scene->initialized != 1 ||
		geometry_changed == NULL ||
		(leg_patch != NULL &&
			(leg_patch->initialized != 1 ||
				(leg_patch->side != -1 && leg_patch->side != 1) ||
				leg_patch->nodes == NULL || leg_patch->node_count == 0u)) ||
		(rise_patch != NULL &&
			(rise_patch->initialized != 1 ||
				(rise_patch->mesh_mask & ~3u) != 0u ||
				rise_patch->mesh_mask == 0u ||
				rise_patch->nodes == NULL || rise_patch->node_count == 0u)) ||
		(leg_patch != NULL && rise_patch != NULL))
	{
		return 0;
	}

	state = (SilkBodyPoseState *)pose->state;
	if (state->rise_node_count != scene->rise_stitches.node_count ||
		state->stage_rise_rest_positions == NULL ||
		scene->rise_stitches.nodes == NULL ||
		scene->rise_stitches.copies == NULL)
	{
		return 0;
	}

	if (leg_patch != NULL)
	{
		const size_t patch_chart = leg_patch->side < 0 ? 0u : 1u;
		size_t node_index;
		for (node_index = 0u; node_index < leg_patch->node_count; ++node_index)
		{
			if ((size_t)leg_patch->nodes[node_index].vertex_index >=
				state->vertex_count[patch_chart])
			{
				return 0;
			}
		}
	}
	if (rise_patch != NULL)
	{
		size_t node_index;
		for (node_index = 0u; node_index < rise_patch->node_count; ++node_index)
		{
			const SilkStockingRisePatchNode *node =
				&rise_patch->nodes[node_index];
			if (node->chart_index > 1u ||
				(size_t)node->vertex_index >= state->vertex_count[node->chart_index])
			{
				return 0;
			}
		}
	}

	for (chart_index = 0u; chart_index < 2u; ++chart_index)
	{
		const SilkGeometryMesh *skin = &scene->leg_skin[chart_index];
		const SilkStockingMesh *stocking = &scene->stockings[chart_index];
		const size_t vertex_count = state->vertex_count[chart_index];
		const size_t byte_count = vertex_count * sizeof(SilkVec3);
		const float target_amount = state->target_pose_amount[chart_index];

		if (skin->side != scene_sides[chart_index] ||
			stocking->side != scene_sides[chart_index] ||
			skin->vertex_count != vertex_count ||
			stocking->vertex_count != vertex_count ||
			skin->positions == NULL || skin->normals == NULL ||
			stocking->rest_positions == NULL ||
			stocking->rest_normals == NULL ||
			stocking->positions == NULL || stocking->normals == NULL ||
			stocking->rest_wale == NULL ||
			state->bind_skin_positions[chart_index] == NULL ||
			state->stage_skin_positions[chart_index] == NULL ||
			state->stage_skin_normals[chart_index] == NULL ||
			state->bind_stocking_rest_positions[chart_index] == NULL ||
			state->stage_stocking_rest_positions[chart_index] == NULL ||
			state->stage_stocking_rest_normals[chart_index] == NULL ||
			state->stage_stocking_positions[chart_index] == NULL ||
			state->stage_stocking_normals[chart_index] == NULL ||
			state->stage_stocking_rest_wale[chart_index] == NULL ||
			!isfinite((double)target_amount) ||
			target_amount < 0.0f || target_amount > 1.0f ||
			vertex_count > SIZE_MAX / sizeof(SilkVec3))
		{
			return 0;
		}

		chart_changed[chart_index] =
			fabsf(target_amount - state->pose_amount[chart_index]) >= 1.0e-6f;
		any_changed |= chart_changed[chart_index];
		(void)byte_count;
	}

	if (!any_changed)
	{
		*geometry_changed = 0;
		return 1;
	}

	for (chart_index = 0u; chart_index < 2u; ++chart_index)
	{
		const SilkGeometryMesh *skin = &scene->leg_skin[chart_index];
		const SilkStockingMesh *stocking = &scene->stockings[chart_index];
		SilkVec3 *stage_skin_positions = state->stage_skin_positions[chart_index];
		SilkVec3 *stage_skin_normals = state->stage_skin_normals[chart_index];
		SilkVec3 *stage_rest_positions =
			state->stage_stocking_rest_positions[chart_index];
		SilkVec3 *stage_rest_normals =
			state->stage_stocking_rest_normals[chart_index];
		SilkVec3 *stage_positions = state->stage_stocking_positions[chart_index];
		SilkVec3 *stage_normals = state->stage_stocking_normals[chart_index];
		SilkVec3 *stage_rest_wale =
			state->stage_stocking_rest_wale[chart_index];
		const size_t vertex_count = state->vertex_count[chart_index];
		const size_t byte_count = vertex_count * sizeof(SilkVec3);
		const float target_amount = state->target_pose_amount[chart_index];

		if (!chart_changed[chart_index])
		{
			memcpy(stage_skin_positions, skin->positions, byte_count);
			memcpy(stage_skin_normals, skin->normals, byte_count);
			memcpy(stage_rest_positions, stocking->rest_positions, byte_count);
			memcpy(stage_rest_normals, stocking->rest_normals, byte_count);
			memcpy(stage_positions, stocking->positions, byte_count);
			memcpy(stage_normals, stocking->normals, byte_count);
			memcpy(stage_rest_wale, stocking->rest_wale, byte_count);
			skin_bounds_center[chart_index] = skin->bounds_center;
			skin_bounds_radius[chart_index] = skin->bounds_radius;
			stocking_rest_bounds_center[chart_index] =
				stocking->rest_bounds_center;
			stocking_rest_bounds_radius[chart_index] =
				stocking->rest_bounds_radius;
			stocking_bounds_center[chart_index] = stocking->bounds_center;
			stocking_bounds_radius[chart_index] = stocking->bounds_radius;
			continue;
		}

		{
			const size_t stride =
				(size_t)SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u;
			size_t row_index;

			for (row_index = 0u;
				row_index <= (size_t)SILK_GEOMETRY_LEG_GRID_ROWS;
				++row_index)
			{
				SilkVec3 travel;
				const double row_y =
					(double)row_index * SILK_GEOMETRY_TORSO_HEIGHT /
					(double)SILK_GEOMETRY_LEG_GRID_ROWS;
				size_t column_index;

				if (!silk_geometry_sample_leg_pose_travel(
						&scene->profiles,
						(float)row_y,
						scene_sides[chart_index],
						&travel))
				{
					return 0;
				}
				travel.x *= target_amount;
				travel.z *= target_amount;

				for (column_index = 0u;
					column_index <= (size_t)SILK_GEOMETRY_LEG_GRID_COLUMNS;
					++column_index)
				{
					const size_t vertex_index =
						row_index * stride + column_index;
					const SilkVec3 bind_skin =
						state->bind_skin_positions[chart_index][vertex_index];
					const SilkVec3 bind_rest =
						state->bind_stocking_rest_positions[chart_index][vertex_index];
					const SilkVec3 old_rest =
						stocking->rest_positions[vertex_index];
					const SilkVec3 old_current =
						stocking->positions[vertex_index];
					SilkVec3 new_rest = {
						bind_rest.x + travel.x,
						bind_rest.y,
						bind_rest.z + travel.z
					};
					const int preserve_current =
						silk_body_pose_chart_has_active_patch(
							chart_index, leg_patch, rise_patch);

					stage_skin_positions[vertex_index].x =
						bind_skin.x + travel.x;
					stage_skin_positions[vertex_index].y = bind_skin.y;
					stage_skin_positions[vertex_index].z =
						bind_skin.z + travel.z;
					stage_rest_positions[vertex_index] = new_rest;
					if (preserve_current)
					{
						stage_positions[vertex_index].x =
							new_rest.x + (old_current.x - old_rest.x);
						stage_positions[vertex_index].y =
							new_rest.y + (old_current.y - old_rest.y);
						stage_positions[vertex_index].z =
							new_rest.z + (old_current.z - old_rest.z);
					}
					else
					{
						stage_positions[vertex_index] = new_rest;
					}
				}
			}
		}

		if (!silk_geometry_rebuild_mesh_derived_data(
				skin,
				stage_skin_positions,
				stage_skin_normals,
				&skin_bounds_center[chart_index],
				&skin_bounds_radius[chart_index]) ||
			!silk_geometry_rebuild_stocking_derived_data(
				stocking,
				stage_rest_positions,
				stage_rest_normals,
				&stocking_rest_bounds_center[chart_index],
				&stocking_rest_bounds_radius[chart_index]) ||
			!silk_geometry_rebuild_stocking_derived_data(
				stocking,
				stage_positions,
				stage_normals,
				&stocking_bounds_center[chart_index],
				&stocking_bounds_radius[chart_index]) ||
			!silk_body_pose_update_rest_wale(
				stage_rest_positions, vertex_count, stage_rest_wale))
		{
			return 0;
		}
	}

	if (!silk_geometry_update_rise_stitch_normals(
			&scene->rise_stitches,
			&scene->stockings[0],
			state->stage_stocking_rest_positions[0],
			state->stage_stocking_rest_normals[0],
			&scene->stockings[1],
			state->stage_stocking_rest_positions[1],
			state->stage_stocking_rest_normals[1]) ||
		!silk_geometry_update_rise_stitch_normals(
			&scene->rise_stitches,
			&scene->stockings[0],
			state->stage_stocking_positions[0],
			state->stage_stocking_normals[0],
			&scene->stockings[1],
			state->stage_stocking_positions[1],
			state->stage_stocking_normals[1]))
	{
		return 0;
	}

	{
		size_t node_index;
		for (node_index = 0u;
			node_index < state->rise_node_count;
			++node_index)
		{
			const SilkRiseStitchNode *node =
				&scene->rise_stitches.nodes[node_index];
			const SilkRiseStitchCopy *copy;

			if (node->copy_count == 0u ||
				node->copy_offset > scene->rise_stitches.copy_count ||
				node->copy_count >
					scene->rise_stitches.copy_count - node->copy_offset)
			{
				return 0;
			}
			copy = &scene->rise_stitches.copies[node->copy_offset];
			if (copy->chart_index > 1u ||
				(size_t)copy->vertex_index >=
					state->vertex_count[copy->chart_index])
			{
				return 0;
			}
			state->stage_rise_rest_positions[node_index] =
				state->stage_stocking_rest_positions[copy->chart_index]
					[copy->vertex_index];
		}
	}

	if (!silk_body_pose_validate_colliders(
			&scene->leg_colliders, state->target_pose_amount))
	{
		return 0;
	}

	/*
	 * Both sides were validated above. These calls now have no remaining
	 * failure condition, so collider publication precedes the mesh commit.
	 */
	if (!silk_geometry_update_leg_collider_pose(
			&scene->leg_colliders, -1, state->target_pose_amount[0]) ||
		!silk_geometry_update_leg_collider_pose(
			&scene->leg_colliders, 1, state->target_pose_amount[1]))
	{
		return 0;
	}

	for (chart_index = 0u; chart_index < 2u; ++chart_index)
	{
		SilkGeometryMesh *skin = &scene->leg_skin[chart_index];
		SilkStockingMesh *stocking = &scene->stockings[chart_index];
		const size_t byte_count =
			state->vertex_count[chart_index] * sizeof(SilkVec3);

		if (chart_changed[chart_index])
		{
			memcpy(
				skin->positions,
				state->stage_skin_positions[chart_index],
				byte_count);
			skin->bounds_center = skin_bounds_center[chart_index];
			skin->bounds_radius = skin_bounds_radius[chart_index];
			memcpy(
				stocking->rest_positions,
				state->stage_stocking_rest_positions[chart_index],
				byte_count);
			memcpy(
				stocking->positions,
				state->stage_stocking_positions[chart_index],
				byte_count);
			memcpy(
				stocking->rest_wale,
				state->stage_stocking_rest_wale[chart_index],
				byte_count);
			stocking->rest_bounds_center =
				stocking_rest_bounds_center[chart_index];
			stocking->rest_bounds_radius =
				stocking_rest_bounds_radius[chart_index];
			stocking->bounds_center = stocking_bounds_center[chart_index];
			stocking->bounds_radius = stocking_bounds_radius[chart_index];
			state->pose_amount[chart_index] =
				state->target_pose_amount[chart_index];
		}

		/*
		 * Rise seam joining can change a chart's normals even when only the
		 * other side moved. Publish both normal arrays after the shared pass.
		 */
		memcpy(
			skin->normals,
			state->stage_skin_normals[chart_index],
			byte_count);
		memcpy(
			stocking->rest_normals,
			state->stage_stocking_rest_normals[chart_index],
			byte_count);
		memcpy(
			stocking->normals,
			state->stage_stocking_normals[chart_index],
			byte_count);
	}

	/*
	 * The visible fabric is translated together with the posed rest surface.
	 * Rebase cached patch frames after the candidate arrays are committed so
	 * the next fixed step neither invents velocity nor projects on the old leg.
	 */
	if (leg_patch != NULL)
	{
		const size_t patch_chart = leg_patch->side < 0 ? 0u : 1u;
		size_t node_index;
		for (node_index = 0u; node_index < leg_patch->node_count; ++node_index)
		{
			SilkStockingPatchNode *node = &leg_patch->nodes[node_index];
			const size_t vertex_index = (size_t)node->vertex_index;
			node->rest_normal =
				scene->stockings[patch_chart].rest_normals[vertex_index];
			node->previous_position =
				scene->stockings[patch_chart].positions[vertex_index];
		}
	}
	if (rise_patch != NULL)
	{
		size_t node_index;
		for (node_index = 0u; node_index < rise_patch->node_count; ++node_index)
		{
			SilkStockingRisePatchNode *node = &rise_patch->nodes[node_index];
			const size_t chart = (size_t)node->chart_index;
			const size_t vertex_index = (size_t)node->vertex_index;
			node->rest_normal =
				scene->stockings[chart].rest_normals[vertex_index];
			node->previous_position =
				scene->stockings[chart].positions[vertex_index];
		}
	}

	for (chart_index = 0u;
		chart_index < state->rise_node_count;
		++chart_index)
	{
		scene->rise_stitches.nodes[chart_index].rest_position =
			state->stage_rise_rest_positions[chart_index];
	}

	*geometry_changed = 1;
	return 1;
}

void silk_body_pose_destroy(SilkBodyPose *pose)
{
	if (pose == NULL)
	{
		return;
	}

	if (pose->state != NULL)
	{
		silk_body_pose_release_state((SilkBodyPoseState *)pose->state);
	}
	memset(pose, 0, sizeof(*pose));
}
