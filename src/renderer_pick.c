#include "renderer_pick.h"

#include <float.h>
#include <math.h>

static double silk_renderer_pick_dot3(
	double ax,
	double ay,
	double az,
	double bx,
	double by,
	double bz)
{
	return ax * bx + ay * by + az * bz;
}

static int silk_renderer_pick_finite_vec3(SilkVec3 value)
{
	return isfinite(value.x) && isfinite(value.y) && isfinite(value.z);
}

int silk_renderer_build_pointer_ray(
	const SilkCamera *camera,
	float pointer_x_pixels,
	float pointer_y_pixels,
	float viewport_width_pixels,
	float viewport_height_pixels,
	SilkRendererRay *ray)
{
	double right_length_squared;
	double up_length_squared;
	double forward_length_squared;
	double right_up;
	double right_forward;
	double up_forward;
	double view_height;
	double offset_x;
	double offset_y;
	double eye_x;
	double eye_y;
	double eye_z;

	if (camera == NULL || ray == NULL ||
		!isfinite(pointer_x_pixels) || !isfinite(pointer_y_pixels) ||
		!isfinite(viewport_width_pixels) || !isfinite(viewport_height_pixels) ||
		viewport_width_pixels <= 0.0f || viewport_height_pixels <= 0.0f ||
		!silk_renderer_pick_finite_vec3(camera->focus) ||
		!silk_renderer_pick_finite_vec3(camera->right) ||
		!silk_renderer_pick_finite_vec3(camera->up) ||
		!silk_renderer_pick_finite_vec3(camera->forward) ||
		!isfinite(camera->distance) ||
		!isfinite(camera->overview_height) ||
		!isfinite(camera->zoom_factor) ||
		camera->distance <= 0.0f ||
		camera->overview_height <= 0.0f ||
		camera->zoom_factor < SILK_CAMERA_MIN_ZOOM_FACTOR ||
		camera->zoom_factor > SILK_CAMERA_MAX_ZOOM_FACTOR)
		return 0;

	right_length_squared = silk_renderer_pick_dot3(
		camera->right.x, camera->right.y, camera->right.z,
		camera->right.x, camera->right.y, camera->right.z);
	up_length_squared = silk_renderer_pick_dot3(
		camera->up.x, camera->up.y, camera->up.z,
		camera->up.x, camera->up.y, camera->up.z);
	forward_length_squared = silk_renderer_pick_dot3(
		camera->forward.x, camera->forward.y, camera->forward.z,
		camera->forward.x, camera->forward.y, camera->forward.z);
	right_up = silk_renderer_pick_dot3(
		camera->right.x, camera->right.y, camera->right.z,
		camera->up.x, camera->up.y, camera->up.z);
	right_forward = silk_renderer_pick_dot3(
		camera->right.x, camera->right.y, camera->right.z,
		camera->forward.x, camera->forward.y, camera->forward.z);
	up_forward = silk_renderer_pick_dot3(
		camera->up.x, camera->up.y, camera->up.z,
		camera->forward.x, camera->forward.y, camera->forward.z);

	if (!isfinite(right_length_squared) ||
		!isfinite(up_length_squared) ||
		!isfinite(forward_length_squared) ||
		!isfinite(right_up) ||
		!isfinite(right_forward) ||
		!isfinite(up_forward) ||
		fabs(right_length_squared - 1.0) > 0.002 ||
		fabs(up_length_squared - 1.0) > 0.002 ||
		fabs(forward_length_squared - 1.0) > 0.002 ||
		fabs(right_up) > 0.002 ||
		fabs(right_forward) > 0.002 ||
		fabs(up_forward) > 0.002)
		return 0;

	view_height = (double)camera->overview_height / (double)camera->zoom_factor;
	offset_x =
		((double)pointer_x_pixels - (double)viewport_width_pixels * 0.5) *
		view_height / (double)viewport_height_pixels;
	offset_y =
		((double)viewport_height_pixels * 0.5 - (double)pointer_y_pixels) *
		view_height / (double)viewport_height_pixels;

	eye_x = (double)camera->focus.x - (double)camera->forward.x * camera->distance;
	eye_y = (double)camera->focus.y - (double)camera->forward.y * camera->distance;
	eye_z = (double)camera->focus.z - (double)camera->forward.z * camera->distance;

	ray->origin[0] = eye_x +
		(double)camera->right.x * offset_x + (double)camera->up.x * offset_y;
	ray->origin[1] = eye_y +
		(double)camera->right.y * offset_x + (double)camera->up.y * offset_y;
	ray->origin[2] = eye_z +
		(double)camera->right.z * offset_x + (double)camera->up.z * offset_y;
	ray->direction[0] = camera->forward.x;
	ray->direction[1] = camera->forward.y;
	ray->direction[2] = camera->forward.z;

	return isfinite(view_height) && view_height > 0.0 &&
		isfinite(ray->origin[0]) && isfinite(ray->origin[1]) && isfinite(ray->origin[2]);
}


