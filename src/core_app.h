#ifndef SILK_CORE_APP_H
#define SILK_CORE_APP_H

#include "renderer_pick.h"

/*
 * Portable authoritative state for one SILK application instance.
 *
 * The caller must zero-initialize this object before the first initialize
 * call. It owns CPU scene geometry, camera state and the current body transform.
 * Android handles, jobs pools, Vulkan objects and window resources stay outside.
 */
typedef struct SilkCoreApp
{
	SilkSceneGeometry scene;
	SilkCamera camera;
	SilkBodyTransform body_transform;
	int initialized;
} SilkCoreApp;

/* Build the initial CPU scene transactionally; the destination must be empty. */
int silk_core_app_initialize(SilkCoreApp *app);

/* Validate the authoritative scene and camera/body transform state. */
int silk_core_app_validate(const SilkCoreApp *app);

/* CPU nearest-surface picking; output is unchanged when the operation fails. */
int silk_core_app_pick(
	const SilkCoreApp *app,
	float pointer_x_pixels,
	float pointer_y_pixels,
	float viewport_width_pixels,
	float viewport_height_pixels,
	SilkRendererPick *result);

/* Destroy owned CPU geometry and return the object to its zero state. */
void silk_core_app_destroy(SilkCoreApp *app);

#endif
