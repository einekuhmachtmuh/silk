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
struct SilkLegColliderRow
{
	float4 center;
	float radial[129];
};
StructuredBuffer<SilkParticle> source_particles : register(t0);
StructuredBuffer<SilkStitchNode> stitch_nodes : register(t1);
StructuredBuffer<uint> stitch_particle_nodes : register(t2);
StructuredBuffer<uint> stitch_adjacency : register(t3);
StructuredBuffer<SilkStitchFace> stitch_faces : register(t4);
StructuredBuffer<SilkLegColliderRow> leg_colliders : register(t5);
RWStructuredBuffer<SilkParticle> destination_particles : register(u0);
StructuredBuffer<uint> face_correction_state_read : register(t6);
RWStructuredBuffer<uint> face_correction_state_write : register(u1);

cbuffer SilkClothCB : register(b0)
{
	float dt;
	float time;
	float wind_strength;
	float drag_strength;
	uint particle_count;
	uint grid_u;
	uint grid_v;
	uint grid_stride;
	uint drag_enabled;
	uint drag_index;
	float drag_x;
	float drag_y;
	float drag_z;
	float stiffness;
	float pad0;
	float pad1;
	float drag_origin_x;
	float drag_origin_y;
	float drag_origin_z;
	float pad2;
	float drag_u;
	float drag_v;
	float drag_radius;
	uint face_correction_pass;
	uint stitch_patch_enabled;
	uint patch_first_row;
	uint patch_row_count;
	int patch_first_column;
	uint patch_column_count;
	uint patch_weight_cache_valid;
	uint2 patch_pad;
};

static const float tau = 6.28318530718;
groupshared uint silk_face_touched_flags[64];
static const float saddle_angle = 4.71238898038;
static const uint saddle_start_row = 114;
static const float torso_height = 3.92;

float patch_weight(uint id, uint anchor_leg)
{
	uint leg = id / grid_stride;
	uint local = id - leg * grid_stride;
	uint cols = grid_u + 1;
	uint row = local / cols;
	uint column = local - row * cols;
	if (leg != anchor_leg || row == 0 || row == grid_v)
		return 0.0;

	/* The source legPatch chart identifies the duplicate U seam with column 0. */
	uint chart_column = column == grid_u ? 0 : column;
	float u = (float)chart_column / (float)grid_u;
	float delta_u = abs(u - drag_u);
	delta_u = min(delta_u, 1.0 - delta_u);

	/* Radius is measured once at the grabbed row on the CPU and shared
	 * by every particle in this patch, matching source legPatch(). */
	float radius = drag_radius;
	float circumference = tau * radius;
	float reach = min(.68, 2.6 * radius);
	if (reach < 1.0e-5)
		return 0.0;

	float dx = delta_u * circumference;
	float dy = abs((float)row / (float)grid_v - drag_v) * torso_height;
	float normalized_distance = length(float2(dx / reach, dy / .73));
	if (normalized_distance >= 1.0)
		return 0.0;

	float a = ((float)chart_column / (float)grid_u - .5) * tau;
	float side = leg == 0 ? -1.0 : 1.0;
	float theta = atan2(cos(a), side * sin(a));
	if (row > saddle_start_row && abs(theta) > saddle_angle)
		return 0.0;

	return pow(saturate(1.0 - normalized_distance), 2.35);
}

float silk_leg_stance_height(float y, uint leg)
{
	return leg == 0u ? 0.018 * (1.0 - smoothstep(2.76, 3.19, y)) : 0.0;
}

float silk_leg_collider_radius(uint row_index, float dx, float dz)
{
	float angle = clamp((atan2(dx, dz) / tau + 0.5) * 128.0, 0.0, 128.0);
	uint sample_index = min(127u, (uint)floor(angle));
	float blend = angle - (float)sample_index;
	return lerp(
		leg_colliders[row_index].radial[sample_index], leg_colliders[row_index].radial[sample_index + 1u], blend);
}

