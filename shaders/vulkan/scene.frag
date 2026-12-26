#version 450

const float SILK_PI = 3.14159265358979323846;
const float SILK_KNIT_TAU = 6.28318530717958647692;
const vec3 SILK_DIELECTRIC_F0 = vec3(0.04);
/* Gaussian prefilter with sigma = 0.5 screen pixels. */
const float SILK_HOSIERY_FILTER_EXPONENT = 4.9348022;
/* Uncalibrated appearance controls; neither value is derived from 120D. */
const float SILK_HOSIERY_MICRO_HEIGHT_SCALE = 0.00035;
const float SILK_HOSIERY_MICRO_SLOPE_LIMIT = 0.20;

layout(set = 0, binding = 0, std140, column_major) uniform FrameUniform
{
	mat4 view_projection;
	mat4 body_model;
	vec4 light_direction;
	vec4 lighting;
	vec4 camera_forward;
} frame_data;

layout(push_constant, std430) uniform MaterialPushConstants
{
	/* HOSIERY: base_color.a is a preview transmission proxy; opaque: ordinary alpha. */
	vec4 base_color;
	/* HOSIERY parameters.x is a preview coverage proxy; opaque: opacity multiplier. */
	vec4 parameters;
} material_data;

layout(location = 1) in vec3 in_world_normal;
layout(location = 2) in vec3 in_world_wale;
layout(location = 3) in vec2 in_uv;
layout(location = 4) in float in_visual_stretch;
layout(location = 5) in vec3 in_world_position;
layout(location = 0) out vec4 out_color;

vec2 silk_filtered_periodic_moments(float phase, float footprint)
{
	float fundamental_attenuation = exp(
		-SILK_HOSIERY_FILTER_EXPONENT * footprint * footprint);
	float second_harmonic_attenuation = exp(
		-4.0 * SILK_HOSIERY_FILTER_EXPONENT * footprint * footprint);
	float mean = cos(SILK_KNIT_TAU * phase) * fundamental_attenuation;
	float second_moment = 0.5 + 0.5 *
		cos(2.0 * SILK_KNIT_TAU * phase) * second_harmonic_attenuation;
	return vec2(mean, max(second_moment - mean * mean, 0.0));
}

float silk_anisotropic_lambda(
	vec3 direction,
	vec3 normal,
	vec3 wale,
	vec3 course,
	float alpha_wale,
	float alpha_course)
{
	float normal_dot_direction = max(dot(normal, direction), 1.0e-5);
	float wale_dot_direction = dot(wale, direction);
	float course_dot_direction = dot(course, direction);
	float slope_squared =
		(alpha_wale * alpha_wale * wale_dot_direction * wale_dot_direction +
		 alpha_course * alpha_course * course_dot_direction * course_dot_direction) /
		(normal_dot_direction * normal_dot_direction);
	return 0.5 * (sqrt(1.0 + slope_squared) - 1.0);
}

