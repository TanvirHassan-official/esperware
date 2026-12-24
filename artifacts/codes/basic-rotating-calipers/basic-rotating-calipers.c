#include <stddef.h>
#include <stdint.h>

typedef struct {
  int32_t x;
  int32_t y;
} Point2i;

// Contrasts brute force, two-pointer calipers, SoA, and oriented bounds.
int64_t calipers_cross_edge(const Point2i *hull, size_t n, size_t i, size_t j) {
  size_t next = (i + 1 == n) ? 0 : i + 1;
  int64_t ex = (int64_t)(hull[next].x - hull[i].x);
  int64_t ey = (int64_t)(hull[next].y - hull[i].y);
  int64_t px = (int64_t)(hull[j].x - hull[i].x);
  int64_t py = (int64_t)(hull[j].y - hull[i].y);
  int64_t c = ex * py - ey * px;
  return c < 0 ? -c : c;
}

uint64_t calipers_diameter2_brute(const Point2i *hull, size_t n) {
  uint64_t best = 0;
  for (size_t i = 0; i < n; ++i) {
    for (size_t j = i + 1; j < n; ++j) {
      int64_t dx = (int64_t)(hull[i].x - hull[j].x);
      int64_t dy = (int64_t)(hull[i].y - hull[j].y);
      uint64_t d2 = (uint64_t)(dx * dx + dy * dy);
      if (d2 > best)
        best = d2;
    }
  }
  return best;
}

uint64_t calipers_diameter2_two_ptr(const Point2i *hull, size_t n) {
  if (n < 2)
    return 0;
  uint64_t best = 0;
  size_t j = 1;
  for (size_t i = 0; i < n; ++i) {
    size_t ni = (i + 1 == n) ? 0 : i + 1;
    while (calipers_cross_edge(hull, n, i, (j + 1 == n) ? 0 : j + 1) >
           calipers_cross_edge(hull, n, i, j)) {
      j = (j + 1 == n) ? 0 : j + 1;
    }
    int64_t dx0 = (int64_t)(hull[i].x - hull[j].x);
    int64_t dy0 = (int64_t)(hull[i].y - hull[j].y);
    uint64_t d0 = (uint64_t)(dx0 * dx0 + dy0 * dy0);
    int64_t dx1 = (int64_t)(hull[ni].x - hull[j].x);
    int64_t dy1 = (int64_t)(hull[ni].y - hull[j].y);
    uint64_t d1 = (uint64_t)(dx1 * dx1 + dy1 * dy1);
    if (d0 > best)
      best = d0;
    if (d1 > best)
      best = d1;
  }
  return best;
}

uint64_t calipers_diameter2_soa(const int32_t *xs, const int32_t *ys,
                                size_t n) {
  if (n < 2)
    return 0;
  uint64_t best = 0;
  size_t j = 1;
  for (size_t i = 0; i < n; ++i) {
    size_t ni = (i + 1 == n) ? 0 : i + 1;
    int64_t ex = (int64_t)(xs[ni] - xs[i]);
    int64_t ey = (int64_t)(ys[ni] - ys[i]);
    for (;;) {
      size_t nj = (j + 1 == n) ? 0 : j + 1;
      int64_t c0 = ex * (int64_t)(ys[j] - ys[i]) -
                   ey * (int64_t)(xs[j] - xs[i]);
      int64_t c1 = ex * (int64_t)(ys[nj] - ys[i]) -
                   ey * (int64_t)(xs[nj] - xs[i]);
      if ((c1 < 0 ? -c1 : c1) <= (c0 < 0 ? -c0 : c0))
        break;
      j = nj;
    }
    int64_t dx = (int64_t)(xs[i] - xs[j]);
    int64_t dy = (int64_t)(ys[i] - ys[j]);
    uint64_t d2 = (uint64_t)(dx * dx + dy * dy);
    if (d2 > best)
      best = d2;
  }
  return best;
}

size_t calipers_farthest_index(const Point2i *hull, size_t n) {
  size_t best_idx = 0;
  uint64_t best_d2 = 0;
  for (size_t i = 1; i < n; ++i) {
    int64_t dx = (int64_t)(hull[i].x - hull[0].x);
    int64_t dy = (int64_t)(hull[i].y - hull[0].y);
    uint64_t d2 = (uint64_t)(dx * dx + dy * dy);
    if (d2 > best_d2) {
      best_d2 = d2;
      best_idx = i;
    }
  }
  return best_idx;
}

