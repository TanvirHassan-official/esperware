#include <stddef.h>
#include <stdint.h>

struct qt_point {
  uint32_t x;
  uint32_t y;
  uint32_t value;
};

struct qt_node {
  uint32_t cx;
  uint32_t cy;
  uint32_t half;
  int32_t child[4];
  uint32_t count;
  uint32_t sum;
};

struct qt_rect {
  uint32_t x0;
  uint32_t y0;
  uint32_t x1;
  uint32_t y1;
};

struct qt_pool {
  struct qt_node nodes[128];
  uint32_t size;
};

// Variants contrast branch vs branchless tests, loop vs recursion, and DFS vs BFS.
uint32_t qt_quadrant_branch(uint32_t x, uint32_t y, uint32_t cx, uint32_t cy) {
  if (y < cy) {
    if (x < cx)
      return 0u;
    return 1u;
  }
  if (x < cx)
    return 2u;
  return 3u;
}

uint32_t qt_quadrant_branchless(uint32_t x, uint32_t y, uint32_t cx,
                                uint32_t cy) {
  uint32_t east = (uint32_t)(x >= cx);
  uint32_t south = (uint32_t)(y >= cy);
  return east | (south << 1u);
}

int32_t qt_node_alloc(struct qt_pool *pool, uint32_t cx, uint32_t cy,
                      uint32_t half) {
  if (pool->size >= 128u)
    return -1;
  uint32_t idx = pool->size++;
  struct qt_node *n = &pool->nodes[idx];
  n->cx = cx;
  n->cy = cy;
  n->half = half;
  n->child[0] = -1;
  n->child[1] = -1;
  n->child[2] = -1;
  n->child[3] = -1;
  n->count = 0u;
  n->sum = 0u;
  return (int32_t)idx;
}

void qt_child_bounds(const struct qt_node *parent, uint32_t quad, uint32_t *cx,
                     uint32_t *cy, uint32_t *half) {
  uint32_t h = parent->half >> 1u;
  uint32_t offset = h > 0u ? h : 1u;
  *cx = (quad & 1u) ? parent->cx + offset : parent->cx - offset;
  *cy = (quad & 2u) ? parent->cy + offset : parent->cy - offset;
  *half = h;
}

int32_t qt_insert_iterative(struct qt_pool *pool, int32_t root,
                            struct qt_point pt, uint32_t max_depth) {
  int32_t cur = root;
  for (uint32_t depth = 0u; depth < max_depth && cur >= 0; ++depth) {
    struct qt_node *n = &pool->nodes[cur];
    n->count += 1u;
    n->sum += pt.value;
    if (n->half <= 1u)
      break;
    uint32_t q = qt_quadrant_branchless(pt.x, pt.y, n->cx, n->cy);
    if (n->child[q] < 0) {
      uint32_t ccx = 0u, ccy = 0u, chalf = 0u;
      qt_child_bounds(n, q, &ccx, &ccy, &chalf);
      int32_t next = qt_node_alloc(pool, ccx, ccy, chalf);
      if (next < 0)
        return -1;
      pool->nodes[cur].child[q] = next;
    }
    cur = pool->nodes[cur].child[q];
  }
  return cur;
}

int32_t qt_insert_recursive(struct qt_pool *pool, int32_t node_idx,
                            struct qt_point pt, uint32_t depth_left) {
  if (node_idx < 0)
    return -1;
  struct qt_node *n = &pool->nodes[node_idx];
  n->count += 1u;
  n->sum += pt.value;
  if (depth_left == 0u || n->half <= 1u)
    return node_idx;
  uint32_t q = qt_quadrant_branch(pt.x, pt.y, n->cx, n->cy);
  int32_t child = n->child[q];
  if (child < 0) {
    uint32_t ccx = 0u, ccy = 0u, chalf = 0u;
    qt_child_bounds(n, q, &ccx, &ccy, &chalf);
    child = qt_node_alloc(pool, ccx, ccy, chalf);
    if (child < 0)
      return -1;
    pool->nodes[node_idx].child[q] = child;
  }
  return qt_insert_recursive(pool, child, pt, depth_left - 1u);
}

int qt_rect_intersects_branch(const struct qt_node *n, struct qt_rect r) {
  uint32_t nx0 = n->cx >= n->half ? n->cx - n->half : 0u;
  uint32_t ny0 = n->cy >= n->half ? n->cy - n->half : 0u;
  uint32_t nx1 = n->cx + n->half;
  uint32_t ny1 = n->cy + n->half;
  if (nx1 < r.x0 || nx0 > r.x1)
    return 0;
  if (ny1 < r.y0 || ny0 > r.y1)
    return 0;
  return 1;
}

