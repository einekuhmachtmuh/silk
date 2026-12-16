cbuffer SilkCameraCB : register(b0)
{
	row_major float4x4 mvp;
	row_major float4x4 world;
	float4 camera;
};

cbuffer SilkClothCB : register(b1)
{
	float cloth_dt;
	float cloth_time;
	float cloth_wind_strength;
	float cloth_drag_strength;
	uint cloth_particle_count;
	uint cloth_grid_u;
	uint cloth_grid_v;
	uint cloth_grid_stride;
	uint cloth_drag_enabled;
	uint cloth_drag_index;
	float cloth_drag_x;
	float cloth_drag_y;
	float cloth_drag_z;
	float cloth_stiffness;
	float cloth_pad0;
	float cloth_pad1;
	float cloth_drag_origin_x;
	float cloth_drag_origin_y;
	float cloth_drag_origin_z;
	float cloth_pad2;
	float cloth_drag_u;
	float cloth_drag_v;
	float cloth_drag_radius;
	uint cloth_face_correction_pass;
	uint cloth_stitch_patch_enabled;
	uint cloth_patch_first_row;
	uint cloth_patch_row_count;
	int cloth_patch_first_column;
	uint cloth_patch_column_count;
	uint cloth_patch_weight_cache_valid;
	uint cloth_patch_pad0;
	uint cloth_patch_pad1;
};

struct SilkParticle
{
	float4 position;
	float4 velocity;
	float4 rest;
};
struct SilkStitchNode
{
	uint representative;
	uint adjacent_offset;
	uint adjacent_count;
	uint face_offset;
	uint face_count;
	uint copy_count;
	float weight;
	float load_weight;
};
struct SilkStitchFace
{
	uint a;
	uint b;
	uint c;
};
struct SilkStockAttribute
{
	float3 rest_wale;
	float3 rise_weave;
};
StructuredBuffer<SilkParticle> source_particles : register(t0);
StructuredBuffer<uint> stitch_particle_nodes : register(t1);
StructuredBuffer<SilkStitchNode> stitch_nodes : register(t2);
StructuredBuffer<SilkStitchFace> stitch_faces : register(t3);
StructuredBuffer<SilkStockAttribute> stock_attributes : register(t4);
StructuredBuffer<uint> stitch_adjacency : register(t5);

float3 resolve_stitch_normal(uint particle_id, float3 fallback)
{
	uint node_id = stitch_particle_nodes[particle_id];
	if (node_id == 0xffffffff)
		return fallback;
	SilkStitchNode node = stitch_nodes[node_id];
	if (node.face_count == 0)
		return fallback;
	float3 normal = 0.0;
	for (uint i = 0u; i < node.face_count; i++)
	{
		SilkStitchFace face = stitch_faces[node.face_offset + i];
		float3 a = source_particles[face.a].position.xyz;
		float3 b = source_particles[face.b].position.xyz;
		float3 c = source_particles[face.c].position.xyz;
		normal += cross(b - a, c - a);
	}
	float length_squared = dot(normal, normal);
	return length_squared > 1.0e-16 ? normal * rsqrt(length_squared) : fallback;
}

static const uint grid_u = 128;
static const uint grid_v = 140;
static const uint grid_columns = grid_u + 1;
static const uint grid_stride = grid_columns * (grid_v + 1);
static const float tau = 6.28318530718;
static const float denier = 120.0;


