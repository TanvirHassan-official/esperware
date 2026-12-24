#include <stddef.h>
#include <stdint.h>

typedef struct {
  int32_t min_x;
  int32_t min_y;
  int32_t min_z;
  int32_t max_x;
  int32_t max_y;
  int32_t max_z;
} Aabb;

typedef struct {
  Aabb bounds;
  int32_t left;
  int32_t right;
  int32_t prim_index;
} BvhNode;

typedef struct {
  BvhNode nodes[64];
  uint32_t count;
} BvhTree;

// Bounds ops, Morton keys, SAH cost, and explicit-stack queries contrast scalar, bit-interleave, and traversal lowering.
Aabb aabb_union(Aabb a, Aabb b) {
  Aabb out;
  out.min_x = a.min_x < b.min_x ? a.min_x : b.min_x;
  out.min_y = a.min_y < b.min_y ? a.min_y : b.min_y;
  out.min_z = a.min_z < b.min_z ? a.min_z : b.min_z;
  out.max_x = a.max_x > b.max_x ? a.max_x : b.max_x;
  out.max_y = a.max_y > b.max_y ? a.max_y : b.max_y;
  out.max_z = a.max_z > b.max_z ? a.max_z : b.max_z;
  return out;
}

uint64_t aabb_surface_area(Aabb b) {
  int64_t dx = (int64_t)b.max_x - (int64_t)b.min_x;
  int64_t dy = (int64_t)b.max_y - (int64_t)b.min_y;
  int64_t dz = (int64_t)b.max_z - (int64_t)b.min_z;
  uint64_t wx = dx > 0 ? (uint64_t)dx : 0;
  uint64_t wy = dy > 0 ? (uint64_t)dy : 0;
  uint64_t wz = dz > 0 ? (uint64_t)dz : 0;
  return wx * wy + wy * wz + wz * wx;
}

uint32_t aabb_longest_axis(Aabb b) {
  int64_t dx = (int64_t)b.max_x - (int64_t)b.min_x;
  int64_t dy = (int64_t)b.max_y - (int64_t)b.min_y;
  int64_t dz = (int64_t)b.max_z - (int64_t)b.min_z;
  if (dx >= dy && dx >= dz)
    return 0;
  if (dy >= dz)
    return 1;
  return 2;
}

int64_t aabb_centroid_coord(Aabb b, uint32_t axis) {
  switch (axis) {
  case 0:
    return (int64_t)b.min_x + (int64_t)b.max_x;
  case 1:
    return (int64_t)b.min_y + (int64_t)b.max_y;
  default:
    return (int64_t)b.min_z + (int64_t)b.max_z;
  }
}

uint32_t aabb_overlaps(Aabb a, Aabb b) {
  if (a.max_x < b.min_x || b.max_x < a.min_x)
    return 0;
  if (a.max_y < b.min_y || b.max_y < a.min_y)
    return 0;
  if (a.max_z < b.min_z || b.max_z < a.min_z)
    return 0;
  return 1;
}

uint32_t aabb_ray_hit(Aabb b, int32_t ox, int32_t oy, int32_t oz,
                      int32_t dx, int32_t dy, int32_t dz, int64_t max_t) {
  int32_t o[3] = {ox, oy, oz};
  int32_t d[3] = {dx, dy, dz};
  int32_t mn[3] = {b.min_x, b.min_y, b.min_z};
  int32_t mx[3] = {b.max_x, b.max_y, b.max_z};
  int64_t tmin = 0;
  int64_t tmax = max_t;
  for (uint32_t i = 0; i < 3; ++i) {
    if (d[i] == 0) {
      if (o[i] < mn[i] || o[i] > mx[i])
        return 0;
      continue;
    }
    int64_t t1 = ((int64_t)mn[i] - (int64_t)o[i]) / (int64_t)d[i];
    int64_t t2 = ((int64_t)mx[i] - (int64_t)o[i]) / (int64_t)d[i];
    if (t1 > t2) {
      int64_t tmp = t1;
      t1 = t2;
      t2 = tmp;
    }
    if (t1 > tmin)
      tmin = t1;
    if (t2 < tmax)
      tmax = t2;
    if (tmin > tmax)
      return 0;
  }
  return 1;
}

uint32_t morton_split_bits(uint32_t x) {
  x &= 0x000003ffu;
  x = (x | (x << 16)) & 0x030000ffu;
  x = (x | (x << 8)) & 0x0300f00fu;
  x = (x | (x << 4)) & 0x030c30c3u;
  x = (x | (x << 2)) & 0x09249249u;
  return x;
}

uint32_t morton_encode_3d(uint32_t x, uint32_t y, uint32_t z) {
  return morton_split_bits(x) | (morton_split_bits(y) << 1) |
         (morton_split_bits(z) << 2);
}

uint64_t bvh_sah_split_cost(const Aabb *items, uint32_t count, uint32_t split) {
  if (split == 0 || split >= count)
    return UINT64_MAX;
  Aabb left_box = items[0];
  for (uint32_t i = 1; i < split; ++i)
    left_box = aabb_union(left_box, items[i]);
  Aabb right_box = items[split];
  for (uint32_t i = split + 1; i < count; ++i)
    right_box = aabb_union(right_box, items[i]);
  uint64_t left_cost = (uint64_t)split * aabb_surface_area(left_box);
  uint64_t right_cost = (uint64_t)(count - split) * aabb_surface_area(right_box);
  return left_cost + right_cost;
}