static int silk_renderer_pick_transform_ray_to_local(
	const SilkBodyTransform *body_transform,
	const SilkRendererRay *world_ray,
	SilkRendererRay *local_ray)
{
	const double angle;
	double cosine;
	double sine;
	double offset_x;
	SilkRendererRay candidate;

	if (body_transform == NULL || world_ray == NULL || local_ray == NULL ||
		!isfinite((double)body_transform->rotation_z_radians) ||
		!isfinite((double)body_transform->translation_x))
		return 0;

	angle = (double)body_transform->rotation_z_radians;
	cosine = cos(angle);
	sine = sin(angle);
	if (!isfinite(cosine) || !isfinite(sine))
		return 0;

	offset_x = world_ray->origin[0] - (double)body_transform->translation_x;
	candidate.origin[0] = cosine * offset_x + sine * world_ray->origin[1];
	candidate.origin[1] = -sine * offset_x + cosine * world_ray->origin[1];
	candidate.origin[2] = world_ray->origin[2];
	candidate.direction[0] =
		cosine * world_ray->direction[0] + sine * world_ray->direction[1];
	candidate.direction[1] =
		-sine * world_ray->direction[0] + cosine * world_ray->direction[1];
	candidate.direction[2] = world_ray->direction[2];

	if (!isfinite(candidate.origin[0]) ||
		!isfinite(candidate.origin[1]) ||
		!isfinite(candidate.origin[2]) ||
		!isfinite(candidate.direction[0]) ||
		!isfinite(candidate.direction[1]) ||
		!isfinite(candidate.direction[2]))
		return 0;

	*local_ray = candidate;
	return 1;
}


int silk_renderer_intersect_ray_plane(
	const SilkRendererRay *ray,
	SilkVec3 plane_point_world,
	SilkVec3 plane_normal_world,
	SilkVec3 *result_world)
{
	double direction_length_squared;
	double normal_length_squared;
	double denominator;
	double numerator;
	double distance;
	double x;
	double y;
	double z;

	if (ray == NULL || result_world == NULL ||
		!silk_renderer_pick_finite_vec3(plane_point_world) ||
		!silk_renderer_pick_finite_vec3(plane_normal_world) ||
		!isfinite(ray->origin[0]) || !isfinite(ray->origin[1]) || !isfinite(ray->origin[2]) ||
		!isfinite(ray->direction[0]) || !isfinite(ray->direction[1]) || !isfinite(ray->direction[2]))
		return 0;

	direction_length_squared = silk_renderer_pick_dot3(
		ray->direction[0], ray->direction[1], ray->direction[2],
		ray->direction[0], ray->direction[1], ray->direction[2]);
	normal_length_squared = silk_renderer_pick_dot3(
		plane_normal_world.x, plane_normal_world.y, plane_normal_world.z,
		plane_normal_world.x, plane_normal_world.y, plane_normal_world.z);
	if (!isfinite(direction_length_squared) || !isfinite(normal_length_squared) ||
		direction_length_squared <= 1.0e-20 || normal_length_squared <= 1.0e-20)
		return 0;

	denominator = silk_renderer_pick_dot3(
		ray->direction[0], ray->direction[1], ray->direction[2],
		plane_normal_world.x, plane_normal_world.y, plane_normal_world.z);
	if (!isfinite(denominator) ||
		fabs(denominator) <= 1.0e-12 * sqrt(direction_length_squared * normal_length_squared))
		return 0;

	numerator = silk_renderer_pick_dot3(
		(double)plane_point_world.x - ray->origin[0],
		(double)plane_point_world.y - ray->origin[1],
		(double)plane_point_world.z - ray->origin[2],
		plane_normal_world.x, plane_normal_world.y, plane_normal_world.z);
	distance = numerator / denominator;
	if (!isfinite(distance) || distance < 0.0)
		return 0;

	x = ray->origin[0] + distance * ray->direction[0];
	y = ray->origin[1] + distance * ray->direction[1];
	z = ray->origin[2] + distance * ray->direction[2];
	if (!isfinite(x) || !isfinite(y) || !isfinite(z) ||
		fabs(x) > FLT_MAX || fabs(y) > FLT_MAX || fabs(z) > FLT_MAX)
		return 0;

	*result_world = (SilkVec3){(float)x, (float)y, (float)z};
	return 1;
}