bool silk_resolve_leg_surface(inout float3 position, float2 previous_xz, uint leg, bool peer)
{
	float shift, h, vertical, center_x, center_z, dx, dz, distance_value, surface;
	uint row, lower_index, upper_index;
	float side;

	if (leg >= 2u)
		return false;
	shift = silk_leg_stance_height(position.y, leg);
	h = clamp((position.y - shift) / torso_height * 256.0, 0.0, 255.99999);
	row = (uint)floor(h);
	vertical = h - (float)row;
	lower_index = leg * 257u + row;
	upper_index = lower_index + 1u;
	center_x = lerp(leg_colliders[lower_index].center.x, leg_colliders[upper_index].center.x, vertical);
	center_z = lerp(leg_colliders[lower_index].center.y, leg_colliders[upper_index].center.y, vertical);
	dx = position.x - center_x;
	dz = position.z - center_z;
	distance_value = length(float2(dx, dz));
	if (distance_value > max(leg_colliders[lower_index].center.z, leg_colliders[upper_index].center.z))
		return false;
	surface =
		lerp(silk_leg_collider_radius(lower_index, dx, dz), silk_leg_collider_radius(upper_index, dx, dz), vertical) +
		(peer ? 0.010 : 0.005);
	if (distance_value >= surface)
		return false;
	if (peer && (distance_value < 0.0001 || dot(previous_xz - float2(center_x, center_z), float2(dx, dz)) <= 0.0))
	{
		dx = previous_xz.x - center_x;
		dz = previous_xz.y - center_z;
		distance_value = length(float2(dx, dz));
		surface = lerp(silk_leg_collider_radius(lower_index, dx, dz),
					   silk_leg_collider_radius(upper_index, dx, dz),
					   vertical) +
				  0.010;
	}
	if (distance_value < 1.0e-7)
	{
		side = leg == 0u ? -1.0 : 1.0;
		dx = -side;
		dz = 0.0;
		distance_value = 1.0;
	}
	position.x = center_x + dx * surface / distance_value;
	position.z = center_z + dz * surface / distance_value;
	return true;
}

void silk_move_patch_particle(inout SilkParticle particle, float2 correction)
{
	particle.position.xz += correction;
	particle.velocity.xz += correction / max(dt, 1.0e-6);
}

bool silk_correct_patch_sample(inout SilkParticle particle_a,
							   inout SilkParticle particle_b,
							   inout SilkParticle particle_c,
							   uint participant_count,
							   uint peer_leg)
{
	float3 sample_position;
	float3 projected_position;
	float2 correction;

	if (participant_count == 3u)
		sample_position = (particle_a.position.xyz + particle_b.position.xyz + particle_c.position.xyz) / 3.0;
	else
		sample_position = (particle_a.position.xyz + particle_b.position.xyz) * 0.5;

	projected_position = sample_position;
	if (!silk_resolve_leg_surface(projected_position, sample_position.xz, peer_leg, true))
		return false;

	correction = projected_position.xz - sample_position.xz;
	if (dot(correction, correction) <= 1.0e-14)
		return false;

	silk_move_patch_particle(particle_a, correction);
	silk_move_patch_particle(particle_b, correction);
	if (participant_count == 3u)
		silk_move_patch_particle(particle_c, correction);
	return true;
}

bool silk_correct_patch_face(uint face_row, uint face_column, uint owner_leg, uint peer_leg)
{
	uint columns = grid_u + 1u;
	uint base = owner_leg * grid_stride;
	uint right_column = (face_column + 1u) % grid_u;
	uint a = base + face_row * columns + face_column;
	uint b = base + face_row * columns + right_column;
	uint c = a + columns;
	uint d = b + columns;
	SilkParticle particle_a = destination_particles[a];
	SilkParticle particle_b = destination_particles[b];
	SilkParticle particle_c = destination_particles[c];
	SilkParticle particle_d = destination_particles[d];
	float weight_a = patch_weight_cache_valid != 0u ? particle_a.velocity.w : patch_weight(a, owner_leg);
	float weight_b = patch_weight_cache_valid != 0u ? particle_b.velocity.w : patch_weight(b, owner_leg);
	float weight_c = patch_weight_cache_valid != 0u ? particle_c.velocity.w : patch_weight(c, owner_leg);
	float weight_d = patch_weight_cache_valid != 0u ? particle_d.velocity.w : patch_weight(d, owner_leg);
	float4 collider_center;
	float margin;
	bool touched = false;

	if (weight_a <= 0.0 || weight_b <= 0.0 || weight_c <= 0.0 || weight_d <= 0.0)
		return false;

	if (particle_a.position.y > 3.23)
		return false;

	collider_center = leg_colliders[peer_leg * 257u +
									(uint)clamp(floor(particle_a.position.y / torso_height * 256.0 + 0.5), 0.0, 256.0)]
						  .center;
	margin = collider_center.z + 0.13;
	if (abs(particle_a.position.x - collider_center.x) > margin ||
		abs(particle_a.position.z - collider_center.y) > margin)
		return false;

	/* Keep the HTML sample order while retaining each face's intermediate vertex values in registers. */
	if (silk_correct_patch_sample(particle_a, particle_b, particle_c, 2u, peer_leg))
		touched = true;
	if (silk_correct_patch_sample(particle_a, particle_c, particle_b, 2u, peer_leg))
		touched = true;
	if (silk_correct_patch_sample(particle_a, particle_d, particle_b, 2u, peer_leg))
		touched = true;
	if (silk_correct_patch_sample(particle_a, particle_b, particle_d, 3u, peer_leg))
		touched = true;
	if (silk_correct_patch_sample(particle_a, particle_c, particle_d, 3u, peer_leg))
		touched = true;

	if (touched)
	{
		destination_particles[a] = particle_a;
		destination_particles[b] = particle_b;
		destination_particles[c] = particle_c;
		destination_particles[d] = particle_d;
	}
	return touched;
}