uint32_t bvh_partition_midpoint(Aabb *items, uint32_t *indices, uint32_t count,
                                uint32_t axis, int64_t mid2) {
  uint32_t lo = 0;
  for (uint32_t i = 0; i < count; ++i) {
    if (aabb_centroid_coord(items[i], axis) < mid2) {
      Aabb tb = items[lo];
      uint32_t ti = indices[lo];
      items[lo] = items[i];
      indices[lo] = indices[i];
      items[i] = tb;
      indices[i] = ti;
      ++lo;
    }
  }
  return lo;
}

void bvh_refit_bottom_up(BvhTree *t, const Aabb *items) {
  for (uint32_t i = t->count; i > 0; --i) {
    uint32_t idx = i - 1;
    BvhNode *n = &t->nodes[idx];
    if (n->prim_index >= 0) {
      n->bounds = items[(uint32_t)n->prim_index];
    } else if (n->left >= 0 && n->right >= 0) {
      n->bounds = aabb_union(t->nodes[(uint32_t)n->left].bounds,
                             t->nodes[(uint32_t)n->right].bounds);
    }
  }
}

uint32_t bvh_query_aabb_stack(const BvhTree *t, uint32_t root, Aabb query) {
  uint32_t stack[64];
  uint32_t sp = 0;
  uint32_t hits = 0;
  if (root >= t->count)
    return 0;
  stack[sp++] = root;
  while (sp > 0) {
    const BvhNode *n = &t->nodes[stack[--sp]];
    if (!aabb_overlaps(n->bounds, query))
      continue;
    if (n->prim_index >= 0) {
      ++hits;
    } else {
      if (n->left >= 0 && sp < 64)
        stack[sp++] = (uint32_t)n->left;
      if (n->right >= 0 && sp < 64)
        stack[sp++] = (uint32_t)n->right;
    }
  }
  return hits;
}

uint32_t bvh_query_ray_stack(const BvhTree *t, uint32_t root, int32_t ox,
                             int32_t oy, int32_t oz, int32_t dx, int32_t dy,
                             int32_t dz, int64_t max_t) {
  uint32_t stack[64];
  uint32_t sp = 0;
  uint32_t hits = 0;
  if (root >= t->count)
    return 0;
  stack[sp++] = root;
  while (sp > 0) {
    const BvhNode *n = &t->nodes[stack[--sp]];
    if (!aabb_ray_hit(n->bounds, ox, oy, oz, dx, dy, dz, max_t))
      continue;
    if (n->prim_index >= 0) {
      ++hits;
    } else {
      if (n->left >= 0 && sp < 64)
        stack[sp++] = (uint32_t)n->left;
      if (n->right >= 0 && sp < 64)
        stack[sp++] = (uint32_t)n->right;
    }
  }
  return hits;
}

int main(int argc, char **argv) {
  Aabb items[16];
  uint32_t indices[16];
  BvhTree tree;
  int32_t base = (int32_t)(argc & 15) - 4;
  for (uint32_t i = 0; i < 16; ++i) {
    int32_t x = (int32_t)((i * 5u + (uint32_t)argc) & 31u) + base;
    int32_t y = (int32_t)((i * 9u + (uint32_t)argc * 3u) & 31u) + base;
    int32_t z = (int32_t)((i * 13u + (uint32_t)argc * 5u) & 31u) + base;
    items[i].min_x = x;
    items[i].min_y = y;
    items[i].min_z = z;
    items[i].max_x = x + (int32_t)((i & 3u) + 3u);
    items[i].max_y = y + (int32_t)(((i + 1u) & 3u) + 3u);
    items[i].max_z = z + (int32_t)(((i + 2u) & 3u) + 3u);
    indices[i] = i;
  }
  // Heap-indexed layout keeps parents before children for bottom-up refit.
  tree.count = 31;
  for (uint32_t i = 0; i < 15; ++i) {
    tree.nodes[i].left = (int32_t)(i * 2u + 1u);
    tree.nodes[i].right = (int32_t)(i * 2u + 2u);
    tree.nodes[i].prim_index = -1;
    tree.nodes[i].bounds = items[0];
  }
  for (uint32_t i = 0; i < 16; ++i) {
    tree.nodes[15 + i].left = -1;
    tree.nodes[15 + i].right = -1;
    tree.nodes[15 + i].prim_index = (int32_t)i;
    tree.nodes[15 + i].bounds = items[i];
  }
  bvh_refit_bottom_up(&tree, items);

  Aabb query = {base + 2, base + 2, base + 2, base + 22, base + 20, base + 24};
  uint64_t acc = 0;
  acc += aabb_surface_area(tree.nodes[0].bounds);
  acc += aabb_longest_axis(tree.nodes[0].bounds);
  acc += (uint64_t)(aabb_centroid_coord(tree.nodes[0].bounds, 1) & 0xff);
  acc += aabb_overlaps(tree.nodes[1].bounds, query);
  acc += aabb_ray_hit(tree.nodes[0].bounds, base, base, base, 1, 1, 1, 100);
  acc += morton_encode_3d((uint32_t)argc, (uint32_t)argc + 5u, (uint32_t)argc + 9u);
  acc += bvh_sah_split_cost(items, 16, 8);
  acc += bvh_query_aabb_stack(&tree, 0, query);
  acc += bvh_query_ray_stack(&tree, 0, base, base, base, 1, 1, 1, 100);
  acc += bvh_partition_midpoint(items, indices, 16, aabb_longest_axis(tree.nodes[0].bounds),
                                aabb_centroid_coord(tree.nodes[0].bounds, aabb_longest_axis(tree.nodes[0].bounds)));
  acc += indices[0] + indices[15];
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
