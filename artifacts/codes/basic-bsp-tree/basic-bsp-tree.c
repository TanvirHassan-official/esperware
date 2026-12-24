#include <stddef.h>
#include <stdint.h>

struct bsp_plane {
  int32_t nx;
  int32_t ny;
  int32_t d;
};

struct bsp_point {
  int32_t x;
  int32_t y;
  uint32_t value;
};

struct bsp_node {
  struct bsp_plane plane;
  int32_t front;
  int32_t back;
  uint32_t count;
  uint32_t sum;
};

struct bsp_pool {
  struct bsp_node nodes[64];
  uint32_t size;
};

// Variants contrast branch vs branchless classification, loop vs recursion, and traversal order.
int64_t bsp_signed_dist(struct bsp_plane p, int32_t x, int32_t y) {
  return (int64_t)p.nx * (int64_t)x + (int64_t)p.ny * (int64_t)y + (int64_t)p.d;
}

int32_t bsp_classify_branch(struct bsp_plane p, int32_t x, int32_t y) {
  int64_t dist = bsp_signed_dist(p, x, y);
  if (dist > 0)
    return 1;
  if (dist < 0)
    return -1;
  return 0;
}

int32_t bsp_classify_branchless(struct bsp_plane p, int32_t x, int32_t y) {
  int64_t dist = bsp_signed_dist(p, x, y);
  return (int32_t)(dist > 0) - (int32_t)(dist < 0);
}

int32_t bsp_node_alloc(struct bsp_pool *pool, struct bsp_plane plane) {
  if (pool->size >= 64u)
    return -1;
  uint32_t idx = pool->size++;
  struct bsp_node *n = &pool->nodes[idx];
  n->plane = plane;
  n->front = -1;
  n->back = -1;
  n->count = 0u;
  n->sum = 0u;
  return (int32_t)idx;
}

int32_t bsp_insert_iterative(struct bsp_pool *pool, int32_t root,
                             struct bsp_point pt, struct bsp_plane leaf_plane) {
  int32_t cur = root;
  while (cur >= 0) {
    struct bsp_node *n = &pool->nodes[cur];
    n->count += 1u;
    n->sum += pt.value;
    int32_t side = bsp_classify_branchless(n->plane, pt.x, pt.y);
    int32_t next = side >= 0 ? n->front : n->back;
    if (next < 0) {
      int32_t created = bsp_node_alloc(pool, leaf_plane);
      if (created < 0)
        return -1;
      pool->nodes[created].count = 1u;
      pool->nodes[created].sum = pt.value;
      if (side >= 0)
        pool->nodes[cur].front = created;
      else
        pool->nodes[cur].back = created;
      return created;
    }
    cur = next;
  }
  return -1;
}

int32_t bsp_insert_recursive(struct bsp_pool *pool, int32_t node_idx,
                             struct bsp_point pt, struct bsp_plane leaf_plane) {
  if (node_idx < 0)
    return -1;
  struct bsp_node *n = &pool->nodes[node_idx];
  n->count += 1u;
  n->sum += pt.value;
  int32_t side = bsp_classify_branch(n->plane, pt.x, pt.y);
  int32_t next = side >= 0 ? n->front : n->back;
  if (next < 0) {
    int32_t created = bsp_node_alloc(pool, leaf_plane);
    if (created < 0)
      return -1;
    pool->nodes[created].count = 1u;
    pool->nodes[created].sum = pt.value;
    if (side >= 0)
      pool->nodes[node_idx].front = created;
    else
      pool->nodes[node_idx].back = created;
    return created;
  }
  return bsp_insert_recursive(pool, next, pt, leaf_plane);
}

uint32_t bsp_partition_score(struct bsp_plane plane,
                             const struct bsp_point *pts, size_t count) {
  uint32_t front = 0u, back = 0u, on = 0u;
  for (size_t i = 0u; i < count; ++i) {
    int32_t side = bsp_classify_branchless(plane, pts[i].x, pts[i].y);
    front += (uint32_t)(side > 0);
    back += (uint32_t)(side < 0);
    on += (uint32_t)(side == 0);
  }
  uint32_t diff = front > back ? front - back : back - front;
  return diff + on;
}

size_t bsp_select_split_plane(const struct bsp_plane *planes,
                              size_t plane_count, const struct bsp_point *pts,
                              size_t pt_count) {
  size_t best_idx = 0u;
  uint32_t best_score = UINT32_MAX;
  for (size_t i = 0u; i < plane_count; ++i) {
    uint32_t score = bsp_partition_score(planes[i], pts, pt_count);
    if (score < best_score) {
      best_score = score;
      best_idx = i;
    }
  }
  return best_idx;
}