void silk_project_patch_particle(inout SilkParticle particle, uint owner_leg, uint peer_leg)
{
	float3 original_position = particle.position.xyz;
	float3 corrected_position = original_position;
	float2 previous_xz = original_position.xz;

	silk_resolve_leg_surface(corrected_position, previous_xz, owner_leg, false);
	if (corrected_position.y < 3.23)
	{
		previous_xz = corrected_position.xz;
		silk_resolve_leg_surface(corrected_position, previous_xz, peer_leg, true);
	}

	particle.velocity.x += (corrected_position.x - original_position.x) / max(dt, 1.0e-6);
	particle.velocity.z += (corrected_position.z - original_position.z) / max(dt, 1.0e-6);
	particle.position = float4(corrected_position, particle.position.w);
}

int silk_floor_divide_by_two(int value)
{
	return value >= 0 ? value >> 1 : ~(~value >> 1);
}

int silk_ceil_divide_by_two(int value)
{
	return value >= 0 ? (value + 1) >> 1 : -((-value) >> 1);
}

/*
 * HTML contactFaces is emitted in row-major, unwrapped-column order.
 * A face at (row, column) touches only faces in adjacent rows/columns.
 * Therefore 2*row+raw_column is strictly increasing for every pair of
 * faces that share a vertex. Faces on one wavefront are vertex-disjoint.
 */
void silk_apply_leg_patch_face_correction(uint lane)
{
	uint owner_leg = drag_index / grid_stride;
	uint peer_leg = 1u - owner_leg;
	uint first_row = patch_first_row;
	uint last_row;
	int first_column = patch_first_column;
	int last_column;
	int first_wave;
	int last_wave;
	uint local_touched = 0u;
	uint correction_enabled;
	int wave;

	if (owner_leg >= 2u || grid_u == 0u || grid_v < 2u || patch_row_count == 0u || patch_column_count == 0u ||
		patch_column_count >= grid_u)
	{
		if (lane == 0u)
			face_correction_state_write[0] = 0u;
		return;
	}

	correction_enabled = face_correction_state_write[0];
	last_row = first_row + patch_row_count - 1u;
	last_column = first_column + (int)patch_column_count - 1;
	first_wave = 2 * (int)first_row + first_column;
	last_wave = 2 * (int)last_row + last_column;

	[loop] for (wave = first_wave; wave <= last_wave; ++wave)
	{
		if (correction_enabled != 0u)
		{
			int row_minimum = max((int)first_row, silk_ceil_divide_by_two(wave - last_column));
			int row_maximum = min((int)last_row, silk_floor_divide_by_two(wave - first_column));
			int row;

			for (row = row_minimum + (int)lane; row <= row_maximum; row += 64)
			{
				int raw_column = wave - 2 * row;
				uint face_column = (uint)raw_column;
				if (raw_column < 0)
					face_column = (uint)(raw_column + (int)grid_u);
				else if (raw_column >= (int)grid_u)
					face_column = (uint)(raw_column - (int)grid_u);

				if (silk_correct_patch_face((uint)row, face_column, owner_leg, peer_leg))
					local_touched = 1u;
			}
		}

		/* Every lane reaches this barrier, including lanes with no active faces. */
		DeviceMemoryBarrierWithGroupSync();
	}

	silk_face_touched_flags[lane] = local_touched;
	GroupMemoryBarrierWithGroupSync();
	if (lane == 0u && correction_enabled != 0u)
	{
		uint touched = 0u;
		uint lane_index;
		for (lane_index = 0u; lane_index < 64u; ++lane_index)
			touched |= silk_face_touched_flags[lane_index];
		face_correction_state_write[0] = touched;
		if (touched != 0u)
			face_correction_state_write[1] = 1u;
	}
}

