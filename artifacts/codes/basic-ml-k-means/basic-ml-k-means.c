#include <stddef.h>
#include <stdint.h>

struct point2d {
  int32_t x;
  int32_t y;
};

// Contrast: distance metrics, seeding, AoS/SoA/pointer/branchless/bounded assign, batch vs online update.
int64_t dist_l2_sq_aos(struct point2d a, struct point2d b) {
  int64_t dx = (int64_t)a.x - (int64_t)b.x;
  int64_t dy = (int64_t)a.y - (int64_t)b.y;
  return dx * dx + dy * dy;
}

int64_t dist_l1_branchless(struct point2d a, struct point2d b) {
  int64_t dx = (int64_t)a.x - (int64_t)b.x;
  int64_t dy = (int64_t)a.y - (int64_t)b.y;
  uint64_t mx = (uint64_t)0 - (uint64_t)(dx < 0);
  uint64_t my = (uint64_t)0 - (uint64_t)(dy < 0);
  uint64_t ax = ((uint64_t)dx ^ mx) - mx;
  uint64_t ay = ((uint64_t)dy ^ my) - my;
  return (int64_t)(ax + ay);
}

int64_t dist_chebyshev(struct point2d a, struct point2d b) {
  int64_t dx = (int64_t)a.x - (int64_t)b.x;
  int64_t dy = (int64_t)a.y - (int64_t)b.y;
  int64_t ax = dx < 0 ? -dx : dx;
  int64_t ay = dy < 0 ? -dy : dy;
  return ax > ay ? ax : ay;
}

void init_centroids_strided(const struct point2d *points, size_t count,
                            struct point2d *centroids, size_t k) {
  size_t step = count / k;
  for (size_t c = 0; c < k; ++c)
    centroids[c] = points[c * step];
}

size_t init_centroids_farthest(const struct point2d *points, size_t count,
                               struct point2d *centroids, size_t k,
                               size_t first_idx) {
  centroids[0] = points[first_idx % count];
  size_t chosen_sum = first_idx % count;
  for (size_t c = 1; c < k; ++c) {
    int64_t best_min = -1;
    size_t best_idx = 0;
    for (size_t i = 0; i < count; ++i) {
      int64_t min_d = INT64_MAX;
      for (size_t j = 0; j < c; ++j) {
        int64_t d = dist_l2_sq_aos(points[i], centroids[j]);
        if (d < min_d)
          min_d = d;
      }
      if (min_d > best_min) {
        best_min = min_d;
        best_idx = i;
      }
    }
    centroids[c] = points[best_idx];
    chosen_sum += best_idx;
  }
  return chosen_sum;
}

size_t assign_aos_l2(const struct point2d *points, size_t count,
                     const struct point2d *centroids, size_t k,
                     uint8_t *labels) {
  size_t changed = 0;
  for (size_t i = 0; i < count; ++i) {
    int64_t best_dist = INT64_MAX;
    uint8_t best_id = 0;
    for (size_t c = 0; c < k; ++c) {
      int64_t dist = dist_l2_sq_aos(points[i], centroids[c]);
      if (dist < best_dist) {
        best_dist = dist;
        best_id = (uint8_t)c;
      }
    }
    if (labels[i] != best_id) {
      labels[i] = best_id;
      ++changed;
    }
  }
  return changed;
}

size_t assign_soa_l1(const int32_t *xs, const int32_t *ys, size_t count,
                     const int32_t *cx, const int32_t *cy, size_t k,
                     uint8_t *labels) {
  size_t changed = 0;
  for (size_t i = 0; i < count; ++i) {
    int64_t best_dist = INT64_MAX;
    uint8_t best_id = 0;
    for (size_t c = 0; c < k; ++c) {
      int64_t dx = (int64_t)xs[i] - (int64_t)cx[c];
      int64_t dy = (int64_t)ys[i] - (int64_t)cy[c];
      int64_t dist = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
      if (dist < best_dist) {
        best_dist = dist;
        best_id = (uint8_t)c;
      }
    }
    changed += (size_t)(labels[i] != best_id);
    labels[i] = best_id;
  }
  return changed;
}

