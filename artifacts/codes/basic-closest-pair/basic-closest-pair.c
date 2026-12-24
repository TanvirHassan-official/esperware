#include <stddef.h>
#include <stdint.h>

typedef struct {
  int32_t x;
  int32_t y;
} Point2i;

// Contrasts metrics, brute vs divide-and-conquer, strip scan, and AoS vs SoA.
uint64_t dist2_l2(Point2i a, Point2i b) {
  int64_t dx = (int64_t)a.x - (int64_t)b.x;
  int64_t dy = (int64_t)a.y - (int64_t)b.y;
  return (uint64_t)(dx * dx + dy * dy);
}

uint64_t dist_l1(Point2i a, Point2i b) {
  int64_t dx = (int64_t)a.x - (int64_t)b.x;
  int64_t dy = (int64_t)a.y - (int64_t)b.y;
  uint64_t adx = (uint64_t)(dx < 0 ? -dx : dx);
  uint64_t ady = (uint64_t)(dy < 0 ? -dy : dy);
  return adx + ady;
}

uint64_t dist_linf(Point2i a, Point2i b) {
  int64_t dx = (int64_t)a.x - (int64_t)b.x;
  int64_t dy = (int64_t)a.y - (int64_t)b.y;
  uint64_t adx = (uint64_t)(dx < 0 ? -dx : dx);
  uint64_t ady = (uint64_t)(dy < 0 ? -dy : dy);
  return adx > ady ? adx : ady;
}

uint64_t closest_pair_brute_l2(const Point2i *pts, size_t n) {
  if (n < 2)
    return 0;
  uint64_t best = UINT64_MAX;
  for (size_t i = 0; i < n; ++i) {
    for (size_t j = i + 1; j < n; ++j) {
      uint64_t d = dist2_l2(pts[i], pts[j]);
      if (d < best)
        best = d;
    }
  }
  return best;
}

uint64_t closest_pair_brute_soa(const int32_t *xs, const int32_t *ys,
                                size_t n) {
  if (n < 2)
    return 0;
  uint64_t best = UINT64_MAX;
  for (size_t i = 0; i < n; ++i) {
    for (size_t j = i + 1; j < n; ++j) {
      int64_t dx = (int64_t)xs[i] - (int64_t)xs[j];
      int64_t dy = (int64_t)ys[i] - (int64_t)ys[j];
      uint64_t d = (uint64_t)(dx * dx + dy * dy);
      if (d < best)
        best = d;
    }
  }
  return best;
}

uint64_t closest_pair_brute_l1(const Point2i *pts, size_t n) {
  if (n < 2)
    return 0;
  uint64_t best = UINT64_MAX;
  for (size_t i = 0; i < n; ++i) {
    for (size_t j = i + 1; j < n; ++j) {
      uint64_t d = dist_l1(pts[i], pts[j]);
      if (d < best)
        best = d;
    }
  }
  return best;
}

uint64_t closest_pair_brute_linf(const Point2i *pts, size_t n) {
  if (n < 2)
    return 0;
  uint64_t best = UINT64_MAX;
  for (size_t i = 0; i < n; ++i) {
    for (size_t j = i + 1; j < n; ++j) {
      uint64_t d = dist_linf(pts[i], pts[j]);
      if (d < best)
        best = d;
    }
  }
  return best;
}

uint64_t closest_pair_early_zero(const Point2i *pts, size_t n) {
  if (n < 2)
    return 0;
  uint64_t best = UINT64_MAX;
  for (size_t i = 0; i < n; ++i) {
    for (size_t j = i + 1; j < n; ++j) {
      uint64_t d = dist2_l2(pts[i], pts[j]);
      if (d == 0)
        return 0;
      if (d < best)
        best = d;
    }
  }
  return best;
}

void sort_points_by_x(Point2i *pts, size_t n) {
  for (size_t i = 1; i < n; ++i) {
    Point2i key = pts[i];
    size_t j = i;
    while (j > 0 && (pts[j - 1].x > key.x ||
                     (pts[j - 1].x == key.x && pts[j - 1].y > key.y))) {
      pts[j] = pts[j - 1];
      --j;
    }
    pts[j] = key;
  }
}

void sort_points_by_y(Point2i *pts, size_t n) {
  for (size_t i = 1; i < n; ++i) {
    Point2i key = pts[i];
    size_t j = i;
    while (j > 0 && (pts[j - 1].y > key.y ||
                     (pts[j - 1].y == key.y && pts[j - 1].x > key.x))) {
      pts[j] = pts[j - 1];
      --j;
    }
    pts[j] = key;
  }
}

uint64_t closest_strip_scan(const Point2i *strip, size_t count, uint64_t best) {
  for (size_t i = 0; i < count; ++i) {
    for (size_t j = i + 1; j < count; ++j) {
      int64_t dy = (int64_t)strip[j].y - (int64_t)strip[i].y;
      if ((uint64_t)(dy * dy) >= best)
        break;
      uint64_t d = dist2_l2(strip[i], strip[j]);
      if (d < best)
        best = d;
    }
  }
  return best;
}

uint64_t closest_pair_dnc(const Point2i *sorted_x, size_t n) {
  if (n <= 8 || n > 64)
    return closest_pair_brute_l2(sorted_x, n);
  size_t mid = n / 2;
  int32_t mid_x = sorted_x[mid].x;
  uint64_t dl = closest_pair_dnc(sorted_x, mid);
  uint64_t dr = closest_pair_dnc(sorted_x + mid, n - mid);
  uint64_t best = dl < dr ? dl : dr;
  Point2i strip[64];
  size_t count = 0;
  for (size_t i = 0; i < n; ++i) {
    int64_t dx = (int64_t)sorted_x[i].x - (int64_t)mid_x;
    if ((uint64_t)(dx * dx) < best)
      strip[count++] = sorted_x[i];
  }
  sort_points_by_y(strip, count);
  return closest_strip_scan(strip, count, best);
}

int main(int argc, char **argv) {
  enum { N = 32 };
  Point2i pts[N];
  Point2i sx[N];
  Point2i sy[N];
  int32_t xs[N];
  int32_t ys[N];
  int32_t seed = (int32_t)argc * 23 + (int32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < N; ++i) {
    int32_t x = ((seed + (int32_t)i * 41) & 255) - 128;
    int32_t y = ((seed * 5 + (int32_t)i * 61) & 255) - 128;
    pts[i].x = x;
    pts[i].y = y;
    sx[i] = pts[i];
    sy[i] = pts[i];
    xs[i] = x;
    ys[i] = y;
  }

  sort_points_by_x(sx, N);
  sort_points_by_y(sy, N);

  uint64_t acc = 0;
  acc += dist2_l2(pts[0], pts[1]);
  acc += dist_l1(pts[0], pts[1]);
  acc += dist_linf(pts[0], pts[1]);
  acc += closest_pair_brute_l2(pts, N);
  acc += closest_pair_brute_soa(xs, ys, N);
  acc += closest_pair_brute_l1(pts, N);
  acc += closest_pair_brute_linf(pts, N);
  acc += closest_pair_early_zero(pts, N);
  acc += closest_strip_scan(sy, N, UINT64_MAX);
  acc += closest_pair_dnc(sx, N);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