/*
 * Returns one for valid mesh data, zero for malformed data. A miss is a
 * successful scan and leaves the current best result untouched.
 */
static int silk_renderer_pick_mesh(
	const SilkRendererRay *ray,
	const SilkVec3 *positions,
	const SilkVec3 *normals,
	const float *uvs,
	const uint32_t *indices,
	size_t vertex_count,
	size_t index_count,
	SilkRendererPickDisposition disposition,
	SilkRendererPickSurface surface,
	SilkRendererPick *best,
	double *best_distance)
{
	size_t index_offset;

	if (ray == NULL || best == NULL || best_distance == NULL)
		return 0;

	if (vertex_count == 0u && index_count == 0u)
		return positions == NULL && normals == NULL && uvs == NULL && indices == NULL;

	if (positions == NULL || normals == NULL || uvs == NULL || indices == NULL ||
		vertex_count < 3u || index_count < 3u || index_count % 3u != 0u ||
		vertex_count > UINT32_MAX || index_count > UINT32_MAX)
		return 0;

	for (index_offset = 0u; index_offset < index_count; index_offset += 3u)
	{
		uint32_t index_a = indices[index_offset];
		uint32_t index_b = indices[index_offset + 1u];
		uint32_t index_c = indices[index_offset + 2u];
		SilkVec3 a;
		SilkVec3 b;
		SilkVec3 c;
		double edge1_x;
		double edge1_y;
		double edge1_z;
		double edge2_x;
		double edge2_y;
		double edge2_z;
		double p_x;
		double p_y;
		double p_z;
		double determinant;
		double inverse_determinant;
		double tvec_x;
		double tvec_y;
		double tvec_z;
		double u;
		double q_x;
		double q_y;
		double q_z;
		double v;
		double distance;
		double weight_a;
		double weight_b;
		double weight_c;
		double weight_sum;
		double interpolated_normal_x;
		double interpolated_normal_y;
		double interpolated_normal_z;
		double normal_length;
		double interpolated_u;
		double interpolated_v;
		double position_x;
		double position_y;
		double position_z;
		int is_closer;
		int is_tie;
		int prefer_blocker;

		if ((size_t)index_a >= vertex_count ||
			(size_t)index_b >= vertex_count ||
			(size_t)index_c >= vertex_count)
			return 0;

		a = positions[index_a];
		b = positions[index_b];
		c = positions[index_c];
		if (!silk_renderer_pick_finite_vec3(a) ||
			!silk_renderer_pick_finite_vec3(b) ||
			!silk_renderer_pick_finite_vec3(c))
			return 0;

		edge1_x = (double)b.x - (double)a.x;
		edge1_y = (double)b.y - (double)a.y;
		edge1_z = (double)b.z - (double)a.z;
		edge2_x = (double)c.x - (double)a.x;
		edge2_y = (double)c.y - (double)a.y;
		edge2_z = (double)c.z - (double)a.z;

		p_x = ray->direction[1] * edge2_z - ray->direction[2] * edge2_y;
		p_y = ray->direction[2] * edge2_x - ray->direction[0] * edge2_z;
		p_z = ray->direction[0] * edge2_y - ray->direction[1] * edge2_x;
		determinant = silk_renderer_pick_dot3(
			edge1_x, edge1_y, edge1_z, p_x, p_y, p_z);
		if (!isfinite(determinant) || fabs(determinant) <= 1.0e-12)
			continue;

		inverse_determinant = 1.0 / determinant;
		tvec_x = ray->origin[0] - (double)a.x;
		tvec_y = ray->origin[1] - (double)a.y;
		tvec_z = ray->origin[2] - (double)a.z;
		u = silk_renderer_pick_dot3(tvec_x, tvec_y, tvec_z, p_x, p_y, p_z) *
			inverse_determinant;
		if (!isfinite(u) || u < -1.0e-9 || u > 1.0 + 1.0e-9)
			continue;

		q_x = tvec_y * edge1_z - tvec_z * edge1_y;
		q_y = tvec_z * edge1_x - tvec_x * edge1_z;
		q_z = tvec_x * edge1_y - tvec_y * edge1_x;
		v = silk_renderer_pick_dot3(
			ray->direction[0], ray->direction[1], ray->direction[2],
			q_x, q_y, q_z) * inverse_determinant;
		if (!isfinite(v) || v < -1.0e-9 || u + v > 1.0 + 1.0e-9)
			continue;

		distance = silk_renderer_pick_dot3(
			edge2_x, edge2_y, edge2_z, q_x, q_y, q_z) * inverse_determinant;
		if (!isfinite(distance) ||
			distance <= (double)SILK_CAMERA_RENDER_NEAR_PLANE ||
			distance >= (double)SILK_CAMERA_RENDER_FAR_PLANE)
			continue;

		is_closer = best->disposition == SILK_RENDERER_PICK_DISPOSITION_NONE ||
			distance < *best_distance - 1.0e-7;
		is_tie = best->disposition != SILK_RENDERER_PICK_DISPOSITION_NONE &&
			fabs(distance - *best_distance) <= 1.0e-7;
		prefer_blocker = is_tie &&
			best->disposition == SILK_RENDERER_PICK_DISPOSITION_STOCKING &&
			disposition == SILK_RENDERER_PICK_DISPOSITION_BLOCKED;
		if (!is_closer && !prefer_blocker)
			continue;

		weight_a = 1.0 - u - v;
		weight_b = u;
		weight_c = v;
		if (weight_a < 0.0)
			weight_a = 0.0;
		if (weight_b < 0.0)
			weight_b = 0.0;
		if (weight_c < 0.0)
			weight_c = 0.0;
		weight_sum = weight_a + weight_b + weight_c;
		if (!isfinite(weight_sum) || weight_sum <= 0.0)
			return 0;
		weight_a /= weight_sum;
		weight_b /= weight_sum;
		weight_c /= weight_sum;

		if (!silk_renderer_pick_finite_vec3(normals[index_a]) ||
			!silk_renderer_pick_finite_vec3(normals[index_b]) ||
			!silk_renderer_pick_finite_vec3(normals[index_c]) ||
			!isfinite(uvs[(size_t)index_a * 2u]) ||
			!isfinite(uvs[(size_t)index_a * 2u + 1u]) ||
			!isfinite(uvs[(size_t)index_b * 2u]) ||
			!isfinite(uvs[(size_t)index_b * 2u + 1u]) ||
			!isfinite(uvs[(size_t)index_c * 2u]) ||
			!isfinite(uvs[(size_t)index_c * 2u + 1u]))
			return 0;

		interpolated_normal_x =
			weight_a * normals[index_a].x +
			weight_b * normals[index_b].x +
			weight_c * normals[index_c].x;
		interpolated_normal_y =
			weight_a * normals[index_a].y +
			weight_b * normals[index_b].y +
			weight_c * normals[index_c].y;
		interpolated_normal_z =
			weight_a * normals[index_a].z +
			weight_b * normals[index_b].z +
			weight_c * normals[index_c].z;
		normal_length = sqrt(silk_renderer_pick_dot3(
			interpolated_normal_x,
			interpolated_normal_y,
			interpolated_normal_z,
			interpolated_normal_x,
			interpolated_normal_y,
			interpolated_normal_z));
		if (!isfinite(normal_length))
			return 0;
		if (normal_length <= 1.0e-20)
		{
			/*
			 * Some valid rest-chart vertices intentionally carry zero normals.
			 * A hit triangle still has a geometric normal because the ray is
			 * non-parallel; use that face normal as the fallback.
			 */
			interpolated_normal_x = edge1_y * edge2_z - edge1_z * edge2_y;
			interpolated_normal_y = edge1_z * edge2_x - edge1_x * edge2_z;
			interpolated_normal_z = edge1_x * edge2_y - edge1_y * edge2_x;
			normal_length = sqrt(silk_renderer_pick_dot3(
				interpolated_normal_x,
				interpolated_normal_y,
				interpolated_normal_z,
				interpolated_normal_x,
				interpolated_normal_y,
				interpolated_normal_z));
			if (!isfinite(normal_length) || normal_length <= 1.0e-20)
				return 0;
		}

		interpolated_u =
			weight_a * uvs[(size_t)index_a * 2u] +
			weight_b * uvs[(size_t)index_b * 2u] +
			weight_c * uvs[(size_t)index_c * 2u];
		interpolated_v =
			weight_a * uvs[(size_t)index_a * 2u + 1u] +
			weight_b * uvs[(size_t)index_b * 2u + 1u] +
			weight_c * uvs[(size_t)index_c * 2u + 1u];
		position_x =
			weight_a * a.x + weight_b * b.x + weight_c * c.x;
		position_y =
			weight_a * a.y + weight_b * b.y + weight_c * c.y;
		position_z =
			weight_a * a.z + weight_b * b.z + weight_c * c.z;

		if (!isfinite(interpolated_u) || !isfinite(interpolated_v) ||
			!isfinite(position_x) || !isfinite(position_y) || !isfinite(position_z) ||
			fabs(interpolated_u) > FLT_MAX || fabs(interpolated_v) > FLT_MAX ||
			fabs(position_x) > FLT_MAX || fabs(position_y) > FLT_MAX ||
			fabs(position_z) > FLT_MAX || distance > FLT_MAX)
			return 0;

		best->disposition = disposition;
		best->surface = surface;
		best->triangle_index = index_offset / 3u;
		best->vertex_indices[0] = index_a;
		best->vertex_indices[1] = index_b;
		best->vertex_indices[2] = index_c;
		best->barycentric[0] = (float)weight_a;
		best->barycentric[1] = (float)weight_b;
		best->barycentric[2] = (float)weight_c;
		best->uv[0] = (float)interpolated_u;
		best->uv[1] = (float)interpolated_v;
		best->position = (SilkVec3){
			(float)position_x, (float)position_y, (float)position_z};
		best->normal = (SilkVec3){
			(float)(interpolated_normal_x / normal_length),
			(float)(interpolated_normal_y / normal_length),
			(float)(interpolated_normal_z / normal_length)};
		best->ray_distance = (float)distance;
		*best_distance = distance;
	}

	return 1;
}

