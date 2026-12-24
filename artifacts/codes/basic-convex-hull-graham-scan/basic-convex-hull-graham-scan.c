#include <stddef.h>
#include <stdint.h>

typedef struct {
  int32_t x;
  int32_t y;
} Point2i;

// Contrasts pivot search, polar sort algorithms, and stack-pop rules.
size_t find_pivot_bottom_left(const Point2i *pts, size_t n) {
  size_t best = 0;
  for (size_t i = 1; i < n; ++i) {
    if (pts[i].y < pts[best].y ||
        (pts[i].y == pts[best].y && pts[i].x < pts[best].x)) {
      best = i;
    }
  }
  return best;
}

size_t find_pivot_soa(const int32_t *xs, const int32_t *ys, size_t n) {
  size_t best = 0;
  for (size_t i = 1; i < n; ++i) {
    if (ys[i] < ys[best] || (ys[i] == ys[best] && xs[i] < xs[best]))
      best = i;
  }
  return best;
}

int polar_compare_ccw(Point2i pivot, Point2i a, Point2i b) {
  int64_t ax = (int64_t)(a.x - pivot.x);
  int64_t ay = (int64_t)(a.y - pivot.y);
  int64_t bx = (int64_t)(b.x - pivot.x);
  int64_t by = (int64_t)(b.y - pivot.y);
  int64_t cross = ax * by - ay * bx;
  if (cross != 0)
    return cross > 0 ? -1 : 1;
  int64_t da = ax * ax + ay * ay;
  int64_t db = bx * bx + by * by;
  return (da > db) - (da < db);
}

void polar_sort_insertion(Point2i *pts, size_t n) {
  if (n < 3)
    return;
  Point2i pivot = pts[0];
  for (size_t i = 2; i < n; ++i) {
    Point2i key = pts[i];
    size_t j = i;
    while (j > 1 && polar_compare_ccw(pivot, key, pts[j - 1]) < 0) {
      pts[j] = pts[j - 1];
      --j;
    }
    pts[j] = key;
  }
}

void polar_sort_shell(Point2i *pts, size_t n) {
  if (n < 3)
    return;
  Point2i pivot = pts[0];
  size_t m = n - 1;
  for (size_t gap = m / 2; gap > 0; gap /= 2) {
    for (size_t i = gap; i < m; ++i) {
      Point2i key = pts[1 + i];
      size_t j = i;
      while (j >= gap && polar_compare_ccw(pivot, key, pts[1 + j - gap]) < 0) {
        pts[1 + j] = pts[1 + j - gap];
        j -= gap;
      }
      pts[1 + j] = key;
    }
  }
}

void polar_sort_selection(Point2i *pts, size_t n) {
  if (n < 3)
    return;
  Point2i pivot = pts[0];
  for (size_t i = 1; i + 1 < n; ++i) {
    size_t best = i;
    for (size_t j = i + 1; j < n; ++j) {
      if (polar_compare_ccw(pivot, pts[j], pts[best]) < 0)
        best = j;
    }
    if (best != i) {
      Point2i tmp = pts[i];
      pts[i] = pts[best];
      pts[best] = tmp;
    }
  }
}

size_t graham_pop_strict_ccw(const Point2i *sorted, size_t n, Point2i *hull) {
  size_t top = 0;
  for (size_t i = 0; i < n; ++i) {
    while (top >= 2) {
      Point2i a = hull[top - 2];
      Point2i b = hull[top - 1];
      Point2i c = sorted[i];
      int64_t cross = (int64_t)(b.x - a.x) * (int64_t)(c.y - a.y) -
                      (int64_t)(b.y - a.y) * (int64_t)(c.x - a.x);
      if (cross > 0)
        break;
      --top;
    }
    hull[top++] = sorted[i];
  }
  return top;
}

size_t graham_pop_keep_collinear(const Point2i *sorted, size_t n,
                                 Point2i *hull) {
  size_t top = 0;
  for (size_t i = 0; i < n; ++i) {
    while (top >= 2) {
      Point2i a = hull[top - 2];
      Point2i b = hull[top - 1];
      Point2i c = sorted[i];
      int64_t cross = (int64_t)(b.x - a.x) * (int64_t)(c.y - a.y) -
                      (int64_t)(b.y - a.y) * (int64_t)(c.x - a.x);
      if (cross >= 0)
        break;
      --top;
    }
    hull[top++] = sorted[i];
  }
  return top;
}

