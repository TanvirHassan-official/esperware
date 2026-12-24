#include <stddef.h>
#include <stdint.h>

typedef struct {
  int32_t x;
  int32_t y;
  int32_t z;
} Point3;

typedef struct {
  Point3 pt;
  int32_t left;
  int32_t right;
  uint8_t axis;
} KdNode;

// Integer-index pool nodes avoid heap pointers; axis chooses the split plane.
uint64_t dist_l2_sq_3d(Point3 a, Point3 b) {
  int64_t dx = (int64_t)a.x - (int64_t)b.x;
  int64_t dy = (int64_t)a.y - (int64_t)b.y;
  int64_t dz = (int64_t)a.z - (int64_t)b.z;
  return (uint64_t)(dx * dx + dy * dy + dz * dz);
}

uint64_t dist_l1_3d(Point3 a, Point3 b) {
  int64_t dx = (int64_t)a.x - (int64_t)b.x;
  int64_t dy = (int64_t)a.y - (int64_t)b.y;
  int64_t dz = (int64_t)a.z - (int64_t)b.z;
  uint64_t adx = dx < 0 ? (uint64_t)(-dx) : (uint64_t)dx;
  uint64_t ady = dy < 0 ? (uint64_t)(-dy) : (uint64_t)dy;
  uint64_t adz = dz < 0 ? (uint64_t)(-dz) : (uint64_t)dz;
  return adx + ady + adz;
}

uint64_t dist_chebyshev_3d(Point3 a, Point3 b) {
  int64_t dx = (int64_t)a.x - (int64_t)b.x;
  int64_t dy = (int64_t)a.y - (int64_t)b.y;
  int64_t dz = (int64_t)a.z - (int64_t)b.z;
  uint64_t adx = dx < 0 ? (uint64_t)(-dx) : (uint64_t)dx;
  uint64_t ady = dy < 0 ? (uint64_t)(-dy) : (uint64_t)dy;
  uint64_t adz = dz < 0 ? (uint64_t)(-dz) : (uint64_t)dz;
  uint64_t m = adx > ady ? adx : ady;
  return adz > m ? adz : m;
}

int32_t kd_axis_coord_switch(Point3 p, uint8_t axis) {
  switch (axis) {
  case 0:
    return p.x;
  case 1:
    return p.y;
  default:
    return p.z;
  }
}

uint8_t kd_widest_axis_3d(const Point3 *pts, const int32_t *idx, size_t lo,
                          size_t hi) {
  Point3 p0 = pts[idx[lo]];
  int32_t minx = p0.x, maxx = p0.x;
  int32_t miny = p0.y, maxy = p0.y;
  int32_t minz = p0.z, maxz = p0.z;
  for (size_t i = lo + 1; i < hi; ++i) {
    Point3 p = pts[idx[i]];
    if (p.x < minx)
      minx = p.x;
    if (p.x > maxx)
      maxx = p.x;
    if (p.y < miny)
      miny = p.y;
    if (p.y > maxy)
      maxy = p.y;
    if (p.z < minz)
      minz = p.z;
    if (p.z > maxz)
      maxz = p.z;
  }
  int64_t sx = (int64_t)maxx - (int64_t)minx;
  int64_t sy = (int64_t)maxy - (int64_t)miny;
  int64_t sz = (int64_t)maxz - (int64_t)minz;
  if (sx >= sy && sx >= sz)
    return 0;
  return sy >= sz ? 1 : 2;
}

size_t kd_partition_indices(const Point3 *pts, int32_t *idx, size_t lo,
                            size_t hi, size_t pivot_pos, uint8_t axis) {
  int32_t pivot_idx = idx[pivot_pos];
  int32_t pivot_val = kd_axis_coord_switch(pts[pivot_idx], axis);
  idx[pivot_pos] = idx[hi - 1];
  idx[hi - 1] = pivot_idx;
  size_t store = lo;
  for (size_t i = lo; i < hi - 1; ++i) {
    if (kd_axis_coord_switch(pts[idx[i]], axis) < pivot_val) {
      int32_t tmp = idx[store];
      idx[store] = idx[i];
      idx[i] = tmp;
      ++store;
    }
  }
  idx[hi - 1] = idx[store];
  idx[store] = pivot_idx;
  return store;
}