static int silk_renderer_pick_geometry_mesh(
	const SilkRendererRay *ray,
	const SilkGeometryMesh *mesh,
	SilkRendererPickDisposition disposition,
	SilkRendererPickSurface surface,
	SilkRendererPick *best,
	double *best_distance)
{
	if (mesh == NULL)
		return 0;

	return silk_renderer_pick_mesh(
		ray,
		mesh->positions,
		mesh->normals,
		mesh->uvs,
		mesh->indices,
		mesh->vertex_count,
		mesh->index_count,
		disposition,
		surface,
		best,
		best_distance);
}

static int silk_renderer_pick_stocking_mesh(
	const SilkRendererRay *ray,
	const SilkStockingMesh *mesh,
	SilkRendererPickSurface surface,
	SilkRendererPick *best,
	double *best_distance)
{
	if (mesh == NULL)
		return 0;

	return silk_renderer_pick_mesh(
		ray,
		mesh->positions,
		mesh->normals,
		mesh->uvs,
		mesh->indices,
		mesh->vertex_count,
		mesh->index_count,
		SILK_RENDERER_PICK_DISPOSITION_STOCKING,
		surface,
		best,
		best_distance);
}

int silk_renderer_pick_surface(
	const SilkSceneGeometry *scene,
	const SilkCamera *camera,
	const SilkBodyTransform *body_transform,
	float pointer_x_pixels,
	float pointer_y_pixels,
	float viewport_width_pixels,
	float viewport_height_pixels,
	SilkRendererPick *result)
{
	SilkRendererRay world_ray;
	SilkRendererRay ray;
	SilkRendererPick candidate = {0};
	const SilkGeometryMesh *skirt_outer;
	const SilkGeometryMesh *skirt_hem;
	double best_distance = (double)SILK_CAMERA_RENDER_FAR_PLANE;

	if (scene == NULL || !scene->initialized || result == NULL ||
		!isfinite(pointer_x_pixels) ||
		!isfinite(pointer_y_pixels) ||
		!isfinite(viewport_width_pixels) ||
		!isfinite(viewport_height_pixels) ||
		viewport_width_pixels <= 0.0f ||
		viewport_height_pixels <= 0.0f ||
		pointer_x_pixels < 0.0f ||
		pointer_y_pixels < 0.0f ||
		pointer_x_pixels >= viewport_width_pixels ||
		pointer_y_pixels >= viewport_height_pixels ||
		!silk_renderer_build_pointer_ray(
			camera,
			pointer_x_pixels,
			pointer_y_pixels,
			viewport_width_pixels,
			viewport_height_pixels,
			&world_ray) ||
		!silk_renderer_pick_transform_ray_to_local(body_transform, &world_ray, &ray))
		return 0;

	candidate.disposition = SILK_RENDERER_PICK_DISPOSITION_NONE;
	candidate.surface = SILK_RENDERER_PICK_SURFACE_NONE;

	/* Hit-test the same current CPU buffers that back the dynamic skirt VBs. */
	if (scene->skirt_simulation.initialized == 1)
	{
		skirt_outer = &scene->skirt_simulation.render_mesh;
		skirt_hem = &scene->skirt_simulation.hem_facing_mesh;
	}
	else
	{
		skirt_outer = &scene->skirt_rest_geometry.render_mesh;
		skirt_hem = &scene->skirt_rest_geometry.hem_facing_mesh;
	}

	if (!silk_renderer_pick_geometry_mesh(
			&ray, &scene->torso.yoke,
			SILK_RENDERER_PICK_DISPOSITION_BLOCKED,
			SILK_RENDERER_PICK_SURFACE_TORSO_YOKE, &candidate, &best_distance) ||
		!silk_renderer_pick_geometry_mesh(
			&ray, &scene->torso.abdomen,
			SILK_RENDERER_PICK_DISPOSITION_BLOCKED,
			SILK_RENDERER_PICK_SURFACE_TORSO_ABDOMEN, &candidate, &best_distance) ||
		!silk_renderer_pick_geometry_mesh(
			&ray, &scene->leg_skin[0],
			SILK_RENDERER_PICK_DISPOSITION_BLOCKED,
			SILK_RENDERER_PICK_SURFACE_LEG_SKIN_LEFT, &candidate, &best_distance) ||
		!silk_renderer_pick_geometry_mesh(
			&ray, &scene->leg_skin[1],
			SILK_RENDERER_PICK_DISPOSITION_BLOCKED,
			SILK_RENDERER_PICK_SURFACE_LEG_SKIN_RIGHT, &candidate, &best_distance) ||
		!silk_renderer_pick_geometry_mesh(
			&ray, &scene->pelvic_saddle,
			SILK_RENDERER_PICK_DISPOSITION_BLOCKED,
			SILK_RENDERER_PICK_SURFACE_PELVIC_SADDLE, &candidate, &best_distance) ||
		!silk_renderer_pick_geometry_mesh(
			&ray, &scene->briefs,
			SILK_RENDERER_PICK_DISPOSITION_BLOCKED,
			SILK_RENDERER_PICK_SURFACE_BRIEFS, &candidate, &best_distance) ||
		!silk_renderer_pick_stocking_mesh(
			&ray, &scene->stockings[0],
			SILK_RENDERER_PICK_SURFACE_STOCKING_LEFT, &candidate, &best_distance) ||
		!silk_renderer_pick_stocking_mesh(
			&ray, &scene->stockings[1],
			SILK_RENDERER_PICK_SURFACE_STOCKING_RIGHT, &candidate, &best_distance) ||
		!silk_renderer_pick_geometry_mesh(
			&ray, skirt_outer,
			SILK_RENDERER_PICK_DISPOSITION_BLOCKED,
			SILK_RENDERER_PICK_SURFACE_SKIRT, &candidate, &best_distance) ||
		!silk_renderer_pick_geometry_mesh(
			&ray, &scene->skirt_rest_geometry.waistband_mesh,
			SILK_RENDERER_PICK_DISPOSITION_BLOCKED,
			SILK_RENDERER_PICK_SURFACE_WAISTBAND, &candidate, &best_distance) ||
		!silk_renderer_pick_geometry_mesh(
			&ray, skirt_hem,
			SILK_RENDERER_PICK_DISPOSITION_BLOCKED,
			SILK_RENDERER_PICK_SURFACE_HEM_FACING, &candidate, &best_distance))
		return 0;

	*result = candidate;
	return 1;
}