uint32_t bsp_traverse_front_to_back(const struct bsp_pool *pool, int32_t root,
                                    int32_t vx, int32_t vy) {
  int32_t stack[64];
  size_t top = 0u;
  uint32_t acc = 0u;
  uint32_t rank = 1u;
  if (root >= 0)
    stack[top++] = root;
  while (top > 0u) {
    int32_t idx = stack[--top];
    const struct bsp_node *n = &pool->nodes[idx];
    int32_t side = bsp_classify_branchless(n->plane, vx, vy);
    int32_t near_c = side >= 0 ? n->front : n->back;
    int32_t far_c = side >= 0 ? n->back : n->front;
    acc += n->sum * rank++;
    if (far_c >= 0 && top < 64u)
      stack[top++] = far_c;
    if (near_c >= 0 && top < 64u)
      stack[top++] = near_c;
  }
  return acc;
}

uint32_t bsp_traverse_back_to_front(const struct bsp_pool *pool,
                                    int32_t node_idx, int32_t vx, int32_t vy,
                                    uint32_t *rank) {
  if (node_idx < 0)
    return 0u;
  const struct bsp_node *n = &pool->nodes[node_idx];
  int32_t side = bsp_classify_branch(n->plane, vx, vy);
  int32_t near_c = side >= 0 ? n->front : n->back;
  int32_t far_c = side >= 0 ? n->back : n->front;
  uint32_t acc = bsp_traverse_back_to_front(pool, far_c, vx, vy, rank);
  acc += n->sum * (*rank)++;
  acc += bsp_traverse_back_to_front(pool, near_c, vx, vy, rank);
  return acc;
}

uint32_t bsp_query_halfspace_sum(const struct bsp_pool *pool, int32_t root,
                                 int32_t qx, int32_t qy) {
  int32_t cur = root;
  uint32_t total = 0u;
  while (cur >= 0) {
    const struct bsp_node *n = &pool->nodes[cur];
    int32_t side = bsp_classify_branchless(n->plane, qx, qy);
    total += n->sum;
    cur = side >= 0 ? n->front : n->back;
  }
  return total;
}

int bsp_segment_crosses_plane(struct bsp_plane p, int32_t x0, int32_t y0,
                              int32_t x1, int32_t y1) {
  int32_t s0 = bsp_classify_branchless(p, x0, y0);
  int32_t s1 = bsp_classify_branchless(p, x1, y1);
  return (int)((s0 > 0 && s1 < 0) || (s0 < 0 && s1 > 0));
}

int main(int argc, char **argv) {
  struct bsp_pool pool;
  pool.size = 0u;
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];

  struct bsp_plane planes[6];
  for (size_t i = 0u; i < 6u; ++i) {
    int32_t k = (int32_t)i;
    planes[i].nx = (i & 1u) ? 1 : -2 + k;
    planes[i].ny = (i & 1u) ? -1 + k : 2;
    planes[i].d = (int32_t)((seed + (uint32_t)i * 7u) & 31u) - 16;
  }

  struct bsp_point pts[24];
  for (size_t i = 0u; i < 24u; ++i) {
    pts[i].x = (int32_t)((seed * 5u + (uint32_t)i * 9u) & 63u) - 32;
    pts[i].y = (int32_t)((seed * 11u + (uint32_t)i * 7u) & 63u) - 32;
    pts[i].value = (uint32_t)i + 1u + (seed & 3u);
  }

  size_t split = bsp_select_split_plane(planes, 6u, pts, 24u);
  int32_t root = bsp_node_alloc(&pool, planes[split]);
  uint32_t acc = (uint32_t)split;

  for (size_t i = 0u; i < 24u; ++i) {
    struct bsp_plane lp = planes[(i + split) % 6u];
    if ((i & 1u) == 0u)
      acc ^= (uint32_t)bsp_insert_iterative(&pool, root, pts[i], lp);
    else
      acc ^= (uint32_t)bsp_insert_recursive(&pool, root, pts[i], lp);
    acc += (uint32_t)(bsp_classify_branch(lp, pts[i].x, pts[i].y) + 2);
    acc += (uint32_t)(bsp_classify_branchless(lp, pts[i].x, pts[i].y) + 2);
  }

  int32_t vx = (int32_t)(seed & 31u) - 16;
  int32_t vy = (int32_t)((seed * 3u) & 31u) - 16;
  uint32_t rank = 1u;
  acc += bsp_traverse_front_to_back(&pool, root, vx, vy);
  acc += bsp_traverse_back_to_front(&pool, root, vx, vy, &rank);
  acc += bsp_query_halfspace_sum(&pool, root, vx, vy);
  acc += (uint32_t)bsp_segment_crosses_plane(planes[0], vx, vy, -vx, -vy);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