void kd_select_median_index(const Point3 *pts, int32_t *idx, size_t lo,
                            size_t hi, size_t target, uint8_t axis) {
  while (hi - lo > 1) {
    size_t mid = lo + ((hi - lo) >> 1);
    size_t pos = kd_partition_indices(pts, idx, lo, hi, mid, axis);
    if (pos == target)
      return;
    if (target < pos)
      hi = pos;
    else
      lo = pos + 1;
  }
}

int32_t kd_build_balanced_recursive(const Point3 *pts, int32_t *idx, size_t lo,
                                    size_t hi, uint8_t depth, KdNode *pool,
                                    int32_t *pool_len) {
  if (lo >= hi)
    return -1;
  uint8_t axis = (uint8_t)(depth % 3u);
  size_t mid = lo + ((hi - lo) >> 1);
  kd_select_median_index(pts, idx, lo, hi, mid, axis);
  int32_t node_id = (*pool_len)++;
  pool[node_id].pt = pts[idx[mid]];
  pool[node_id].axis = axis;
  pool[node_id].left = kd_build_balanced_recursive(
      pts, idx, lo, mid, (uint8_t)(depth + 1u), pool, pool_len);
  pool[node_id].right = kd_build_balanced_recursive(
      pts, idx, mid + 1, hi, (uint8_t)(depth + 1u), pool, pool_len);
  return node_id;
}

int32_t kd_insert_iterative(KdNode *pool, int32_t root, int32_t node_id) {
  pool[node_id].left = -1;
  pool[node_id].right = -1;
  if (root < 0) {
    pool[node_id].axis = 0;
    return node_id;
  }
  int32_t cur = root;
  for (;;) {
    uint8_t axis = pool[cur].axis;
    int32_t pv = kd_axis_coord_switch(pool[node_id].pt, axis);
    int32_t cv = kd_axis_coord_switch(pool[cur].pt, axis);
    int32_t *slot = pv < cv ? &pool[cur].left : &pool[cur].right;
    if (*slot < 0) {
      pool[node_id].axis = (uint8_t)((axis + 1u) % 3u);
      *slot = node_id;
      return root;
    }
    cur = *slot;
  }
}

size_t kd_nearest_linear_l2(const Point3 *pts, size_t n, Point3 query) {
  size_t best_idx = 0;
  uint64_t best_d = UINT64_MAX;
  for (size_t i = 0; i < n; ++i) {
    uint64_t d = dist_l2_sq_3d(pts[i], query);
    if (d < best_d) {
      best_d = d;
      best_idx = i;
    }
  }
  return best_idx;
}

size_t kd_nearest_linear_soa_l1(const int32_t *xs, const int32_t *ys,
                                const int32_t *zs, size_t n, Point3 query) {
  size_t best_idx = 0;
  uint64_t best_d = UINT64_MAX;
  for (size_t i = 0; i < n; ++i) {
    Point3 p = {xs[i], ys[i], zs[i]};
    uint64_t d = dist_l1_3d(p, query);
    if (d < best_d) {
      best_d = d;
      best_idx = i;
    }
  }
  return best_idx;
}