float3 stitch_node_normal(uint node_id, uint particle_id)
{
	SilkStitchNode node = stitch_nodes[node_id];
	float3 normal = 0.0;

	if (node.face_count > 0)
	{
		for (uint i = 0u; i < node.face_count; i++)
		{
			SilkStitchFace face = stitch_faces[node.face_offset + i];
			float3 a = source_particles[face.a].rest.xyz;
			float3 b = source_particles[face.b].rest.xyz;
			float3 c = source_particles[face.c].rest.xyz;
			normal += cross(b - a, c - a);
		}
	}
	else
	{
		uint local = particle_id % grid_stride;
		uint row = local / (grid_u + 1);
		uint column = local - row * (grid_u + 1);
		uint base = (particle_id / grid_stride) * grid_stride;
		uint left_column = column == 0 ? grid_u - 1 : column - 1;
		uint right_column = column == grid_u ? 1 : column + 1;
		uint left = base + row * (grid_u + 1) + left_column;
		uint right = base + row * (grid_u + 1) + right_column;
		uint down = row > 0 ? particle_id - (grid_u + 1) : particle_id;
		uint up = row < grid_v ? particle_id + (grid_u + 1) : particle_id;
		float3 across = source_particles[right].rest.xyz - source_particles[left].rest.xyz;
		float3 vertical = source_particles[up].rest.xyz - source_particles[down].rest.xyz;
		normal = cross(across, vertical);
	}

	float length_squared = dot(normal, normal);
	return length_squared > 1.0e-16 ? normal * rsqrt(length_squared) : float3(0.0, 1.0, 0.0);
}

[numthreads(64, 1, 1)] void cloth_faces_cs_main(uint3 group_thread_id : SV_GroupThreadID)
{
	if (drag_enabled == 0u || stitch_patch_enabled != 0u || face_correction_pass != 1u)
		return;
	silk_apply_leg_patch_face_correction(group_thread_id.x);
}

	[numthreads(64, 1, 1)] void cloth_projection_cs_main(uint3 dispatch_id : SV_DispatchThreadID)
{
	uint column_offset = dispatch_id.x;
	uint row_offset = dispatch_id.y;
	uint owner_leg = drag_index / grid_stride;
	uint peer_leg = 1u - owner_leg;
	uint local_column;
	uint row;
	uint particle_id;
	bool should_project = face_correction_state_read[0] != 0u;
	bool should_clamp = face_correction_pass == 3u && face_correction_state_read[1] != 0u;
	SilkParticle particle;
	float weight;

	if (drag_enabled == 0u || stitch_patch_enabled != 0u || (face_correction_pass != 2u && face_correction_pass != 3u))
		return;
	if ((!should_project && !should_clamp) || owner_leg >= 2u || row_offset >= patch_row_count ||
		column_offset > patch_column_count)
		return;

	row = patch_first_row + row_offset;
	if (column_offset == patch_column_count)
		local_column = grid_u;
	else
	{
		int raw_column = patch_first_column + (int)column_offset;
		if (raw_column < 0)
			raw_column += (int)grid_u;
		else if (raw_column >= (int)grid_u)
			raw_column -= (int)grid_u;
		local_column = (uint)raw_column;
	}
	particle_id = owner_leg * grid_stride + row * (grid_u + 1u) + local_column;
	particle = destination_particles[particle_id];
	weight = patch_weight_cache_valid != 0u ? particle.velocity.w : patch_weight(particle_id, owner_leg);
	if (weight <= 0.0)
		return;

	if (should_project)
		silk_project_patch_particle(particle, owner_leg, peer_leg);
	if (should_clamp)
	{
		particle.velocity.x = clamp(particle.velocity.x, -4.0, 4.0);
		particle.velocity.z = clamp(particle.velocity.z, -4.0, 4.0);
	}
	destination_particles[particle_id] = particle;
}