uint64_t calipers_bbox_aabb_area(const Point2i *hull, size_t n) {
  if (n == 0)
    return 0;
  int32_t minx = hull[0].x;
  int32_t maxx = hull[0].x;
  int32_t miny = hull[0].y;
  int32_t maxy = hull[0].y;
  for (size_t i = 1; i < n; ++i) {
    if (hull[i].x < minx)
      minx = hull[i].x;
    if (hull[i].x > maxx)
      maxx = hull[i].x;
    if (hull[i].y < miny)
      miny = hull[i].y;
    if (hull[i].y > maxy)
      maxy = hull[i].y;
  }
  return (uint64_t)(maxx - minx) * (uint64_t)(maxy - miny);
}

uint64_t calipers_width2_scaled(const Point2i *hull, size_t n) {
  if (n < 3)
    return 0;
  uint64_t best_c2 = 0;
  uint64_t best_l2 = 1;
  int have = 0;
  size_t j = 1;
  for (size_t i = 0; i < n; ++i) {
    size_t ni = (i + 1 == n) ? 0 : i + 1;
    while (calipers_cross_edge(hull, n, i, (j + 1 == n) ? 0 : j + 1) >
           calipers_cross_edge(hull, n, i, j)) {
      j = (j + 1 == n) ? 0 : j + 1;
    }
    int64_t ex = (int64_t)(hull[ni].x - hull[i].x);
    int64_t ey = (int64_t)(hull[ni].y - hull[i].y);
    uint64_t l2 = (uint64_t)(ex * ex + ey * ey);
    if (l2 == 0)
      continue;
    uint64_t c = (uint64_t)calipers_cross_edge(hull, n, i, j);
    uint64_t c2 = c * c;
    if (!have || c2 * best_l2 < best_c2 * l2) {
      best_c2 = c2;
      best_l2 = l2;
      have = 1;
    }
  }
  return have ? best_c2 / best_l2 : 0;
}

uint64_t calipers_min_rect_area_int(const Point2i *hull, size_t n) {
  if (n < 3)
    return 0;
  uint64_t best = UINT64_MAX;
  for (size_t i = 0; i < n; ++i) {
    size_t ni = (i + 1 == n) ? 0 : i + 1;
    int64_t ex = (int64_t)(hull[ni].x - hull[i].x);
    int64_t ey = (int64_t)(hull[ni].y - hull[i].y);
    uint64_t l2 = (uint64_t)(ex * ex + ey * ey);
    if (l2 == 0)
      continue;
    int64_t min_d = 0, max_d = 0, max_c = 0;
    for (size_t k = 0; k < n; ++k) {
      int64_t px = (int64_t)(hull[k].x - hull[i].x);
      int64_t py = (int64_t)(hull[k].y - hull[i].y);
      int64_t dot = ex * px + ey * py;
      int64_t c = ex * py - ey * px;
      if (c < 0)
        c = -c;
      if (dot < min_d)
        min_d = dot;
      if (dot > max_d)
        max_d = dot;
      if (c > max_c)
        max_c = c;
    }
    uint64_t area = ((uint64_t)(max_d - min_d) * (uint64_t)max_c) / l2;
    if (area < best)
      best = area;
  }
  return best == UINT64_MAX ? 0 : best;
}

int64_t calipers_max_triangle_area2(const Point2i *hull, size_t n) {
  if (n < 3)
    return 0;
  int64_t best = 0;
  for (size_t i = 0; i < n; ++i) {
    size_t k = (i + 2) % n;
    for (size_t j = (i + 1) % n; j != i; j = (j + 1 == n) ? 0 : j + 1) {
      int64_t jx = (int64_t)(hull[j].x - hull[i].x);
      int64_t jy = (int64_t)(hull[j].y - hull[i].y);
      int64_t c0 = jx * (int64_t)(hull[k].y - hull[i].y) -
                   jy * (int64_t)(hull[k].x - hull[i].x);
      if (c0 < 0)
        c0 = -c0;
      for (;;) {
        size_t nk = (k + 1 == n) ? 0 : k + 1;
        int64_t c1 = jx * (int64_t)(hull[nk].y - hull[i].y) -
                     jy * (int64_t)(hull[nk].x - hull[i].x);
        if (c1 < 0)
          c1 = -c1;
        if (c1 <= c0)
          break;
        c0 = c1;
        k = nk;
      }
      if (c0 > best)
        best = c0;
    }
  }
  return best;
}