uint64_t kd_nearest_stack_l2(const KdNode *pool, int32_t root, Point3 query) {
  if (root < 0)
    return UINT64_MAX;
  int32_t stack[64];
  size_t top = 0;
  stack[top++] = root;
  uint64_t best = UINT64_MAX;
  while (top > 0) {
    int32_t cur = stack[--top];
    uint64_t d = dist_l2_sq_3d(pool[cur].pt, query);
    if (d < best)
      best = d;
    int64_t diff =
        (int64_t)kd_axis_coord_switch(query, pool[cur].axis) -
        (int64_t)kd_axis_coord_switch(pool[cur].pt, pool[cur].axis);
    int32_t near_c = diff < 0 ? pool[cur].left : pool[cur].right;
    int32_t far_c = diff < 0 ? pool[cur].right : pool[cur].left;
    uint64_t plane_sq = (uint64_t)(diff * diff);
    if (far_c >= 0 && plane_sq < best && top < 64)
      stack[top++] = far_c;
    if (near_c >= 0 && top < 64)
      stack[top++] = near_c;
  }
  return best;
}

uint32_t kd_range_count_recursive(const KdNode *pool, int32_t idx, Point3 blo,
                                  Point3 bhi) {
  if (idx < 0)
    return 0;
  Point3 p = pool[idx].pt;
  uint32_t hit = (p.x >= blo.x && p.x <= bhi.x && p.y >= blo.y &&
                  p.y <= bhi.y && p.z >= blo.z && p.z <= bhi.z)
                     ? 1u
                     : 0u;
  uint8_t axis = pool[idx].axis;
  int32_t pv = kd_axis_coord_switch(p, axis);
  if (kd_axis_coord_switch(blo, axis) <= pv)
    hit += kd_range_count_recursive(pool, pool[idx].left, blo, bhi);
  if (kd_axis_coord_switch(bhi, axis) >= pv)
    hit += kd_range_count_recursive(pool, pool[idx].right, blo, bhi);
  return hit;
}

int main(int argc, char **argv) {
  enum { N = 32 };
  Point3 pts[N];
  int32_t xs[N], ys[N], zs[N];
  int32_t idx[N];
  KdNode bal_pool[N];
  KdNode iter_pool[N];

  uint32_t seed = (uint32_t)(argc > 0 ? argc : 1);
  if (argv[0][0])
    seed += (uint32_t)(unsigned char)argv[0][0];

  int32_t iter_root = -1;
  for (int32_t i = 0; i < N; ++i) {
    uint32_t u = (uint32_t)i;
    pts[i].x = (int32_t)((u * 13u + seed * 5u) & 0x3fu) - 32;
    pts[i].y = (int32_t)((u * 29u + seed * 3u) & 0x3fu) - 32;
    pts[i].z = (int32_t)((u * 17u + seed * 7u) & 0x3fu) - 32;
    xs[i] = pts[i].x;
    ys[i] = pts[i].y;
    zs[i] = pts[i].z;
    idx[i] = i;
    iter_pool[i].pt = pts[i];
    iter_root = kd_insert_iterative(iter_pool, iter_root, i);
  }

  uint8_t widest = kd_widest_axis_3d(pts, idx, 0, N);
  int32_t pool_len = 0;
  int32_t bal_root =
      kd_build_balanced_recursive(pts, idx, 0, N, 0, bal_pool, &pool_len);

  Point3 query = {(int32_t)(seed & 0x1fu) - 16,
                  (int32_t)((seed * 3u) & 0x1fu) - 16,
                  (int32_t)((seed * 7u) & 0x1fu) - 16};
  Point3 blo = {query.x - 10, query.y - 10, query.z - 10};
  Point3 bhi = {query.x + 10, query.y + 10, query.z + 10};

  uint64_t acc = widest;
  acc += dist_chebyshev_3d(pts[0], query);
  acc += kd_nearest_linear_l2(pts, N, query);
  acc += kd_nearest_linear_soa_l1(xs, ys, zs, N, query);
  acc += kd_nearest_stack_l2(bal_pool, bal_root, query);
  acc += kd_nearest_stack_l2(iter_pool, iter_root, query);
  acc += kd_range_count_recursive(bal_pool, bal_root, blo, bhi);

  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