float evaluate_stocking_strain(
	uint id,
	float2 uv,
	float3 across,
	float3 vertical,
	float3 rest_across,
	float3 rest_vertical)
{
	if (cloth_drag_enabled == 0u || cloth_drag_index >= cloth_particle_count)
		return 0.0;

	if (cloth_stitch_patch_enabled != 0u)
	{
		uint node_id = stitch_particle_nodes[id];
		SilkStitchNode node;
		SilkParticle representative;
		float extension = 0.0;
		float load;

		if (node_id == 0xffffffff)
			return 0.0;

		node = stitch_nodes[node_id];
		if (node.load_weight <= 0.0)
			return 0.0;

		load = length(source_particles[cloth_drag_index].position.xyz -
			source_particles[cloth_drag_index].rest.xyz);
		representative = source_particles[node.representative];
		for (uint i = 0u; i < node.adjacent_count; ++i)
		{
			uint adjacent_id = stitch_adjacency[node.adjacent_offset + i];
			SilkStitchNode adjacent = stitch_nodes[adjacent_id];
			SilkParticle neighbour;
			float rest_length;
			float current_length;

			if (adjacent.load_weight <= 0.0)
				continue;

			neighbour = source_particles[adjacent.representative];
			rest_length = length(representative.rest.xyz - neighbour.rest.xyz);
			if (rest_length <= 0.002)
				continue;

			current_length = length(representative.position.xyz - neighbour.position.xyz);
			extension = max(extension, current_length / rest_length - 1.0);
		}
		return clamp(extension + 0.95 * load * node.load_weight, 0.0, 5.0);
	}

	if (id / grid_stride != cloth_drag_index / grid_stride)
		return 0.0;

	{
		uint local = id % grid_stride;
		uint row = local / grid_columns;
		float radius = max(cloth_drag_radius, 1.0e-6);
		float reach = min(0.68, 2.6 * radius);
		float du;
		float dx;
		float dy;
		float distance;
		float load_weight;
		float base_area;
		float area_ratio;
		float axial_ratio;
		float load;

		if (row == 0u || row >= grid_v || reach <= 1.0e-5)
			return 0.0;

		du = frac(uv.x - cloth_drag_u + 0.5) - 0.5;
		dx = du * tau * radius;
		dy = (uv.y - cloth_drag_v) * 3.92;
		distance = length(float2(dx / reach, dy / 0.73));
		if (distance >= 1.0)
			return 0.0;

		base_area = length(cross(rest_across, rest_vertical));
		area_ratio = length(cross(across, vertical)) / max(base_area, 1.0e-6);
		axial_ratio = max(
			length(across) / max(length(rest_across), 1.0e-4),
			length(vertical) / max(length(rest_vertical), 1.0e-4));
		load = length(source_particles[cloth_drag_index].position.xyz -
			source_particles[cloth_drag_index].rest.xyz);
		load_weight = pow(saturate(1.0 - distance), 1.35);
		return clamp(
			0.74 * max(0.0, area_ratio - 1.0) +
			0.42 * max(0.0, axial_ratio - 1.0) +
			0.95 * load * load_weight * smoothstep(0.50, 1.0, area_ratio),
			0.0,
			5.0);
	}
}

struct SilkVertexShaderInput
{
	float2 uv : TEXCOORD0;
	uint vertex_id : SV_VertexID;
};
struct SilkVertexShaderOutput
{
	float4 position : SV_POSITION;
	float3 world_position : TEXCOORD0;
	float3 normal : TEXCOORD1;
	float3 wale : TEXCOORD2;
	float2 uv : TEXCOORD3;
	float elongation : TEXCOORD4;
	float3 rise_chart : TEXCOORD5;
};

SilkVertexShaderOutput stocking_vs_main(SilkVertexShaderInput input)
{
	SilkVertexShaderOutput o;
	uint id = input.vertex_id;
	uint local = id % grid_stride;
	uint row = local / grid_columns;
	uint col = local - row * grid_columns;
	uint base = (id / grid_stride) * grid_stride;
	uint left_column = (col == 0) ? grid_u - 1 : col - 1;
	uint right_column = (col == grid_u) ? 1 : col + 1;
	uint left_id = base + row * grid_columns + left_column;
	uint right_id = base + row * grid_columns + right_column;
	uint down_id = (row > 0) ? id - grid_columns : id;
	uint up_id = (row < grid_v) ? id + grid_columns : id;
	SilkParticle p = source_particles[id];
	float3 pos = p.position.xyz;
	float3 left = source_particles[left_id].position.xyz;
	float3 right = source_particles[right_id].position.xyz;
	float3 down = source_particles[down_id].position.xyz;
	float3 up = source_particles[up_id].position.xyz;
	float3 rest_left = source_particles[left_id].rest.xyz;
	float3 rest_right = source_particles[right_id].rest.xyz;
	float3 rest_down = source_particles[down_id].rest.xyz;
	float3 rest_up = source_particles[up_id].rest.xyz;
	float3 across = right - left;
	float3 vertical = up - down;
	float3 rest_across = rest_right - rest_left;
	float3 rest_vertical = rest_up - rest_down;
	float elongation = evaluate_stocking_strain(
		id, input.uv, across, vertical, rest_across, rest_vertical);
	float3 normal = resolve_stitch_normal(id, normalize(cross(across, vertical)));
	SilkStockAttribute attribute = stock_attributes[id];

	float4 wp = mul(float4(pos, 1), world);
	o.position = mul(float4(pos, 1), mvp);
	o.world_position = wp.xyz;
	o.normal = normalize(mul(float4(normal, 0), world).xyz);
	o.wale = normalize(mul(float4(attribute.rest_wale, 0), world).xyz);
	o.uv = input.uv;
	o.elongation = elongation;
	o.rise_chart = attribute.rise_weave;
	return o;
}

