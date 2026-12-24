#include <stddef.h>
#include <stdint.h>

struct oct_point {
  uint32_t x;
  uint32_t y;
  uint32_t z;
  uint32_t value;
};

struct oct_node {
  uint32_t cx;
  uint32_t cy;
  uint32_t cz;
  uint32_t half;
  int32_t child[8];
  uint32_t count;
  uint32_t sum;
};

struct oct_box {
  uint32_t x0;
  uint32_t y0;
  uint32_t z0;
  uint32_t x1;
  uint32_t y1;
  uint32_t z1;
};

struct oct_pool {
  struct oct_node nodes[160];
  uint32_t size;
};

// Variants contrast branch vs branchless octant/overlap, loop vs recursion, and DFS vs BFS.
uint32_t oct_octant_branch(uint32_t x, uint32_t y, uint32_t z, uint32_t cx,
                           uint32_t cy, uint32_t cz) {
  uint32_t idx = 0u;
  if (x >= cx)
    idx |= 1u;
  if (y >= cy)
    idx |= 2u;
  if (z >= cz)
    idx |= 4u;
  return idx;
}

uint32_t oct_octant_branchless(uint32_t x, uint32_t y, uint32_t z, uint32_t cx,
                               uint32_t cy, uint32_t cz) {
  uint32_t bx = (uint32_t)(x >= cx);
  uint32_t by = (uint32_t)(y >= cy);
  uint32_t bz = (uint32_t)(z >= cz);
  return bx | (by << 1u) | (bz << 2u);
}

int32_t oct_node_alloc(struct oct_pool *pool, uint32_t cx, uint32_t cy,
                       uint32_t cz, uint32_t half) {
  if (pool->size >= 160u)
    return -1;
  uint32_t idx = pool->size++;
  struct oct_node *n = &pool->nodes[idx];
  n->cx = cx;
  n->cy = cy;
  n->cz = cz;
  n->half = half;
  for (size_t i = 0u; i < 8u; ++i)
    n->child[i] = -1;
  n->count = 0u;
  n->sum = 0u;
  return (int32_t)idx;
}

void oct_child_bounds(const struct oct_node *parent, uint32_t oct, uint32_t *cx,
                      uint32_t *cy, uint32_t *cz, uint32_t *half) {
  uint32_t h = parent->half >> 1u;
  uint32_t off = h > 0u ? h : 1u;
  *cx = (oct & 1u) ? parent->cx + off : parent->cx - off;
  *cy = (oct & 2u) ? parent->cy + off : parent->cy - off;
  *cz = (oct & 4u) ? parent->cz + off : parent->cz - off;
  *half = h;
}

int32_t oct_insert_iterative(struct oct_pool *pool, int32_t root,
                             struct oct_point pt, uint32_t max_depth) {
  int32_t cur = root;
  for (uint32_t depth = 0u; depth < max_depth && cur >= 0; ++depth) {
    struct oct_node *n = &pool->nodes[cur];
    n->count += 1u;
    n->sum += pt.value;
    if (n->half <= 1u)
      break;
    uint32_t o = oct_octant_branchless(pt.x, pt.y, pt.z, n->cx, n->cy, n->cz);
    if (n->child[o] < 0) {
      uint32_t ccx = 0u, ccy = 0u, ccz = 0u, chalf = 0u;
      oct_child_bounds(n, o, &ccx, &ccy, &ccz, &chalf);
      int32_t next = oct_node_alloc(pool, ccx, ccy, ccz, chalf);
      if (next < 0)
        return -1;
      pool->nodes[cur].child[o] = next;
    }
    cur = pool->nodes[cur].child[o];
  }
  return cur;
}

int32_t oct_insert_recursive(struct oct_pool *pool, int32_t node_idx,
                             struct oct_point pt, uint32_t depth_left) {
  if (node_idx < 0)
    return -1;
  struct oct_node *n = &pool->nodes[node_idx];
  n->count += 1u;
  n->sum += pt.value;
  if (depth_left == 0u || n->half <= 1u)
    return node_idx;
  uint32_t o = oct_octant_branch(pt.x, pt.y, pt.z, n->cx, n->cy, n->cz);
  int32_t child = n->child[o];
  if (child < 0) {
    uint32_t ccx = 0u, ccy = 0u, ccz = 0u, chalf = 0u;
    oct_child_bounds(n, o, &ccx, &ccy, &ccz, &chalf);
    child = oct_node_alloc(pool, ccx, ccy, ccz, chalf);
    if (child < 0)
      return -1;
    pool->nodes[node_idx].child[o] = child;
  }
  return oct_insert_recursive(pool, child, pt, depth_left - 1u);
}

int oct_box_overlaps_branch(const struct oct_node *n, struct oct_box b) {
  uint32_t nx0 = n->cx >= n->half ? n->cx - n->half : 0u;
  uint32_t ny0 = n->cy >= n->half ? n->cy - n->half : 0u;
  uint32_t nz0 = n->cz >= n->half ? n->cz - n->half : 0u;
  if (n->cx + n->half < b.x0 || nx0 > b.x1)
    return 0;
  if (n->cy + n->half < b.y0 || ny0 > b.y1)
    return 0;
  if (n->cz + n->half < b.z0 || nz0 > b.z1)
    return 0;
  return 1;
}