size_t graham_scan_full_insertion(Point2i *work, size_t n, Point2i *hull) {
  if (n < 3) {
    for (size_t i = 0; i < n; ++i)
      hull[i] = work[i];
    return n;
  }
  size_t p = find_pivot_bottom_left(work, n);
  Point2i tmp = work[0];
  work[0] = work[p];
  work[p] = tmp;
  polar_sort_insertion(work, n);
  return graham_pop_strict_ccw(work, n, hull);
}

size_t graham_scan_full_shell(Point2i *work, size_t n, Point2i *hull) {
  if (n < 3) {
    for (size_t i = 0; i < n; ++i)
      hull[i] = work[i];
    return n;
  }
  size_t p = find_pivot_bottom_left(work, n);
  Point2i tmp = work[0];
  work[0] = work[p];
  work[p] = tmp;
  polar_sort_shell(work, n);
  return graham_pop_strict_ccw(work, n, hull);
}

size_t graham_scan_index_stack(const Point2i *pts, size_t n, size_t *order,
                               size_t *hull_idx) {
  if (n == 0)
    return 0;
  size_t p = find_pivot_bottom_left(pts, n);
  for (size_t i = 0; i < n; ++i)
    order[i] = i;
  size_t swap = order[0];
  order[0] = order[p];
  order[p] = swap;
  Point2i pivot = pts[order[0]];
  for (size_t i = 2; i < n; ++i) {
    size_t key = order[i], j = i;
    while (j > 1 && polar_compare_ccw(pivot, pts[key], pts[order[j - 1]]) < 0) {
      order[j] = order[j - 1];
      --j;
    }
    order[j] = key;
  }
  size_t top = 0;
  for (size_t i = 0; i < n; ++i) {
    while (top >= 2) {
      Point2i a = pts[hull_idx[top - 2]], b = pts[hull_idx[top - 1]];
      Point2i c = pts[order[i]];
      int64_t cross = (int64_t)(b.x - a.x) * (int64_t)(c.y - a.y) -
                      (int64_t)(b.y - a.y) * (int64_t)(c.x - a.x);
      if (cross > 0)
        break;
      --top;
    }
    hull_idx[top++] = order[i];
  }
  return top;
}

int64_t graham_hull_area2(Point2i *work, size_t n) {
  Point2i hull[64];
  if (n > 64)
    return 0;
  size_t m = graham_scan_full_shell(work, n, hull);
  if (m < 3)
    return 0;
  int64_t acc = 0;
  size_t prev = m - 1;
  for (size_t i = 0; i < m; ++i) {
    acc += (int64_t)hull[prev].x * (int64_t)hull[i].y -
           (int64_t)hull[i].x * (int64_t)hull[prev].y;
    prev = i;
  }
  return acc;
}

int main(int argc, char **argv) {
  enum { N = 32 };
  Point2i pts[N];
  Point2i w1[N];
  Point2i w2[N];
  Point2i w3[N];
  Point2i hull[N];
  int32_t xs[N];
  int32_t ys[N];
  size_t order[N];
  size_t hidx[N];
  int32_t seed = (int32_t)argc * 13 + (int32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < N; ++i) {
    int32_t x = ((seed + (int32_t)i * 37) & 127) - 64;
    int32_t y = ((seed * 3 + (int32_t)i * 53) & 127) - 64;
    pts[i].x = x;
    pts[i].y = y;
    w1[i] = pts[i];
    w2[i] = pts[i];
    w3[i] = pts[i];
    xs[i] = x;
    ys[i] = y;
  }

  uint64_t acc = 0;
  acc += (uint64_t)find_pivot_bottom_left(pts, N);
  acc += (uint64_t)find_pivot_soa(xs, ys, N);
  acc += (uint64_t)(polar_compare_ccw(pts[0], pts[1], pts[2]) + 2);
  polar_sort_selection(w3, N);
  acc += (uint64_t)graham_pop_keep_collinear(w3, N, hull);
  acc += (uint64_t)graham_pop_strict_ccw(w3, N, hull);
  polar_sort_insertion(w1, N);
  acc += (uint64_t)w1[N - 1].x;
  polar_sort_shell(w2, N);
  acc += (uint64_t)w2[N - 1].y;
  for (size_t i = 0; i < N; ++i) {
    w1[i] = pts[i];
    w2[i] = pts[i];
    w3[i] = pts[i];
  }
  acc += (uint64_t)graham_scan_full_insertion(w1, N, hull);
  acc += (uint64_t)graham_scan_full_shell(w2, N, hull);
  acc += (uint64_t)graham_scan_index_stack(pts, N, order, hidx);
  acc += (uint64_t)graham_hull_area2(w3, N);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
