#include "core_app.h"
#include "jobs.h"

#include <stdio.h>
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

int main(void)
{
	if (!silk_test_input_owner_classification())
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
			app.scene.torso.initialized == 1 &&
			app.scene.leg_skin[0].vertex_count > 0u &&
			app.scene.leg_skin[1].vertex_count > 0u &&
			app.scene.stockings[0].vertex_count > 0u &&
			app.scene.stockings[1].vertex_count > 0u &&
			app.scene.briefs.vertex_count > 0u &&
			app.scene.skirt_simulation.initialized == 1,
			"all initial body/hosiery/briefs/skirt CPU geometry exists"))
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
