#include "stitch.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define SILK_STITCH_INVALID UINT32_MAX
#define SILK_STITCH_PATCH_RADIUS_X 0.68f
#define SILK_STITCH_PATCH_RADIUS_Y 0.73f
#define SILK_STITCH_PATCH_TOP 4.003f

typedef struct SilkStitchHashEntry
{
	int32_t x;
	int32_t y;
	int32_t z;
	uint32_t node;
} SilkStitchHashEntry;

typedef struct SilkStitchEdge
{
	uint32_t a;
	uint32_t b;
} SilkStitchEdge;

typedef struct SilkStitchFaceRef
{
	uint32_t node;
	SilkStitchFace face;
} SilkStitchFaceRef;

static uint32_t silk_stitch_compute_hash(int32_t x, int32_t y, int32_t z)
{
	uint32_t h = (uint32_t)x * 0x8da6b343u;
	h ^= (uint32_t)y * 0xd8163841u;
	h ^= (uint32_t)z * 0xcb1ab31fu;
	h ^= h >> 16;
	return h;
}

static int silk_stitch_compare_edges(const void *left, const void *right)
{
	const SilkStitchEdge *a = (const SilkStitchEdge *)left;
	const SilkStitchEdge *b = (const SilkStitchEdge *)right;

	if (a->a != b->a)
		return a->a < b->a ? -1 : 1;
	return (a->b > b->b) - (a->b < b->b);
}

static int silk_stitch_compare_faces(const void *left, const void *right)
{
	const SilkStitchFaceRef *a = (const SilkStitchFaceRef *)left;
	const SilkStitchFaceRef *b = (const SilkStitchFaceRef *)right;

	if (a->node != b->node)
		return a->node < b->node ? -1 : 1;
	if (a->face.a != b->face.a)
		return a->face.a < b->face.a ? -1 : 1;
	if (a->face.b != b->face.b)
		return a->face.b < b->face.b ? -1 : 1;
	return (a->face.c > b->face.c) - (a->face.c < b->face.c);
}

static uint32_t silk_stitch_get_or_create_node(
	SilkSceneData *scene, SilkStitchHashEntry *table, uint32_t mask, uint32_t particle, uint32_t *node_count)
{
	const SilkParticle *p = &scene->particles[particle];
	const int32_t x = (int32_t)floor((double)p->rest[0] * 100000.0 + 0.5);
	const int32_t y = (int32_t)floor((double)p->rest[1] * 100000.0 + 0.5);
	const int32_t z = (int32_t)floor((double)p->rest[2] * 100000.0 + 0.5);
	uint32_t slot = silk_stitch_compute_hash(x, y, z) & mask;

	if (p->rest[1] < 2.0f)
		return SILK_STITCH_INVALID;
	if (scene->stock_stitch_ids[particle] != SILK_STITCH_INVALID)
		return scene->stock_stitch_ids[particle];

	while (table[slot].node != SILK_STITCH_INVALID)
	{
		if (table[slot].x == x && table[slot].y == y && table[slot].z == z)
		{
			uint32_t id = table[slot].node;
			scene->stock_stitch_ids[particle] = id;
			scene->stitch_nodes[id].copy_count++;
			return id;
		}
		slot = (slot + 1u) & mask;
	}

	if (*node_count >= scene->stock_vertex_count)
		return SILK_STITCH_INVALID;
	table[slot].x = x;
	table[slot].y = y;
	table[slot].z = z;
	table[slot].node = *node_count;
	scene->stock_stitch_ids[particle] = *node_count;
	scene->stitch_nodes[*node_count].representative = particle;
	scene->stitch_nodes[*node_count].copy_count = 1u;
	(*node_count)++;
	return scene->stock_stitch_ids[particle];
}

static int silk_stitch_is_rise_vertex(const SilkSceneData *scene, uint32_t particle)
{
	const uint32_t columns = SILK_STOCKING_GRID_U + 1u;
	const uint32_t stride = columns * (SILK_STOCKING_GRID_V + 1u);
	const uint32_t row = (particle % stride) / columns;
	const float chart_v = (float)row / (float)SILK_STOCKING_GRID_V;

	return scene->stock_uv[2u * particle + 1u] > chart_v + 1.0e-5f;
}

