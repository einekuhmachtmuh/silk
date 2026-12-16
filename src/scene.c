#include "geometry.h"
#include "debug.h"
#include "scene_internal.h"
#include "jobs.h"
#include "stitch.h"
#include "skirt.h"
#include <windows.h>
#include <stdlib.h>
#include <string.h>

static void silk_scene_build_body_job(void *arg)
{
	SILK_DEBUG_CPU_BEGIN(timer);
	silk_geometry_build_body(arg);
	SILK_DEBUG_CPU_END(timer, "scene.body_geometry.cpu");
}

static void silk_scene_build_stockings_job(void *arg)
{
	SILK_DEBUG_CPU_BEGIN(timer);
	silk_geometry_build_stockings(arg);
	SILK_DEBUG_CPU_END(timer, "scene.stockings_geometry.cpu");
}

static int silk_scene_is_complete(const SilkSceneData *scene)
{
	if (scene == NULL || scene->body.vertices == NULL || scene->body.indices == NULL ||
		scene->body.vertex_count == 0u || scene->body.index_count == 0u)
	{
		SILK_DEBUG_LOG_A("Silk scene: body geometry is incomplete.\n");
		return 0;
	}
	if (scene->pelvic_saddle_vertex_count != SILK_PELVIC_SADDLE_VERTEX_COUNT ||
		scene->pelvic_saddle_vertex_offset > scene->body.vertex_count ||
		scene->pelvic_saddle_vertex_count > scene->body.vertex_count - scene->pelvic_saddle_vertex_offset)
	{
		SILK_DEBUG_LOG_A("Silk scene: source pelvic saddle skin chart is incomplete.\n");
		return 0;
	}
	if (scene->briefs.vertices == NULL || scene->briefs.indices == NULL || scene->briefs.vertex_count == 0u ||
		scene->briefs.index_count == 0u)
	{
		SILK_DEBUG_LOG_A("Silk scene: fitted brief geometry is incomplete.\n");
		return 0;
	}
	if (scene->particles == NULL || scene->stock_uv == NULL || scene->stock_attributes == NULL ||
		scene->stock_indices == NULL || scene->stock_vertex_count != SILK_STOCKING_PARTICLE_COUNT ||
		scene->stock_index_count == 0u || scene->stock_index_count % 3u != 0u)
	{
		SILK_DEBUG_LOG_A("Silk scene: hosiery geometry or particle data is incomplete.\n");
		return 0;
	}
	if (scene->stock_leg_index_offset[0] != 0u || scene->stock_leg_index_count[0] == 0u ||
		scene->stock_leg_index_count[0] % 3u != 0u ||
		scene->stock_leg_index_offset[1] != scene->stock_leg_index_count[0] ||
		scene->stock_leg_index_offset[1] > scene->stock_index_count || scene->stock_leg_index_count[1] == 0u ||
		scene->stock_leg_index_count[1] % 3u != 0u ||
		scene->stock_leg_index_count[1] != scene->stock_index_count - scene->stock_leg_index_offset[1])
	{
		SILK_DEBUG_LOG_A("Silk scene: left/right stocking index ranges are invalid.\n");
		return 0;
	}
	if (scene->leg_colliders == NULL || scene->leg_collider_row_count != SILK_LEG_COLLIDER_COUNT)
	{
		SILK_DEBUG_LOG_A("Silk scene: per-height leg collision data is incomplete.\n");
		return 0;
	}
	if (scene->stitch_nodes == NULL || scene->stitch_node_count == 0u || scene->stitch_shared_node_count == 0u)
	{
		SILK_DEBUG_LOG_A("Silk scene: shared stitch topology is incomplete.\n");
		return 0;
	}
	if (scene->skirt.vertices == NULL || scene->skirt.indices == NULL || scene->skirt.vertex_count == 0u ||
		scene->skirt.index_count == 0u || scene->skirt_sim == NULL)
	{
		SILK_DEBUG_LOG_A("Silk scene: skirt geometry or simulation is incomplete.\n");
		return 0;
	}
	if (scene->hem_facing.vertices == NULL || scene->hem_facing.indices == NULL || scene->waistband.vertices == NULL ||
		scene->waistband.indices == NULL || scene->hem_facing.index_count == 0u || scene->waistband.index_count == 0u)
	{
		SILK_DEBUG_LOG_A("Silk scene: hem-facing or waistband geometry is incomplete.\n");
		return 0;
	}
	return 1;
}