float hash_21(float2 p)
{
	p = frac(p * float2(.1031, .11369));
	p += dot(p, p.yx + 19.19);
	return frac((p.x + p.y) * p.x);
}
float noise_2(float2 p)
{
	float2 i = floor(p), f = frac(p);
	f = f * f * (3.0 - 2.0 * f);
	return lerp(
		lerp(hash_21(i), hash_21(i + float2(1, 0)), f.x), lerp(hash_21(i + float2(0, 1)), hash_21(i + 1.0), f.x), f.y);
}
float band(float phase)
{
	float width = fwidth(phase);
	return cos(phase * tau) * exp(-3.2 * pow(width, 2.0));
}
float4 knit_detail(float2 uv)
{
	float2 yarn = uv * float2(242.0, 660.0);
	float knit = band(yarn.y + .24 * cos(tau * yarn.x)) * .55 + band(2.0 * yarn.x + abs(frac(yarn.y) - .5)) * .45;
	float2 footprint = fwidth(yarn);
	float resolved = 1.0 - smoothstep(.19, .58, max(footprint.x, footprint.y));
	float course = frac(yarn.y);
	float needle = abs(frac(yarn.x + .5) - .5);
	float yarn_path = .09 + .27 * sin(3.14159265 * course);
	float filament = exp(-pow((needle - yarn_path) / .090, 2.0));
	float slub = (noise_2(float2(uv.x * 47.0, uv.y * 1160.0)) - .5) * exp(-fwidth(uv.y) * 410.0);
	float wale = band(uv.x * 157.0 + .10 * sin(tau * uv.y * 12.0));
	return float4(knit, resolved * (filament - .30), slub, wale);
}
float strip_reflection(float3 light_direction,
					   float3 view_direction,
					   float3 normal,
					   float3 wale,
					   float3 course,
					   float width,
					   float lengthwise)
{
	float3 half_vector = normalize(light_direction + view_direction);
	float2 slope = float2(dot(half_vector, course) / width, dot(half_vector, wale) / lengthwise);
	return exp(-dot(slope, slope)) * smoothstep(-.15, .30, dot(normal, light_direction)) *
		   smoothstep(.16, .70, dot(normal, half_vector));
}
float3 key_light()
{
	return normalize(float3(-.72, .64, .91));
}
float3 edge_light()
{
	return normalize(float3(.81, .34, -.91));
}
float3 sight_line(float3 world_position)
{
	return normalize(camera.xyz - world_position);
}
float seat_cavity(float3 p)
{
	return smoothstep(.14, .39, -p.z) * exp(-pow(p.x / .092, 2.0)) * smoothstep(3.02, 3.21, p.y) *
		   (1.0 - smoothstep(3.38, 3.78, p.y));
}
float seat_contact(float3 p, float3 normal)
{
	float ax = abs(p.x);
	float fold_y = 3.008 + .72 * (ax - .275) * (ax - .275) + .035 * exp(-pow(ax / .11, 2.0));
	float span = smoothstep(.004, .080, ax) * (1.0 - smoothstep(.44, .72, ax));
	float contact =
		.145 * exp(-pow((p.y - (fold_y - .006)) / .049, 2.0)) + .048 * exp(-pow((p.y - (fold_y - .032)) / .12, 2.0));
	return 1.0 - .16 * seat_cavity(p) -
		   span * contact * smoothstep(.18, .70, -normal.z) * (.58 + .42 * smoothstep(-.1, .6, -normal.y));
}