vec3 silk_hosiery_dielectric_lighting(
	vec3 normal,
	vec3 wale,
	vec3 view_direction,
	vec3 light_direction,
	vec3 base_color,
	float knit_mean,
	float course_variance,
	float wale_variance)
{
	vec3 tangent_wale = wale - normal * dot(wale, normal);
	float tangent_length_squared = dot(tangent_wale, tangent_wale);
	if (tangent_length_squared > 1.0e-12)
	{
		tangent_wale *= inversesqrt(tangent_length_squared);
	}
	else
	{
		vec3 fallback_axis = abs(normal.z) < 0.999
			? vec3(0.0, 0.0, 1.0)
			: vec3(0.0, 1.0, 0.0);
		tangent_wale = normalize(cross(fallback_axis, normal));
	}

	vec3 tangent_course = normalize(cross(normal, tangent_wale));
	vec3 effective_base_color = base_color * (1.0 + 0.025 * knit_mean);
	vec3 half_vector_sum = light_direction + view_direction;
	float half_length_squared = dot(half_vector_sum, half_vector_sum);
	float normal_dot_light = max(dot(normal, light_direction), 0.0);
	float normal_dot_view = max(dot(normal, view_direction), 1.0e-5);
	if (normal_dot_light <= 0.0 || half_length_squared <= 1.0e-12)
		return effective_base_color * max(frame_data.lighting.x, 0.0);

	vec3 half_vector = half_vector_sum * inversesqrt(half_length_squared);
	float normal_dot_half = max(dot(normal, half_vector), 0.0);
	float view_dot_half = max(dot(view_direction, half_vector), 0.0);

	/* Provisional appearance inputs; not measured hosiery parameters. */
	float roughness_wale = clamp(
		material_data.parameters.z + 0.08 * wale_variance, 0.045, 1.0);
	float roughness_course = clamp(
		material_data.parameters.w + 0.08 * course_variance, 0.045, 1.0);
	float alpha_wale = roughness_wale * roughness_wale;
	float alpha_course = roughness_course * roughness_course;
	float wale_half = dot(tangent_wale, half_vector);
	float course_half = dot(tangent_course, half_vector);
	float distribution_denominator =
		(wale_half * wale_half) / (alpha_wale * alpha_wale) +
		(course_half * course_half) / (alpha_course * alpha_course) +
		normal_dot_half * normal_dot_half;
	float distribution =
		1.0 / max(SILK_PI * alpha_wale * alpha_course *
			distribution_denominator * distribution_denominator, 1.0e-7);

	float lambda_view = silk_anisotropic_lambda(
		view_direction, normal, tangent_wale, tangent_course,
		alpha_wale, alpha_course);
	float lambda_light = silk_anisotropic_lambda(
		light_direction, normal, tangent_wale, tangent_course,
		alpha_wale, alpha_course);
	float geometry = 1.0 / (1.0 + lambda_view + lambda_light);
	float fresnel_weight = pow(1.0 - view_dot_half, 5.0);
	vec3 fresnel = SILK_DIELECTRIC_F0 +
		(1.0 - SILK_DIELECTRIC_F0) * fresnel_weight;
	vec3 specular = distribution * geometry * fresnel /
		max(4.0 * normal_dot_light * normal_dot_view, 1.0e-5);
	vec3 diffuse = effective_base_color * (vec3(1.0) - fresnel) / SILK_PI;
	float ambient_intensity = max(frame_data.lighting.x, 0.0);
	float diffuse_intensity = max(frame_data.lighting.y, 0.0);
	return effective_base_color * ambient_intensity +
		(diffuse + specular) * (normal_dot_light * diffuse_intensity);
}

