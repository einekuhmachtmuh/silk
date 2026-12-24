#include "core_app.h"

#include <math.h>
#include <string.h>

int silk_core_app_validate(const SilkCoreApp *app)
{
	SilkRendererRay ray;

	if (app == NULL ||
		app->initialized != 1 ||
		!silk_scene_validate_geometry(&app->scene) ||
		!isfinite(app->body_transform.rotation_z_radians) ||
		!isfinite(app->body_transform.translation_x))
		return 0;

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
		!silk_scene_build_geometry(&temporary.scene))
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

void silk_core_app_destroy(SilkCoreApp *app)
{
	if (app == NULL)
		return;

	silk_scene_destroy_geometry(&app->scene);
	memset(app, 0, sizeof(*app));
}