float4 stocking_ps_main(SilkVertexShaderOutput input) : SV_TARGET
{
	float3 normal = normalize(input.normal);
	float3 view_direction = sight_line(input.world_position);
	float facing = abs(dot(normal, view_direction));
	float4 detail = knit_detail(input.uv);
	if (input.rise_chart.z > 0.0)
		detail = lerp(detail, knit_detail(input.rise_chart.xy), input.rise_chart.z);
	float knit = detail.x, loops = detail.y, slub = detail.z, wale = detail.w;
	float pull = clamp(input.elongation, 0.0, 5.0);
	float retained = 1.0 / (1.0 + 2.65 * pull);
	float base = .246 + .0060 * denier;
	float density = 1.0 - pow(1.0 - base, 1.0 / max(.20, pow(facing, .71)));
	density += .039 * knit + .083 * slub + .115 * loops;
	float3 normal_light = dot(normal, view_direction) >= 0.0 ? normal : -normal;
	float3 dpdx = ddx(input.world_position), dpdy = ddy(input.world_position);
	float2 du = ddx(input.uv), dv = ddy(input.uv);
	float3 tangent = du.x * dpdy - dv.x * dpdx;
	tangent *= sign(du.x * dv.y - du.y * dv.x);
	tangent -= normal_light * dot(tangent, normal_light);
	float3 wale_direction = normalize(tangent);
	float3 rest_axis = input.wale - normal_light * dot(input.wale, normal_light);
	float relaxed = smoothstep(2.85, 3.12, input.world_position.y) * (1.0 - smoothstep(.03, .30, pull));
	if (length(rest_axis) > .1)
		wale_direction = normalize(
			lerp(wale_direction, normalize(rest_axis) * (dot(rest_axis, wale_direction) < 0.0 ? -1.0 : 1.0), relaxed));
	float3 tangent_direction = normalize(cross(wale_direction, normal_light));
	float3 softbox = normalize(float3(-.57, .44, .96));
	float3 rim_box = normalize(float3(.92, .24, -.58));
	float soft = strip_reflection(softbox, view_direction, normal_light, wale_direction, tangent_direction, .48, .86);
	float silk = strip_reflection(softbox, view_direction, normal_light, wale_direction, tangent_direction, .215, .72);
	float rim = strip_reflection(rim_box, view_direction, normal_light, wale_direction, tangent_direction, .24, .76);
	float grazing = pow(1.0 - facing, 2.3);
	float3 dye = float3(.092, .091, .098);
	float3 color = dye * (.75 + .25 * max(dot(normal_light, key_light()), 0.0));
	color += float3(.105, .10, .115) * grazing;
	color += float3(.053, .086, .106) * pow(max(dot(normal_light, edge_light()), 0.0), 3.6);
	color += .059 * loops + knit * .045 + slub * .063 + min(pull, 1.0) * float3(.050, .056, .055) * wale;
	color += float3(.023, .023, .026) * pow(1.0 - facing, 3.6);
	color += float3(.032, .049, .050) * min(pull, 1.4);
	float rib = band(input.uv.x * 189.0 + .13 * cos(tau * input.uv.y * 82.0));
	if (input.rise_chart.z > 0.0)
		rib = lerp(
			rib, band(input.rise_chart.x * 189.0 + .13 * cos(tau * input.rise_chart.y * 82.0)), input.rise_chart.z);
	float stretched_knit = lerp(.53 * knit + .47 * rib, rib, .55 * smoothstep(.65, 1.8, pull));
	float thin_sheet = 1.0 - pow(1.0 - clamp(density, .001, .992), retained);
	density = thin_sheet;
	density += .094 * stretched_knit * (1.0 - retained) * sqrt(retained);
	color += .090 * stretched_knit * (1.0 - retained);
	float glints = clamp(1.0 + .40 * knit + .85 * loops + .34 * slub, .52, 1.55);
	float gloss = 1.0;
	color += gloss * ((1.0 - .48 * smoothstep(2.77, 3.26, input.world_position.y) * smoothstep(.18, .80, normal.z)) *
						  (float3(.213, .201, .207) * soft + float3(.154, .147, .148) * silk) * glints +
					  float3(.10, .26, .29) * rim);
	float hem = smoothstep(2.1, 2.35, input.world_position.y);
	color *= lerp(1.0, seat_contact(input.world_position, normal), hem);
	return float4(color, saturate(density));
}