static int silk_stitch_build_topology(SilkSceneData *scene)
{
	const uint32_t vertex_count = scene->stock_vertex_count;
	const uint32_t index_count = scene->stock_index_count;
	uint32_t hash_capacity = 1u, mask, node_count = 0u, edge_count = 0u, unique_edges = 0u;
	uint32_t face_ref_count = 0u, i, cursor;
	SilkStitchHashEntry *table = NULL;
	SilkStitchEdge *edges = NULL;
	SilkStitchFaceRef *face_refs = NULL;
	uint32_t *degree = NULL, *write = NULL;

	if (vertex_count == 0u || index_count < 3u || scene->particles == NULL || scene->stock_uv == NULL ||
		scene->stock_indices == NULL)
		return 0;
	while (hash_capacity < vertex_count * 2u)
	{
		if (hash_capacity > UINT32_MAX / 2u)
			return 0;
		hash_capacity <<= 1u;
	}
	mask = hash_capacity - 1u;
	table = (SilkStitchHashEntry *)calloc(hash_capacity, sizeof(*table));
	scene->stock_stitch_ids = (uint32_t *)malloc((size_t)vertex_count * sizeof(*scene->stock_stitch_ids));
	scene->stitch_nodes = (SilkStitchNode *)calloc(vertex_count, sizeof(*scene->stitch_nodes));
	edges = (SilkStitchEdge *)malloc((size_t)index_count * sizeof(*edges));
	face_refs = (SilkStitchFaceRef *)malloc((size_t)index_count * sizeof(*face_refs));
	degree = (uint32_t *)calloc(vertex_count, sizeof(*degree));
	if (table == NULL || scene->stock_stitch_ids == NULL || scene->stitch_nodes == NULL || edges == NULL ||
		face_refs == NULL || degree == NULL)
		goto fail;
	for (i = 0u; i < hash_capacity; i++)
		table[i].node = SILK_STITCH_INVALID;
	for (i = 0u; i < vertex_count; i++)
		scene->stock_stitch_ids[i] = SILK_STITCH_INVALID;

	for (i = 0u; i + 2u < index_count; i += 3u)
	{
		const uint32_t a = scene->stock_indices[i];
		const uint32_t b = scene->stock_indices[i + 1u];
		const uint32_t c = scene->stock_indices[i + 2u];
		uint32_t na, nb, nc;
		uint32_t pair[3][2];

		if (a >= vertex_count || b >= vertex_count || c >= vertex_count || scene->particles[a].rest[1] < 1.95f)
			continue;
		na = silk_stitch_get_or_create_node(scene, table, mask, a, &node_count);
		nb = silk_stitch_get_or_create_node(scene, table, mask, b, &node_count);
		nc = silk_stitch_get_or_create_node(scene, table, mask, c, &node_count);
		pair[0][0] = na;
		pair[0][1] = nb;
		pair[1][0] = nb;
		pair[1][1] = nc;
		pair[2][0] = nc;
		pair[2][1] = na;
		for (uint32_t k = 0u; k < 3u; k++)
		{
			uint32_t x = pair[k][0], y = pair[k][1];
			if (x == SILK_STITCH_INVALID || y == SILK_STITCH_INVALID || x == y)
				continue;
			if (x > y)
			{
				uint32_t temp = x;
				x = y;
				y = temp;
			}
			edges[edge_count++] = (SilkStitchEdge){x, y};
		}
	}

	if (node_count == 0u || edge_count == 0u)
		goto fail;
	qsort(edges, edge_count, sizeof(*edges), silk_stitch_compare_edges);
	for (i = 0u; i < edge_count; i++)
	{
		if (i != 0u && edges[i].a == edges[i - 1u].a && edges[i].b == edges[i - 1u].b)
			continue;
		degree[edges[i].a]++;
		degree[edges[i].b]++;
		unique_edges++;
	}
	scene->stitch_adjacency_count = unique_edges * 2u;
	scene->stitch_adjacency = (uint32_t *)malloc((size_t)scene->stitch_adjacency_count * sizeof(uint32_t));
	write = (uint32_t *)malloc((size_t)node_count * sizeof(uint32_t));
	if (scene->stitch_adjacency == NULL || write == NULL)
		goto fail;
	cursor = 0u;
	for (i = 0u; i < node_count; i++)
	{
		scene->stitch_nodes[i].adjacent_offset = cursor;
		scene->stitch_nodes[i].adjacent_count = degree[i];
		write[i] = cursor;
		cursor += degree[i];
	}
	for (i = 0u; i < edge_count; i++)
	{
		if (i != 0u && edges[i].a == edges[i - 1u].a && edges[i].b == edges[i - 1u].b)
			continue;
		scene->stitch_adjacency[write[edges[i].a]++] = edges[i].b;
		scene->stitch_adjacency[write[edges[i].b]++] = edges[i].a;
	}

	for (i = 0u; i + 2u < index_count; i += 3u)
	{
		const uint32_t a = scene->stock_indices[i];
		const uint32_t b = scene->stock_indices[i + 1u];
		const uint32_t c = scene->stock_indices[i + 2u];
		/* Keep face lists only for shared seams and non-rectangular rise-band vertices. */
		const uint32_t particles[3] = {a, b, c};
		const uint32_t ids[3] = {a < vertex_count ? scene->stock_stitch_ids[a] : SILK_STITCH_INVALID,
								 b < vertex_count ? scene->stock_stitch_ids[b] : SILK_STITCH_INVALID,
								 c < vertex_count ? scene->stock_stitch_ids[c] : SILK_STITCH_INVALID};
		if (a >= vertex_count || b >= vertex_count || c >= vertex_count)
			continue;
		for (uint32_t k = 0u; k < 3u; k++)
		{
			uint32_t id = ids[k];
			if (id != SILK_STITCH_INVALID &&
				(scene->stitch_nodes[id].copy_count > 1u || silk_stitch_is_rise_vertex(scene, particles[k])))
			{
				if (face_ref_count >= index_count)
					goto fail;
				face_refs[face_ref_count].node = id;
				face_refs[face_ref_count].face = (SilkStitchFace){a, b, c};
				face_ref_count++;
			}
		}
	}
	if (face_ref_count == 0u)
		goto fail;
	qsort(face_refs, face_ref_count, sizeof(*face_refs), silk_stitch_compare_faces);
	for (i = 0u; i < face_ref_count; i++)
	{
		if (i != 0u && face_refs[i].node == face_refs[i - 1u].node && face_refs[i].face.a == face_refs[i - 1u].face.a &&
			face_refs[i].face.b == face_refs[i - 1u].face.b && face_refs[i].face.c == face_refs[i - 1u].face.c)
			continue;
		scene->stitch_nodes[face_refs[i].node].face_count++;
	}
	cursor = 0u;
	for (i = 0u; i < node_count; i++)
	{
		scene->stitch_nodes[i].face_offset = cursor;
		cursor += scene->stitch_nodes[i].face_count;
	}
	scene->stitch_face_count = cursor;
	free(write);
	write = NULL;
	scene->stitch_faces = (SilkStitchFace *)malloc((size_t)cursor * sizeof(*scene->stitch_faces));
	write = (uint32_t *)malloc((size_t)node_count * sizeof(*write));
	if (scene->stitch_faces == NULL || write == NULL)
		goto fail;
	for (i = 0u; i < node_count; i++)
		write[i] = scene->stitch_nodes[i].face_offset;
	for (i = 0u; i < face_ref_count; i++)
	{
		if (i != 0u && face_refs[i].node == face_refs[i - 1u].node && face_refs[i].face.a == face_refs[i - 1u].face.a &&
			face_refs[i].face.b == face_refs[i - 1u].face.b && face_refs[i].face.c == face_refs[i - 1u].face.c)
			continue;
		scene->stitch_faces[write[face_refs[i].node]++] = face_refs[i].face;
	}
	scene->stitch_node_count = node_count;
	for (i = 0u; i < node_count; i++)
	{
		if (scene->stitch_nodes[i].copy_count > 1u)
			scene->stitch_shared_node_count++;
	}
	free(table);
	free(edges);
	free(face_refs);
	free(degree);
	free(write);
	return scene->stitch_shared_node_count > 0u;

fail:
	free(table);
	free(edges);
	free(face_refs);
	free(degree);
	free(write);
	free(scene->stock_stitch_ids);
	free(scene->stitch_nodes);
	free(scene->stitch_adjacency);
	free(scene->stitch_faces);
	scene->stock_stitch_ids = NULL;
	scene->stitch_nodes = NULL;
	scene->stitch_adjacency = NULL;
	scene->stitch_faces = NULL;
	scene->stitch_node_count = 0u;
	scene->stitch_adjacency_count = 0u;
	scene->stitch_face_count = 0u;
	scene->stitch_shared_node_count = 0u;
	return 0;
}

