#include <stddef.h>
#include <stdint.h>

typedef struct {
  int32_t x;
  int32_t y;
} VpPoint;

typedef struct {
  VpPoint vantage;
  uint64_t radius;
  int32_t inner;
  int32_t outer;
  uint32_t point_index;
} VpNode;

typedef struct {
  VpNode nodes[64];
  uint32_t count;
} VpTree;

// Distance metrics, vantage selection, pruning predicates, and stack traversals contrast metric and branch lowering.
uint64_t vp_dist_l2_sq(VpPoint a, VpPoint b) {
  int64_t dx = (int64_t)a.x - (int64_t)b.x;
  int64_t dy = (int64_t)a.y - (int64_t)b.y;
  return (uint64_t)dx * (uint64_t)dx + (uint64_t)dy * (uint64_t)dy;
}

uint64_t vp_dist_l1(VpPoint a, VpPoint b) {
  int64_t dx = (int64_t)a.x - (int64_t)b.x;
  int64_t dy = (int64_t)a.y - (int64_t)b.y;
  uint64_t adx = dx < 0 ? (uint64_t)(-dx) : (uint64_t)dx;
  uint64_t ady = dy < 0 ? (uint64_t)(-dy) : (uint64_t)dy;
  return adx + ady;
}

uint64_t vp_dist_chebyshev(VpPoint a, VpPoint b) {
  int64_t dx = (int64_t)a.x - (int64_t)b.x;
  int64_t dy = (int64_t)a.y - (int64_t)b.y;
  uint64_t adx = dx < 0 ? (uint64_t)(-dx) : (uint64_t)dx;
  uint64_t ady = dy < 0 ? (uint64_t)(-dy) : (uint64_t)dy;
  return adx > ady ? adx : ady;
}

uint64_t vp_isqrt_u64(uint64_t x) {
  uint64_t res = 0;
  uint64_t bit = UINT64_C(1) << 62;
  while (bit > x)
    bit >>= 2;
  while (bit != 0) {
    if (x >= res + bit) {
      x -= res + bit;
      res = (res >> 1) + bit;
    } else {
      res >>= 1;
    }
    bit >>= 2;
  }
  return res;
}

uint32_t vp_select_spread_vantage(const VpPoint *pts, uint32_t count) {
  uint32_t best_idx = 0;
  uint64_t best_spread = 0;
  for (uint32_t i = 0; i < count; ++i) {
    uint64_t min_d = UINT64_MAX;
    uint64_t max_d = 0;
    for (uint32_t j = 0; j < count; ++j) {
      if (i == j)
        continue;
      uint64_t d = vp_dist_l1(pts[i], pts[j]);
      if (d < min_d)
        min_d = d;
      if (d > max_d)
        max_d = d;
    }
    uint64_t spread = max_d > min_d ? max_d - min_d : 0;
    if (spread > best_spread) {
      best_spread = spread;
      best_idx = i;
    }
  }
  return best_idx;
}

uint64_t vp_median_radius(const VpPoint *pts, uint32_t count, VpPoint vantage) {
  uint64_t dists[32];
  uint32_t n = count < 32 ? count : 32;
  if (n == 0)
    return 0;
  for (uint32_t i = 0; i < n; ++i)
    dists[i] = vp_dist_l1(pts[i], vantage);
  for (uint32_t i = 1; i < n; ++i) {
    uint64_t key = dists[i];
    uint32_t j = i;
    while (j > 0 && dists[j - 1] > key) {
      dists[j] = dists[j - 1];
      --j;
    }
    dists[j] = key;
  }
  return dists[n / 2];
}

uint32_t vp_partition_by_radius(VpPoint *pts, uint32_t *ids, uint32_t count,
                                VpPoint vantage, uint64_t radius) {
  uint32_t lo = 0;
  for (uint32_t i = 0; i < count; ++i) {
    if (vp_dist_l1(pts[i], vantage) <= radius) {
      VpPoint tp = pts[lo];
      uint32_t ti = ids[lo];
      pts[lo] = pts[i];
      ids[lo] = ids[i];
      pts[i] = tp;
      ids[i] = ti;
      ++lo;
    }
  }
  return lo;
}

uint32_t vp_can_prune_inner(uint64_t dist, uint64_t radius, uint64_t query_r) {
  return dist > radius && (dist - radius) > query_r;
}

uint32_t vp_can_prune_outer(uint64_t dist, uint64_t radius, uint64_t query_r) {
  return dist < radius && (radius - dist) > query_r;
}