uint64_t calipers_min_span_proj(const Point2i *hull, size_t n) {
  if (n < 3)
    return 0;
  uint64_t best = UINT64_MAX;
  for (size_t i = 0; i < n; ++i) {
    size_t ni = (i + 1 == n) ? 0 : i + 1;
    int64_t ex = (int64_t)(hull[ni].x - hull[i].x);
    int64_t ey = (int64_t)(hull[ni].y - hull[i].y);
    int64_t min_d = 0;
    int64_t max_d = 0;
    for (size_t k = 0; k < n; ++k) {
      int64_t dot = ex * (int64_t)(hull[k].x - hull[i].x) +
                    ey * (int64_t)(hull[k].y - hull[i].y);
      if (dot < min_d)
        min_d = dot;
      if (dot > max_d)
        max_d = dot;
    }
    uint64_t span = (uint64_t)(max_d - min_d);
    if (span < best)
      best = span;
  }
  return best == UINT64_MAX ? 0 : best;
}

size_t calipers_antipodal_count(const Point2i *hull, size_t n) {
  if (n < 2)
    return 0;
  size_t steps = 0;
  size_t j = 1;
  for (size_t i = 0; i < n; ++i) {
    while (calipers_cross_edge(hull, n, i, (j + 1 == n) ? 0 : j + 1) >
           calipers_cross_edge(hull, n, i, j)) {
      j = (j + 1 == n) ? 0 : j + 1;
      ++steps;
    }
    ++steps;
  }
  return steps;
}

uint64_t calipers_perimeter2_sum(const Point2i *hull, size_t n) {
  if (n < 2)
    return 0;
  uint64_t sum = 0;
  const Point2i *prev = hull + n - 1;
  const Point2i *end = hull + n;
  for (const Point2i *p = hull; p != end; ++p) {
    int64_t dx = (int64_t)(p->x - prev->x);
    int64_t dy = (int64_t)(p->y - prev->y);
    sum += (uint64_t)(dx * dx + dy * dy);
    prev = p;
  }
  return sum;
}

int main(int argc, char **argv) {
  enum { N = 16 };
  Point2i hull[N];
  int32_t xs[N];
  int32_t ys[N];
  int32_t s = ((int32_t)argc + (int32_t)(unsigned char)argv[0][0]) & 7;
  int32_t sx = 1 + (s & 1);
  int32_t sy = 1 + ((s >> 1) & 1);
  int32_t edx[N] = {8, 7, 5, 2, -2, -5, -7, -8, -8, -7, -5, -2, 2, 5, 7, 8};
  int32_t edy[N] = {2, 5, 7, 8, 8, 7, 5, 2, -2, -5, -7, -8, -8, -7, -5, -2};
  int32_t cx = -24 + s;
  int32_t cy = -32;
  for (size_t i = 0; i < N; ++i) {
    hull[i].x = cx;
    hull[i].y = cy;
    xs[i] = cx;
    ys[i] = cy;
    cx += edx[i] * sx;
    cy += edy[i] * sy;
  }

  uint64_t acc = 0;
  acc += (uint64_t)calipers_cross_edge(hull, N, 0, N / 2);
  acc += calipers_diameter2_brute(hull, N);
  acc += calipers_diameter2_two_ptr(hull, N);
  acc += calipers_diameter2_soa(xs, ys, N);
  acc += (uint64_t)calipers_farthest_index(hull, N);
  acc += calipers_bbox_aabb_area(hull, N);
  acc += calipers_width2_scaled(hull, N);
  acc += calipers_min_rect_area_int(hull, N);
  acc += (uint64_t)calipers_max_triangle_area2(hull, N);
  acc += calipers_min_span_proj(hull, N);
  acc += (uint64_t)calipers_antipodal_count(hull, N);
  acc += calipers_perimeter2_sum(hull, N);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