void main()
{
	vec3 normal = normalize(in_world_normal);
	bool hosiery_material = material_data.parameters.y > 0.5;

	vec3 light_direction = normalize(-frame_data.light_direction.xyz);
	vec3 lit_color;
	if (hosiery_material)
	{
		/* UV cycles are provisional visual priors from the legacy knit chart. */
		float course_phase = in_uv.y * 660.0 +
			0.24 * cos(SILK_KNIT_TAU * in_uv.x * 242.0);
		float wale_phase = in_uv.x * 189.0 +
			0.13 * cos(SILK_KNIT_TAU * in_uv.y * 82.0);

		/*
		 * Estimate the local phase gradient through the UV chart. Add a
		 * half-pixel curvature allowance for each cross-axis cosine, then
		 * cap each component by its global base-plus-modulation amplitude bound.
		 * This avoids both derivative-cancellation under-filtering and the
		 * excessive L1 sum of screen-x and screen-y components.
		 */
		vec2 uv_dx = dFdx(in_uv);
		vec2 uv_dy = dFdy(in_uv);
		float course_modulation_frequency =
			0.24 * SILK_KNIT_TAU * 242.0;
		float wale_modulation_frequency =
			0.13 * SILK_KNIT_TAU * 82.0;
		float course_phase_slope = -course_modulation_frequency *
			sin(SILK_KNIT_TAU * in_uv.x * 242.0);
		float wale_phase_slope = -wale_modulation_frequency *
			sin(SILK_KNIT_TAU * in_uv.y * 82.0);
		vec2 course_base_gradient = 660.0 * vec2(uv_dx.y, uv_dy.y);
		vec2 wale_base_gradient = 189.0 * vec2(uv_dx.x, uv_dy.x);
		vec2 course_phase_gradient = course_base_gradient +
			course_phase_slope * vec2(uv_dx.x, uv_dy.x);
		vec2 wale_phase_gradient = wale_base_gradient +
			wale_phase_slope * vec2(uv_dx.y, uv_dy.y);
		vec2 course_uv_gradient = abs(vec2(uv_dx.x, uv_dy.x));
		vec2 wale_uv_gradient = abs(vec2(uv_dx.y, uv_dy.y));
		float course_modulation_curvature =
			course_modulation_frequency * (SILK_KNIT_TAU * 242.0);
		float wale_modulation_curvature =
			wale_modulation_frequency * (SILK_KNIT_TAU * 82.0);
		vec2 course_curvature_allowance = 0.5 *
			course_modulation_curvature * course_uv_gradient *
			vec2(course_uv_gradient.x + course_uv_gradient.y);
		vec2 wale_curvature_allowance = 0.5 *
			wale_modulation_curvature * wale_uv_gradient *
			vec2(wale_uv_gradient.x + wale_uv_gradient.y);
		vec2 course_component_bound = min(
			abs(course_phase_gradient) + course_curvature_allowance,
			abs(course_base_gradient) + course_modulation_frequency * course_uv_gradient);
		vec2 wale_component_bound = min(
			abs(wale_phase_gradient) + wale_curvature_allowance,
			abs(wale_base_gradient) + wale_modulation_frequency * wale_uv_gradient);
		float course_footprint = length(course_component_bound);
		float wale_footprint = length(wale_component_bound);
		vec2 course_moments = silk_filtered_periodic_moments(
			course_phase, course_footprint);
		vec2 wale_moments = silk_filtered_periodic_moments(
			wale_phase, wale_footprint);
		/* This legacy-derived scalar is a visual cue, not physical strain. */
		float visual_stretch = clamp(in_visual_stretch, 0.0, 5.0);
		float stretch_wale_weight =
			0.55 * smoothstep(0.65, 1.8, visual_stretch);
		float course_wale_mean = 0.53 * course_moments.x + 0.47 * wale_moments.x;
		float knit_mean = mix(
			course_wale_mean,
			wale_moments.x,
			stretch_wale_weight);

		/*
		 * Differentiate the filtered periodic signal analytically. Footprint
		 * attenuation is held constant over this derivative quad; avoid second
		 * derivatives of fwidth() output.
		 */
		float course_filter = exp(
			-SILK_HOSIERY_FILTER_EXPONENT * course_footprint * course_footprint);
		float wale_filter = exp(
			-SILK_HOSIERY_FILTER_EXPONENT * wale_footprint * wale_footprint);
		vec2 course_mean_gradient =
			-SILK_KNIT_TAU * sin(SILK_KNIT_TAU * course_phase) *
			course_filter * course_phase_gradient;
		vec2 wale_mean_gradient =
			-SILK_KNIT_TAU * sin(SILK_KNIT_TAU * wale_phase) *
			wale_filter * wale_phase_gradient;
		vec2 course_wale_gradient =
			0.53 * course_mean_gradient + 0.47 * wale_mean_gradient;
		vec2 stretch_gradient = vec2(
			dFdx(stretch_wale_weight), dFdy(stretch_wale_weight));
		vec2 knit_mean_gradient = mix(
			course_wale_gradient, wale_mean_gradient, stretch_wale_weight) +
			(wale_moments.x - course_wale_mean) * stretch_gradient;

		vec3 shading_normal = normal;
		vec3 position_dx = dFdx(in_world_position);
		vec3 position_dy = dFdy(in_world_position);

		/*
		 * Recover the current tangent for increasing UV.y (the wale direction).
		 * With P_x = P_u*u_x + P_v*v_x and P_y = P_u*u_y + P_v*v_y,
		 * u_x*P_y - u_y*P_x = det(dUV/dscreen) * P_v.
		 * Use the rest-space direction only when this local UV Jacobian is
		 * degenerate or numerically invalid.
		 */
		vec3 anisotropy_wale = in_world_wale;
		vec3 deformed_wale = uv_dx.x * position_dy - uv_dy.x * position_dx;
		float uv_determinant = uv_dx.x * uv_dy.y - uv_dy.x * uv_dx.y;
		if (abs(uv_determinant) > 1.0e-15 &&
			!isnan(uv_determinant) && !isinf(uv_determinant))
		{
			deformed_wale *= sign(uv_determinant);
			deformed_wale -= normal * dot(deformed_wale, normal);
			float deformed_wale_length_squared = dot(deformed_wale, deformed_wale);
			if (deformed_wale_length_squared > 1.0e-20 &&
				!isnan(deformed_wale_length_squared) &&
				!isinf(deformed_wale_length_squared))
			{
				anisotropy_wale =
					deformed_wale * inversesqrt(deformed_wale_length_squared);
			}
		}

		vec3 across = cross(position_dy, normal);
		vec3 along = cross(normal, position_dx);
		float area = dot(position_dx, across);
		if (abs(area) > 1.0e-10 && !isnan(area) && !isinf(area))
		{
			vec3 micro_slope =
				(across * knit_mean_gradient.x + along * knit_mean_gradient.y) *
				sign(area) / max(abs(area), 1.0e-10);
			float micro_slope_length = length(micro_slope);
			if (!isnan(micro_slope_length) && !isinf(micro_slope_length))
			{
				micro_slope *= SILK_HOSIERY_MICRO_HEIGHT_SCALE;
				micro_slope_length *= SILK_HOSIERY_MICRO_HEIGHT_SCALE;
				if (micro_slope_length > SILK_HOSIERY_MICRO_SLOPE_LIMIT)
				{
					micro_slope *=
						SILK_HOSIERY_MICRO_SLOPE_LIMIT / micro_slope_length;
				}
				shading_normal = normalize(normal - micro_slope);
			}
		}
		/* Face-forward the complete perturbed normal, not only its base normal. */
		if (!gl_FrontFacing)
		{
			shading_normal = -shading_normal;
		}

		vec3 view_direction = normalize(-frame_data.camera_forward.xyz);
		lit_color = silk_hosiery_dielectric_lighting(
			shading_normal,
			anisotropy_wale,
			view_direction,
			light_direction,
			material_data.base_color.rgb,
			knit_mean,
			course_moments.y,
			wale_moments.y);
	}
	else
	{
		float diffuse = max(dot(normal, light_direction), 0.0);
		float ambient_intensity = max(frame_data.lighting.x, 0.0);
		float diffuse_intensity = max(frame_data.lighting.y, 0.0);
		lit_color = material_data.base_color.rgb *
			(ambient_intensity + diffuse_intensity * diffuse);
	}

	float output_alpha;
	if (hosiery_material)
	{
		float preview_coverage_proxy = clamp(material_data.parameters.x, 0.0, 1.0);
		float yarn_transmission_preview_proxy = clamp(material_data.base_color.a, 0.0, 1.0);
		output_alpha = preview_coverage_proxy * (1.0 - yarn_transmission_preview_proxy);
	}
	else
	{
		float opacity = clamp(material_data.parameters.x, 0.0, 1.0);
		output_alpha = clamp(material_data.base_color.a, 0.0, 1.0) * opacity;
	}
	out_color = vec4(lit_color, output_alpha);
}