[numthreads(64, 1, 1)] void cloth_cs_main(uint3 dispatch_id : SV_DispatchThreadID)
{
	uint id = dispatch_id.x;

	if (id >= particle_count)
		return;
	SilkParticle particle = source_particles[id];
	if (drag_enabled == 0)
	{
		particle.position = particle.rest;
		particle.velocity = 0.0;
		destination_particles[id] = particle;
		return;
	}

	if (stitch_patch_enabled != 0)
	{
		uint node_id = stitch_particle_nodes[id];
		if (node_id == 0xffffffff)
		{
			particle.position = particle.rest;
			particle.velocity = 0.0;
			destination_particles[id] = particle;
			return;
		}
		SilkStitchNode node = stitch_nodes[node_id];
		if (node.weight <= 0.0)
		{
			particle.position = particle.rest;
			particle.velocity = 0.0;
			destination_particles[id] = particle;
			return;
		}

		SilkParticle representative = source_particles[node.representative];
		float3 displacement = representative.position.xyz - representative.rest.xyz;
		float3 neighbour_coupling = 0.0;
		for (uint k = 0u; k < node.adjacent_count; k++)
		{
			uint adjacent_id = stitch_adjacency[node.adjacent_offset + k];
			SilkStitchNode adjacent_node = stitch_nodes[adjacent_id];
			if (adjacent_node.weight > 0.0)
			{
				SilkParticle adjacent = source_particles[adjacent_node.representative];
				neighbour_coupling += adjacent.position.xyz - adjacent.rest.xyz - displacement;
			}
		}

		float3 target = 0.0;
		if (drag_enabled == 1)
			target = float3(drag_x - drag_origin_x, drag_y - drag_origin_y, drag_z - drag_origin_z);
		float3 normal = stitch_node_normal(node_id, node.representative);
		float normal_load = dot(target, normal);
		float lift = max(0.0, normal_load);
		float slide = 0.08 + 0.60 * smoothstep(0.09, 0.44, lift);
		float shear = length(target - normal_load * normal);
		float outward = (1.0 - slide) * lift + 0.25 * shear;
		target = slide * target + outward * normal;

		float damping = drag_enabled == 1 ? 34.0 : 2.0 * sqrt(stiffness);
		float3 force = (target * node.weight - displacement) * stiffness + neighbour_coupling * drag_strength;
		float3 velocity = (representative.velocity.xyz + force * dt) * exp(-damping * dt);
		float3 next_position = representative.rest.xyz + displacement + velocity * dt;
		float inward = dot(next_position - representative.rest.xyz, normal);
		if (inward < 0.0)
			next_position -= inward * normal;
		if (representative.rest.y <= 3.0)
		{
			uint owner_leg = node.representative / grid_stride;
			uint peer_leg = 1u - owner_leg;
			bool corrected = silk_resolve_leg_surface(next_position, representative.position.xz, owner_leg, false);
			if (next_position.y < 3.23)
				corrected =
					silk_resolve_leg_surface(next_position, representative.position.xz, peer_leg, true) || corrected;
			if (corrected)
			{
				velocity.x = clamp((next_position.x - representative.position.x) / dt, -4.0, 4.0);
				velocity.z = clamp((next_position.z - representative.position.z) / dt, -4.0, 4.0);
			}
		}
		particle.position = float4(next_position, 1.0);
		particle.velocity = float4(velocity, 0.0);
		destination_particles[id] = particle;
		return;
	}

	uint anchor_leg = drag_index / grid_stride;
	float weight = patch_weight_cache_valid != 0u ? particle.velocity.w : patch_weight(id, anchor_leg);
	if (weight <= 0.0)
	{
		particle.position = particle.rest;
		particle.velocity = 0.0;
		destination_particles[id] = particle;
		return;
	}

	uint local = id - (id / grid_stride) * grid_stride;
	uint cols = grid_u + 1;
	uint row = local / cols;
	uint column = local - row * cols;
	uint chart_column = column == grid_u ? 0 : column;
	uint base = (id / grid_stride) * grid_stride;
	uint left_column = chart_column == 0 ? grid_u - 1 : chart_column - 1;
	uint right_column = chart_column == grid_u - 1 ? 0 : chart_column + 1;
	uint left = base + row * cols + left_column;
	uint right = base + row * cols + right_column;
	uint down = base + (row - 1) * cols + chart_column;
	uint up = base + (row + 1) * cols + chart_column;

	float3 rest_position = particle.rest.xyz;
	float3 displacement = particle.position.xyz - rest_position;
	float3 neighbour_coupling = 0.0;
	float3 neighbour_velocity_coupling = 0.0;
	SilkParticle other;
	float3 other_displacement;
	float left_weight;
	float right_weight;
	float down_weight;
	float up_weight;

	left_weight = patch_weight_cache_valid != 0u ? source_particles[left].velocity.w : patch_weight(left, anchor_leg);
	if (left_weight > 0.0)
	{
		other = source_particles[left];
		other_displacement = other.position.xyz - other.rest.xyz;
		neighbour_coupling += other_displacement - displacement;
		neighbour_velocity_coupling += other.velocity.xyz - particle.velocity.xyz;
	}
	right_weight =
		patch_weight_cache_valid != 0u ? source_particles[right].velocity.w : patch_weight(right, anchor_leg);
	if (right_weight > 0.0)
	{
		other = source_particles[right];
		other_displacement = other.position.xyz - other.rest.xyz;
		neighbour_coupling += other_displacement - displacement;
		neighbour_velocity_coupling += other.velocity.xyz - particle.velocity.xyz;
	}
	down_weight = patch_weight_cache_valid != 0u ? source_particles[down].velocity.w : patch_weight(down, anchor_leg);
	if (down_weight > 0.0)
	{
		other = source_particles[down];
		other_displacement = other.position.xyz - other.rest.xyz;
		neighbour_coupling += other_displacement - displacement;
		neighbour_velocity_coupling += other.velocity.xyz - particle.velocity.xyz;
	}
	up_weight = patch_weight_cache_valid != 0u ? source_particles[up].velocity.w : patch_weight(up, anchor_leg);
	if (up_weight > 0.0)
	{
		other = source_particles[up];
		other_displacement = other.position.xyz - other.rest.xyz;
		neighbour_coupling += other_displacement - displacement;
		neighbour_velocity_coupling += other.velocity.xyz - particle.velocity.xyz;
	}

	float3 target = 0.0;
	if (drag_enabled == 1)
		target = float3(drag_x - drag_origin_x, drag_y - drag_origin_y, drag_z - drag_origin_z);
	/* Rayleigh damping fits the low/high graph modes to critical damping. */
	float damping = drag_enabled == 1 ? 34.0 : 2.0 * sqrt(stiffness);
	float damping_coupling = drag_enabled == 1 ? 0.0 : (2.0 * sqrt(stiffness + 8.0 * drag_strength) - damping) / 8.0;
	float3 force = (target * weight - displacement) * stiffness + neighbour_coupling * drag_strength +
				   neighbour_velocity_coupling * damping_coupling;
	float3 velocity = (particle.velocity.xyz + force * dt) * exp(-damping * dt);
	float3 next_position = rest_position + displacement + velocity * dt;

	float3 rest_across = source_particles[right].rest.xyz - source_particles[left].rest.xyz;
	float3 rest_vertical = source_particles[up].rest.xyz - source_particles[down].rest.xyz;
	float3 surface_normal = cross(rest_across, rest_vertical);
	float normal_length_squared = dot(surface_normal, surface_normal);
	surface_normal =
		normal_length_squared > 1.0e-16 ? surface_normal * rsqrt(normal_length_squared) : float3(0.0, 0.0, 1.0);
	float signed_offset = dot(next_position - rest_position, surface_normal);
	if (signed_offset < -.003)
	{
		next_position += surface_normal * (-.003 - signed_offset);
		float inward = dot(velocity, surface_normal);
		if (inward < 0.0)
			velocity -= surface_normal * inward;
	}

	{
		uint owner_leg = id / grid_stride;
		uint peer_leg = 1u - owner_leg;
		bool corrected = silk_resolve_leg_surface(next_position, particle.position.xz, owner_leg, false);
		if (next_position.y < 3.23)
			corrected = silk_resolve_leg_surface(next_position, particle.position.xz, peer_leg, true) || corrected;
		if (corrected)
		{
			velocity.x = clamp((next_position.x - particle.position.x) / dt, -4.0, 4.0);
			velocity.z = clamp((next_position.z - particle.position.z) / dt, -4.0, 4.0);
		}
	}
	particle.position = float4(next_position, 1.0);
	particle.velocity = float4(velocity, weight);
	destination_particles[id] = particle;
}