int silk_stitch_build(SilkSceneData *scene)
{
	if (scene == NULL)
		return 0;
	return silk_stitch_build_topology(scene);
}

void silk_stitch_end_patch(SilkSceneData *scene)
{
	uint32_t i;

	if (scene == NULL || scene->stitch_nodes == NULL)
		return;
	for (i = 0u; i < scene->stitch_node_count; i++)
	{
		scene->stitch_nodes[i].weight = 0.0f;
		scene->stitch_nodes[i].load_weight = 0.0f;
	}
	scene->stitch_patch_active = 0;
	scene->stitch_weights_dirty = 1;
}

int silk_stitch_begin_patch(SilkSceneData *scene, uint32_t particle_index, SilkVec3 contact)
{
	uint8_t *seen = NULL;
	uint32_t *queue = NULL;
	uint32_t head = 0u, tail = 0u, anchor;
	int result = 0;

	if (scene == NULL || scene->stock_stitch_ids == NULL || particle_index >= scene->stock_vertex_count ||
		scene->stitch_node_count == 0u || contact.y <= 2.72f)
		return 0;
	anchor = scene->stock_stitch_ids[particle_index];
	if (anchor == SILK_STITCH_INVALID || anchor >= scene->stitch_node_count)
		return 0;
	seen = (uint8_t *)calloc(scene->stitch_node_count, sizeof(*seen));
	queue = (uint32_t *)malloc((size_t)scene->stitch_node_count * sizeof(*queue));
	if (seen == NULL || queue == NULL)
		goto done;
	silk_stitch_end_patch(scene);
	queue[tail++] = anchor;
	seen[anchor] = 1u;
	while (head < tail)
	{
		uint32_t id = queue[head++];
		SilkStitchNode *node = &scene->stitch_nodes[id];
		const SilkParticle *sample = &scene->particles[node->representative];
		float dx = (sample->rest[0] - contact.x) / SILK_STITCH_PATCH_RADIUS_X;
		float dy = (sample->rest[1] - contact.y) / SILK_STITCH_PATCH_RADIUS_Y;
		float dz = (sample->rest[2] - contact.z) / SILK_STITCH_PATCH_RADIUS_X;
		float distance = sqrtf(dx * dx + dy * dy + dz * dz);
		uint32_t k;

		if (distance >= 1.0f)
			continue;
		if (sample->rest[1] < SILK_STITCH_PATCH_TOP)
		{
			float remain = 1.0f - distance;
			node->weight = powf(remain, 2.35f);
			node->load_weight = powf(remain, 1.35f);
		}
		for (k = 0u; k < node->adjacent_count; k++)
		{
			uint32_t other = scene->stitch_adjacency[node->adjacent_offset + k];
			if (!seen[other])
			{
				seen[other] = 1u;
				queue[tail++] = other;
			}
		}
	}
	scene->stitch_patch_active = 1;
	scene->stitch_weights_dirty = 1;
	result = 1;

done:
	free(seen);
	free(queue);
	return result;
}

void silk_stitch_destroy(SilkSceneData *scene)
{
	if (scene == NULL)
		return;
	free(scene->stock_stitch_ids);
	free(scene->stitch_nodes);
	free(scene->stitch_adjacency);
	free(scene->stitch_faces);
	scene->stock_stitch_ids = NULL;
	scene->stitch_nodes = NULL;
	scene->stitch_adjacency = NULL;
	scene->stitch_faces = NULL;
	scene->stitch_node_count = 0u;
	scene->stitch_adjacency_count = 0u;
	scene->stitch_face_count = 0u;
	scene->stitch_shared_node_count = 0u;
	scene->stitch_patch_active = 0;
	scene->stitch_weights_dirty = 0;
}