int silk_scene_build(SilkSceneData *scene)
{
	int body_submitted, hosiery_submitted;
	if (scene == NULL)
	{
		SILK_DEBUG_LOG_A("Silk scene: null scene passed to silk_scene_build.\n");
		return 0;
	}
	memset(scene, 0, sizeof(*scene));
	SILK_DEBUG_CPU_BEGIN(arch_timer);
	silk_geometry_prepare_arch_offsets();
	SILK_DEBUG_CPU_END(arch_timer, "scene.arch_offsets.cpu");
	SILK_DEBUG_CPU_BEGIN(jobs_init_timer);
	if (!silk_jobs_init(0u))
	{
		SILK_DEBUG_CPU_END(jobs_init_timer, "scene.jobs_init.cpu");
		SILK_DEBUG_LOG_A("Silk scene: worker pool unavailable; using sequential geometry construction.\n");
		silk_scene_build_body_job(scene);
		silk_scene_build_stockings_job(scene);
		SILK_DEBUG_CPU_BEGIN(briefs_timer);
		SILK_DEBUG_CPU_BEGIN(briefs_timer);
		if (!silk_geometry_build_briefs(scene))
			SILK_DEBUG_LOG_A(
				"Silk scene: fitted brief construction failed; skirt collision build will be rejected.\n");
		SILK_DEBUG_CPU_END(briefs_timer, "scene.briefs_geometry.cpu");
		SILK_DEBUG_CPU_END(briefs_timer, "scene.briefs_geometry.cpu");
		SILK_DEBUG_CPU_BEGIN(skirt_build_timer);
		SILK_DEBUG_CPU_BEGIN(skirt_build_timer);
		silk_geometry_build_skirt(scene);
		SILK_DEBUG_CPU_END(skirt_build_timer, "scene.skirt_geometry.cpu");
		SILK_DEBUG_CPU_END(skirt_build_timer, "scene.skirt_geometry.cpu");
	}
	else
	{
		body_submitted = silk_jobs_submit(silk_scene_build_body_job, scene);
		hosiery_submitted = silk_jobs_submit(silk_scene_build_stockings_job, scene);
		SILK_DEBUG_CPU_END(jobs_init_timer, "scene.jobs_init.cpu");
		SILK_DEBUG_CPU_BEGIN(jobs_wait_timer);
		silk_jobs_wait();
		SILK_DEBUG_CPU_END(jobs_wait_timer, "scene.jobs_wait.cpu");
		if (!body_submitted)
		{
			SILK_DEBUG_LOG_A("Silk scene: body build job was not queued; running it on the caller thread.\n");
			silk_scene_build_body_job(scene);
		}
		if (!hosiery_submitted)
		{
			SILK_DEBUG_LOG_A("Silk scene: hosiery build job was not queued; running it on the caller thread.\n");
			silk_scene_build_stockings_job(scene);
		}
		if (!silk_geometry_build_briefs(scene))
			SILK_DEBUG_LOG_A(
				"Silk scene: fitted brief construction failed; skirt collision build will be rejected.\n");
		silk_geometry_build_skirt(scene);
	}
	SILK_DEBUG_CPU_BEGIN(collider_timer);
	if (!silk_geometry_build_leg_colliders(scene))
		SILK_DEBUG_LOG_A("Silk scene: per-height leg collider construction failed.\n");
	SILK_DEBUG_CPU_END(collider_timer, "scene.leg_colliders.cpu");
	SILK_DEBUG_CPU_BEGIN(stitch_timer);
	if (!silk_stitch_build(scene))
		SILK_DEBUG_LOG_A("Silk scene: shared stitch topology construction failed.\n");
	SILK_DEBUG_CPU_END(stitch_timer, "scene.stitch_topology.cpu");
	SILK_DEBUG_CPU_BEGIN(attributes_timer);
	silk_geometry_build_stock_attributes(scene);
	SILK_DEBUG_CPU_END(attributes_timer, "scene.stock_attributes.cpu");
	return silk_scene_is_complete(scene);
}

void silk_scene_destroy(SilkSceneData *scene)
{
	if (scene == NULL)
		return;
	silk_jobs_shutdown();
	silk_skirt_destroy(scene);
	silk_stitch_destroy(scene);
	free(scene->body.vertices);
	free(scene->body.indices);
	free(scene->briefs.vertices);
	free(scene->briefs.indices);
	free(scene->skirt.vertices);
	free(scene->skirt.indices);
	free(scene->particles);
	free(scene->stock_uv);
	free(scene->stock_attributes);
	free(scene->stock_indices);
	free(scene->leg_colliders);
	memset(scene, 0, sizeof(*scene));
}