size_t assign_branchless_l2(const struct point2d *points, size_t count,
                            const struct point2d *centroids, size_t k,
                            uint8_t *labels) {
  size_t changed = 0;
  for (size_t i = 0; i < count; ++i) {
    int64_t best_dist = dist_l2_sq_aos(points[i], centroids[0]);
    uint8_t best_id = 0;
    for (size_t c = 1; c < k; ++c) {
      int64_t dist = dist_l2_sq_aos(points[i], centroids[c]);
      int better = dist < best_dist;
      best_dist = better ? dist : best_dist;
      best_id = better ? (uint8_t)c : best_id;
    }
    changed += (size_t)(labels[i] != best_id);
    labels[i] = best_id;
  }
  return changed;
}

size_t assign_pointer_walk_l2(const struct point2d *points, size_t count,
                              const struct point2d *centroids, size_t k,
                              uint8_t *labels) {
  size_t changed = 0;
  const struct point2d *p = points;
  const struct point2d *end = points + count;
  uint8_t *lbl = labels;
  while (p != end) {
    int64_t best_dist = INT64_MAX;
    uint8_t best_id = 0;
    const struct point2d *cp = centroids;
    for (size_t c = 0; c < k; ++c, ++cp) {
      int64_t dist = dist_l2_sq_aos(*p, *cp);
      if (dist < best_dist) {
        best_dist = dist;
        best_id = (uint8_t)c;
      }
    }
    changed += (size_t)(*lbl != best_id);
    *lbl++ = best_id;
    ++p;
  }
  return changed;
}

size_t assign_elkan_bounded(const struct point2d *points, size_t count,
                            const struct point2d *centroids, size_t k,
                            uint8_t *labels, int64_t *upper_bound) {
  int64_t min_half[8];
  for (size_t c = 0; c < k; ++c) {
    int64_t nearest = INT64_MAX;
    for (size_t o = 0; o < k; ++o) {
      if (o == c)
        continue;
      int64_t d = dist_l1_branchless(centroids[c], centroids[o]);
      if (d < nearest)
        nearest = d;
    }
    min_half[c] = nearest / 2;
  }
  size_t skipped = 0;
  for (size_t i = 0; i < count; ++i) {
    uint8_t cur = labels[i] < k ? labels[i] : 0;
    int64_t d_cur = dist_l1_branchless(points[i], centroids[cur]);
    upper_bound[i] = d_cur;
    if (d_cur <= min_half[cur]) {
      ++skipped;
      continue;
    }
    uint8_t best_id = cur;
    int64_t best_dist = d_cur;
    for (size_t c = 0; c < k; ++c) {
      int64_t d = dist_l1_branchless(points[i], centroids[c]);
      if (d < best_dist) {
        best_dist = d;
        best_id = (uint8_t)c;
      }
    }
    labels[i] = best_id;
    upper_bound[i] = best_dist;
  }
  return skipped;
}

size_t update_centroids_batch(const struct point2d *points, size_t count,
                              const uint8_t *labels, struct point2d *centroids,
                              size_t k) {
  int64_t sum_x[8] = {0};
  int64_t sum_y[8] = {0};
  size_t counts[8] = {0};
  for (size_t i = 0; i < count; ++i) {
    size_t c = labels[i];
    sum_x[c] += points[i].x;
    sum_y[c] += points[i].y;
    ++counts[c];
  }
  size_t moved = 0;
  for (size_t c = 0; c < k; ++c) {
    if (counts[c] == 0)
      continue;
    int32_t nx = (int32_t)(sum_x[c] / (int64_t)counts[c]);
    int32_t ny = (int32_t)(sum_y[c] / (int64_t)counts[c]);
    moved += (size_t)(nx != centroids[c].x || ny != centroids[c].y);
    centroids[c].x = nx;
    centroids[c].y = ny;
  }
  return moved;
}