int qt_rect_intersects_branchless(const struct qt_node *n, struct qt_rect r) {
  uint32_t nx0 = n->cx >= n->half ? n->cx - n->half : 0u;
  uint32_t ny0 = n->cy >= n->half ? n->cy - n->half : 0u;
  uint32_t nx1 = n->cx + n->half;
  uint32_t ny1 = n->cy + n->half;
  return (int)((nx1 >= r.x0) & (nx0 <= r.x1) & (ny1 >= r.y0) & (ny0 <= r.y1));
}

uint32_t qt_query_sum_stack(const struct qt_pool *pool, int32_t root,
                            struct qt_rect r) {
  int32_t stack[128];
  size_t top = 0u;
  uint32_t total = 0u;
  if (root >= 0)
    stack[top++] = root;
  while (top > 0u) {
    int32_t idx = stack[--top];
    const struct qt_node *n = &pool->nodes[idx];
    if (!qt_rect_intersects_branchless(n, r))
      continue;
    int32_t any = 0;
    for (size_t q = 0u; q < 4u; ++q) {
      if (n->child[q] >= 0) {
        if (top < 128u)
          stack[top++] = n->child[q];
        any = 1;
      }
    }
    if (!any)
      total += n->sum;
  }
  return total;
}

uint32_t qt_query_sum_queue(const struct qt_pool *pool, int32_t root,
                            struct qt_rect r) {
  int32_t queue[128];
  size_t head = 0u, tail = 0u;
  uint32_t total = 0u;
  if (root >= 0)
    queue[tail++] = root;
  while (head < tail) {
    int32_t idx = queue[head++];
    const struct qt_node *n = &pool->nodes[idx];
    if (!qt_rect_intersects_branch(n, r))
      continue;
    int32_t any = 0;
    for (size_t q = 0u; q < 4u; ++q) {
      if (n->child[q] >= 0) {
        if (tail < 128u)
          queue[tail++] = n->child[q];
        any = 1;
      }
    }
    if (!any)
      total += n->sum;
  }
  return total;
}

uint32_t qt_query_sum_recursive(const struct qt_pool *pool, int32_t node_idx,
                                struct qt_rect r) {
  if (node_idx < 0)
    return 0u;
  const struct qt_node *n = &pool->nodes[node_idx];
  if (!qt_rect_intersects_branch(n, r))
    return 0u;
  uint32_t total = 0u;
  int32_t any = 0;
  for (size_t q = 0u; q < 4u; ++q) {
    if (n->child[q] >= 0) {
      total += qt_query_sum_recursive(pool, n->child[q], r);
      any = 1;
    }
  }
  return any ? total : n->sum;
}

uint32_t qt_morton_2d_interleave(uint32_t x, uint32_t y) {
  x &= 0xffffu;
  y &= 0xffffu;
  x = (x | (x << 8u)) & 0x00ff00ffu;
  x = (x | (x << 4u)) & 0x0f0f0f0fu;
  x = (x | (x << 2u)) & 0x33333333u;
  x = (x | (x << 1u)) & 0x55555555u;
  y = (y | (y << 8u)) & 0x00ff00ffu;
  y = (y | (y << 4u)) & 0x0f0f0f0fu;
  y = (y | (y << 2u)) & 0x33333333u;
  y = (y | (y << 1u)) & 0x55555555u;
  return x | (y << 1u);
}

int main(int argc, char **argv) {
  struct qt_pool pool;
  pool.size = 0u;
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  int32_t root = qt_node_alloc(&pool, 32u, 32u, 32u);
  uint32_t acc = 0u;

  for (uint32_t i = 0u; i < 24u; ++i) {
    struct qt_point pt;
    pt.x = (seed * 7u + i * 11u) & 63u;
    pt.y = (seed * 13u + i * 5u) & 63u;
    pt.value = i + 1u + (seed & 7u);
    if ((i & 1u) == 0u)
      acc ^= (uint32_t)qt_insert_iterative(&pool, root, pt, 4u);
    else
      acc ^= (uint32_t)qt_insert_recursive(&pool, root, pt, 4u);
    acc += qt_quadrant_branch(pt.x, pt.y, 32u, 32u);
    acc += qt_quadrant_branchless(pt.x, pt.y, 32u, 32u);
    acc ^= qt_morton_2d_interleave(pt.x, pt.y);
  }

  struct qt_rect query;
  query.x0 = seed & 15u;
  query.y0 = (seed + 5u) & 15u;
  query.x1 = query.x0 + 36u;
  query.y1 = query.y0 + 36u;

  acc += qt_query_sum_stack(&pool, root, query);
  acc += qt_query_sum_queue(&pool, root, query);
  acc += qt_query_sum_recursive(&pool, root, query);
  acc += (uint32_t)qt_rect_intersects_branch(&pool.nodes[0], query);
  acc += (uint32_t)qt_rect_intersects_branchless(&pool.nodes[0], query);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