uint32_t vp_range_search_l1_stack(const VpTree *t, uint32_t root,
                                  VpPoint query, uint64_t query_r) {
  uint32_t stack[64];
  uint32_t sp = 0;
  uint32_t hits = 0;
  if (root >= t->count)
    return 0;
  stack[sp++] = root;
  while (sp > 0) {
    const VpNode *n = &t->nodes[stack[--sp]];
    uint64_t d = vp_dist_l1(query, n->vantage);
    if (d <= query_r)
      ++hits;
    if (n->inner >= 0 && !vp_can_prune_inner(d, n->radius, query_r) && sp < 64)
      stack[sp++] = (uint32_t)n->inner;
    if (n->outer >= 0 && !vp_can_prune_outer(d, n->radius, query_r) && sp < 64)
      stack[sp++] = (uint32_t)n->outer;
  }
  return hits;
}

uint32_t vp_range_search_l2_stack(const VpTree *t, uint32_t root,
                                  VpPoint query, uint64_t query_r) {
  uint32_t stack[64];
  uint32_t sp = 0;
  uint32_t hits = 0;
  if (root >= t->count)
    return 0;
  stack[sp++] = root;
  while (sp > 0) {
    const VpNode *n = &t->nodes[stack[--sp]];
    uint64_t d = vp_isqrt_u64(vp_dist_l2_sq(query, n->vantage));
    if (d <= query_r)
      ++hits;
    if (n->inner >= 0 && !vp_can_prune_inner(d, n->radius, query_r) && sp < 64)
      stack[sp++] = (uint32_t)n->inner;
    if (n->outer >= 0 && !vp_can_prune_outer(d, n->radius, query_r) && sp < 64)
      stack[sp++] = (uint32_t)n->outer;
  }
  return hits;
}

uint64_t vp_nn_search_l1_stack(const VpTree *t, uint32_t root, VpPoint query) {
  uint32_t stack[64];
  uint32_t sp = 0;
  uint64_t best = UINT64_MAX;
  if (root >= t->count)
    return best;
  stack[sp++] = root;
  while (sp > 0) {
    const VpNode *n = &t->nodes[stack[--sp]];
    uint64_t d = vp_dist_l1(query, n->vantage);
    if (d < best)
      best = d;
    if (n->inner >= 0 && !vp_can_prune_inner(d, n->radius, best) && sp < 64)
      stack[sp++] = (uint32_t)n->inner;
    if (n->outer >= 0 && !vp_can_prune_outer(d, n->radius, best) && sp < 64)
      stack[sp++] = (uint32_t)n->outer;
  }
  return best;
}

int main(int argc, char **argv) {
  VpPoint pts[16];
  uint32_t ids[16];
  VpTree tree;
  int32_t base = (int32_t)(argc & 15) - 6;
  for (uint32_t i = 0; i < 16; ++i) {
    pts[i].x = (int32_t)((i * 7u + (uint32_t)argc * 3u) & 31u) + base;
    pts[i].y = (int32_t)((i * 13u + (uint32_t)argc * 5u) & 31u) + base;
    ids[i] = i;
  }
  uint32_t root_vp = vp_select_spread_vantage(pts, 16);
  uint64_t root_r = vp_median_radius(pts, 16, pts[root_vp]);
  tree.count = 15;
  for (uint32_t i = 0; i < 15; ++i) {
    tree.nodes[i].vantage = pts[i];
    tree.nodes[i].radius = vp_median_radius(pts, 16, pts[i]);
    tree.nodes[i].inner = (i * 2u + 1u < 15u) ? (int32_t)(i * 2u + 1u) : -1;
    tree.nodes[i].outer = (i * 2u + 2u < 15u) ? (int32_t)(i * 2u + 2u) : -1;
    tree.nodes[i].point_index = i;
  }
  VpPoint query = {base + 12, base + 14};
  uint64_t acc = 0;
  acc += vp_dist_l2_sq(pts[0], query);
  acc += vp_dist_l1(pts[0], query);
  acc += vp_dist_chebyshev(pts[0], query);
  acc += vp_isqrt_u64(vp_dist_l2_sq(pts[1], query));
  acc += root_vp;
  acc += root_r;
  acc += vp_partition_by_radius(pts, ids, 16, pts[root_vp], root_r);
  acc += ids[0] + ids[15];
  acc += vp_can_prune_inner(20, 8, 5);
  acc += vp_can_prune_outer(2, 10, 4);
  acc += vp_range_search_l1_stack(&tree, 0, query, 12);
  acc += vp_range_search_l2_stack(&tree, 0, query, 10);
  acc += vp_nn_search_l1_stack(&tree, 0, query);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