size_t update_centroid_online(struct point2d point, struct point2d *centroids,
                              int64_t *sum_x, int64_t *sum_y, size_t *counts,
                              size_t k) {
  int64_t best_dist = INT64_MAX;
  size_t best_c = 0;
  for (size_t c = 0; c < k; ++c) {
    int64_t d = dist_l2_sq_aos(point, centroids[c]);
    if (d < best_dist) {
      best_dist = d;
      best_c = c;
    }
  }
  sum_x[best_c] += point.x;
  sum_y[best_c] += point.y;
  ++counts[best_c];
  centroids[best_c].x = (int32_t)(sum_x[best_c] / (int64_t)counts[best_c]);
  centroids[best_c].y = (int32_t)(sum_y[best_c] / (int64_t)counts[best_c]);
  return best_c;
}

int main(int argc, char **argv) {
  struct point2d points[64];
  int32_t xs[64];
  int32_t ys[64];
  struct point2d c_aos[4];
  struct point2d c_far[4];
  struct point2d c_bl[4];
  struct point2d c_ptr[4];
  struct point2d c_on[4];
  int32_t cx[4];
  int32_t cy[4];
  uint8_t l_aos[64];
  uint8_t l_soa[64];
  uint8_t l_bl[64];
  uint8_t l_ptr[64];
  uint8_t l_elk[64];
  int64_t bounds[64];
  int64_t sum_x[4] = {0};
  int64_t sum_y[4] = {0};
  size_t counts[4] = {0};
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < 64; ++i) {
    seed = seed * 1664525u + 1013904223u;
    int32_t px = (int32_t)((seed >> 16) & 0xffu) - 128;
    seed = seed * 1664525u + 1013904223u;
    int32_t py = (int32_t)((seed >> 16) & 0xffu) - 128;
    points[i].x = px;
    points[i].y = py;
    xs[i] = px;
    ys[i] = py;
    l_aos[i] = 0xffu;
    l_soa[i] = 0xffu;
    l_bl[i] = 0xffu;
    l_ptr[i] = 0xffu;
    l_elk[i] = 0;
    bounds[i] = 0;
  }

  init_centroids_strided(points, 64, c_aos, 4);
  size_t far_sum = init_centroids_farthest(points, 64, c_far, 4, (size_t)argc);
  for (size_t c = 0; c < 4; ++c) {
    c_bl[c] = c_far[c];
    c_ptr[c] = c_aos[c];
    c_on[c] = c_far[c];
    cx[c] = c_aos[c].x;
    cy[c] = c_aos[c].y;
    sum_x[c] = c_on[c].x;
    sum_y[c] = c_on[c].y;
    counts[c] = 1;
  }

  uint64_t digest = (uint64_t)far_sum;
  digest = digest * 31u + (uint64_t)dist_chebyshev(points[0], points[17]);
  digest = digest * 31u + (uint64_t)dist_l1_branchless(points[1], points[23]);

  for (size_t iter = 0; iter < 3; ++iter) {
    digest = digest * 31u + assign_aos_l2(points, 64, c_aos, 4, l_aos);
    digest = digest * 31u + update_centroids_batch(points, 64, l_aos, c_aos, 4);
    digest = digest * 31u + assign_soa_l1(xs, ys, 64, cx, cy, 4, l_soa);
    digest = digest * 31u + assign_branchless_l2(points, 64, c_bl, 4, l_bl);
    digest = digest * 31u + assign_pointer_walk_l2(points, 64, c_ptr, 4, l_ptr);
    digest = digest * 31u +
             assign_elkan_bounded(points, 64, c_far, 4, l_elk, bounds);
  }
  for (size_t i = 0; i < 64; ++i) {
    digest = digest * 31u +
             update_centroid_online(points[i], c_on, sum_x, sum_y, counts, 4);
    digest = digest * 31u + l_aos[i] + l_soa[i] + l_bl[i] + l_ptr[i] + l_elk[i];
  }
  for (size_t c = 0; c < 4; ++c)
    digest = digest * 31u + (uint32_t)c_aos[c].x + (uint32_t)c_on[c].y;
  return (int)(digest & 0x7fu) + (argv[0][0] == 0);
}