int oct_box_overlaps_branchless(const struct oct_node *n, struct oct_box b) {
  uint32_t nx0 = n->cx >= n->half ? n->cx - n->half : 0u;
  uint32_t ny0 = n->cy >= n->half ? n->cy - n->half : 0u;
  uint32_t nz0 = n->cz >= n->half ? n->cz - n->half : 0u;
  uint32_t ox = (uint32_t)((n->cx + n->half >= b.x0) & (nx0 <= b.x1));
  uint32_t oy = (uint32_t)((n->cy + n->half >= b.y0) & (ny0 <= b.y1));
  uint32_t oz = (uint32_t)((n->cz + n->half >= b.z0) & (nz0 <= b.z1));
  return (int)(ox & oy & oz);
}

uint32_t oct_query_sum_stack(const struct oct_pool *pool, int32_t root,
                             struct oct_box b) {
  int32_t stack[160];
  size_t top = 0u;
  uint32_t total = 0u;
  if (root >= 0)
    stack[top++] = root;
  while (top > 0u) {
    int32_t idx = stack[--top];
    const struct oct_node *n = &pool->nodes[idx];
    if (!oct_box_overlaps_branchless(n, b))
      continue;
    int32_t any = 0;
    for (size_t o = 0u; o < 8u; ++o) {
      if (n->child[o] >= 0) {
        if (top < 160u)
          stack[top++] = n->child[o];
        any = 1;
      }
    }
    if (!any)
      total += n->sum;
  }
  return total;
}

uint32_t oct_query_sum_queue(const struct oct_pool *pool, int32_t root,
                             struct oct_box b) {
  int32_t queue[160];
  size_t head = 0u, tail = 0u;
  uint32_t total = 0u;
  if (root >= 0)
    queue[tail++] = root;
  while (head < tail) {
    int32_t idx = queue[head++];
    const struct oct_node *n = &pool->nodes[idx];
    if (!oct_box_overlaps_branch(n, b))
      continue;
    int32_t any = 0;
    for (size_t o = 0u; o < 8u; ++o) {
      if (n->child[o] >= 0) {
        if (tail < 160u)
          queue[tail++] = n->child[o];
        any = 1;
      }
    }
    if (!any)
      total += n->sum;
  }
  return total;
}

uint32_t oct_query_sum_recursive(const struct oct_pool *pool, int32_t node_idx,
                                 struct oct_box b) {
  if (node_idx < 0)
    return 0u;
  const struct oct_node *n = &pool->nodes[node_idx];
  if (!oct_box_overlaps_branch(n, b))
    return 0u;
  uint32_t total = 0u;
  int32_t any = 0;
  for (size_t o = 0u; o < 8u; ++o) {
    if (n->child[o] >= 0) {
      total += oct_query_sum_recursive(pool, n->child[o], b);
      any = 1;
    }
  }
  return any ? total : n->sum;
}

static uint32_t oct_spread_bits_10(uint32_t v) {
  v &= 0x000003ffu;
  v = (v | (v << 16u)) & 0x030000ffu;
  v = (v | (v << 8u)) & 0x0300f00fu;
  v = (v | (v << 4u)) & 0x030c30c3u;
  v = (v | (v << 2u)) & 0x09249249u;
  return v;
}

uint32_t oct_morton_3d_interleave(uint32_t x, uint32_t y, uint32_t z) {
  return oct_spread_bits_10(x) | (oct_spread_bits_10(y) << 1u) |
         (oct_spread_bits_10(z) << 2u);
}

int main(int argc, char **argv) {
  struct oct_pool pool;
  pool.size = 0u;
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  int32_t root = oct_node_alloc(&pool, 16u, 16u, 16u, 16u);
  uint32_t acc = 0u;

  for (uint32_t i = 0u; i < 24u; ++i) {
    struct oct_point pt;
    pt.x = (seed * 5u + i * 7u) & 31u;
    pt.y = (seed * 11u + i * 3u) & 31u;
    pt.z = (seed * 13u + i * 9u) & 31u;
    pt.value = i + 2u + (seed & 3u);
    if ((i & 1u) == 0u)
      acc ^= (uint32_t)oct_insert_iterative(&pool, root, pt, 4u);
    else
      acc ^= (uint32_t)oct_insert_recursive(&pool, root, pt, 4u);
    acc += oct_octant_branch(pt.x, pt.y, pt.z, 16u, 16u, 16u);
    acc += oct_octant_branchless(pt.x, pt.y, pt.z, 16u, 16u, 16u);
    acc ^= oct_morton_3d_interleave(pt.x, pt.y, pt.z);
  }

  struct oct_box query;
  query.x0 = seed & 7u;
  query.y0 = (seed + 3u) & 7u;
  query.z0 = (seed + 5u) & 7u;
  query.x1 = query.x0 + 20u;
  query.y1 = query.y0 + 20u;
  query.z1 = query.z0 + 20u;

  acc += oct_query_sum_stack(&pool, root, query);
  acc += oct_query_sum_queue(&pool, root, query);
  acc += oct_query_sum_recursive(&pool, root, query);
  acc += (uint32_t)oct_box_overlaps_branch(&pool.nodes[0], query);
  acc += (uint32_t)oct_box_overlaps_branchless(&pool.nodes[0], query);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