SilkRendererPickRegion silk_renderer_pick_classify_region(const SilkRendererPick *pick)
{
	if (pick == NULL)
		return SILK_RENDERER_PICK_REGION_INVALID;

	switch (pick->disposition)
	{
		case SILK_RENDERER_PICK_DISPOSITION_NONE:
			return pick->surface == SILK_RENDERER_PICK_SURFACE_NONE
				? SILK_RENDERER_PICK_REGION_BACKGROUND
				: SILK_RENDERER_PICK_REGION_INVALID;

		case SILK_RENDERER_PICK_DISPOSITION_STOCKING:
			if (pick->surface == SILK_RENDERER_PICK_SURFACE_STOCKING_LEFT ||
				pick->surface == SILK_RENDERER_PICK_SURFACE_STOCKING_RIGHT)
				return SILK_RENDERER_PICK_REGION_STOCKING;
			return SILK_RENDERER_PICK_REGION_INVALID;

		case SILK_RENDERER_PICK_DISPOSITION_BLOCKED:
			switch (pick->surface)
			{
				case SILK_RENDERER_PICK_SURFACE_SKIRT:
				case SILK_RENDERER_PICK_SURFACE_WAISTBAND:
				case SILK_RENDERER_PICK_SURFACE_HEM_FACING:
					return SILK_RENDERER_PICK_REGION_SKIRT;

				case SILK_RENDERER_PICK_SURFACE_TORSO_YOKE:
				case SILK_RENDERER_PICK_SURFACE_TORSO_ABDOMEN:
				case SILK_RENDERER_PICK_SURFACE_LEG_SKIN_LEFT:
				case SILK_RENDERER_PICK_SURFACE_LEG_SKIN_RIGHT:
				case SILK_RENDERER_PICK_SURFACE_PELVIC_SADDLE:
				case SILK_RENDERER_PICK_SURFACE_BRIEFS:
					return SILK_RENDERER_PICK_REGION_OTHER;

				default:
					return SILK_RENDERER_PICK_REGION_INVALID;
			}

		default:
			return SILK_RENDERER_PICK_REGION_INVALID;
	}
}
