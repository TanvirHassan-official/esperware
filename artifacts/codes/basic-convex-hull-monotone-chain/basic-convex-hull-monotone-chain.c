#include <stddef.h>
#include <stdint.h>

typedef struct {
  int32_t x;
  int32_t y;
} Point2i;

// Contrasts sort orders, chain directions, collinear handling, and indexing.
int lex_compare_xy(Point2i a, Point2i b) {
  if (a.x != b.x)
    return (a.x > b.x) - (a.x < b.x);
  return (a.y > b.y) - (a.y < b.y);
}

int lex_compare_yx(Point2i a, Point2i b) {
  if (a.y != b.y)
    return (a.y > b.y) - (a.y < b.y);
  return (a.x > b.x) - (a.x < b.x);
}

void lex_sort_insertion(Point2i *pts, size_t n) {
  for (size_t i = 1; i < n; ++i) {
    Point2i key = pts[i];
    size_t j = i;
    while (j > 0 && lex_compare_xy(key, pts[j - 1]) < 0) {
      pts[j] = pts[j - 1];
      --j;
    }
    pts[j] = key;
  }
}

void lex_sort_shell(Point2i *pts, size_t n) {
  for (size_t gap = n / 2; gap > 0; gap /= 2) {
    for (size_t i = gap; i < n; ++i) {
      Point2i key = pts[i];
      size_t j = i;
      while (j >= gap && lex_compare_xy(key, pts[j - gap]) < 0) {
        pts[j] = pts[j - gap];
        j -= gap;
      }
      pts[j] = key;
    }
  }
}

size_t build_lower_hull(const Point2i *sorted, size_t n, Point2i *out) {
  size_t k = 0;
  for (size_t i = 0; i < n; ++i) {
    while (k >= 2) {
      Point2i a = out[k - 2];
      Point2i b = out[k - 1];
      Point2i c = sorted[i];
      int64_t cross = (int64_t)(b.x - a.x) * (int64_t)(c.y - a.y) -
                      (int64_t)(b.y - a.y) * (int64_t)(c.x - a.x);
      if (cross > 0)
        break;
      --k;
    }
    out[k++] = sorted[i];
  }
  return k;
}

size_t build_upper_hull(const Point2i *sorted, size_t n, Point2i *out) {
  size_t k = 0;
  size_t i = n;
  while (i > 0) {
    --i;
    while (k >= 2) {
      Point2i a = out[k - 2];
      Point2i b = out[k - 1];
      Point2i c = sorted[i];
      int64_t cross = (int64_t)(b.x - a.x) * (int64_t)(c.y - a.y) -
                      (int64_t)(b.y - a.y) * (int64_t)(c.x - a.x);
      if (cross > 0)
        break;
      --k;
    }
    out[k++] = sorted[i];
  }
  return k;
}

size_t build_lower_hull_collinear(const Point2i *sorted, size_t n,
                                  Point2i *out) {
  size_t k = 0;
  for (size_t i = 0; i < n; ++i) {
    while (k >= 2) {
      Point2i a = out[k - 2];
      Point2i b = out[k - 1];
      Point2i c = sorted[i];
      int64_t cross = (int64_t)(b.x - a.x) * (int64_t)(c.y - a.y) -
                      (int64_t)(b.y - a.y) * (int64_t)(c.x - a.x);
      if (cross >= 0)
        break;
      --k;
    }
    out[k++] = sorted[i];
  }
  return k;
}

size_t monotone_chain_xy(Point2i *work, size_t n, Point2i *hull) {
  if (n < 3) {
    for (size_t i = 0; i < n; ++i)
      hull[i] = work[i];
    return n;
  }
  lex_sort_insertion(work, n);
  size_t k = build_lower_hull(work, n, hull);
  size_t t = k + 1;
  size_t i = n - 1;
  while (i > 0) {
    --i;
    while (k >= t) {
      Point2i a = hull[k - 2];
      Point2i b = hull[k - 1];
      Point2i c = work[i];
      int64_t cross = (int64_t)(b.x - a.x) * (int64_t)(c.y - a.y) -
                      (int64_t)(b.y - a.y) * (int64_t)(c.x - a.x);
      if (cross > 0)
        break;
      --k;
    }
    hull[k++] = work[i];
  }
  return k > 1 ? k - 1 : k;
}

size_t monotone_chain_xy_shell(Point2i *work, size_t n, Point2i *hull) {
  if (n < 3) {
    for (size_t i = 0; i < n; ++i)
      hull[i] = work[i];
    return n;
  }
  lex_sort_shell(work, n);
  size_t k = build_lower_hull(work, n, hull);
  size_t t = k + 1;
  size_t i = n - 1;
  while (i > 0) {
    --i;
    while (k >= t) {
      Point2i a = hull[k - 2];
      Point2i b = hull[k - 1];
      Point2i c = work[i];
      int64_t cross = (int64_t)(b.x - a.x) * (int64_t)(c.y - a.y) -
                      (int64_t)(b.y - a.y) * (int64_t)(c.x - a.x);
      if (cross > 0)
        break;
      --k;
    }
    hull[k++] = work[i];
  }
  return k > 1 ? k - 1 : k;
}

size_t monotone_chain_yx(Point2i *work, size_t n, Point2i *hull) {
  if (n < 3) {
    for (size_t i = 0; i < n; ++i)
      hull[i] = work[i];
    return n;
  }
  for (size_t i = 1; i < n; ++i) {
    Point2i key = work[i];
    size_t j = i;
    while (j > 0 && lex_compare_yx(key, work[j - 1]) < 0) {
      work[j] = work[j - 1];
      --j;
    }
    work[j] = key;
  }
  size_t k = build_lower_hull(work, n, hull);
  size_t t = build_upper_hull(work, n, hull + k - 1);
  return (k + t > 2) ? (k + t - 2) : (k + t - 1);
}

size_t monotone_chain_index_out(const Point2i *pts, size_t n, size_t *order,
                                size_t *hull_idx) {
  if (n < 3)
    return n;
  for (size_t i = 0; i < n; ++i)
    order[i] = i;
  for (size_t i = 1; i < n; ++i) {
    size_t key = order[i], j = i;
    while (j > 0 && lex_compare_xy(pts[key], pts[order[j - 1]]) < 0) {
      order[j] = order[j - 1];
      --j;
    }
    order[j] = key;
  }
  size_t k = 0;
  for (size_t pass = 0; pass < 2; ++pass) {
    size_t start_k = (pass == 0) ? 0 : k - 1;
    for (size_t step = 0; step < n; ++step) {
      size_t idx = order[pass == 0 ? step : (n - 1 - step)];
      while (k >= start_k + 2) {
        Point2i a = pts[hull_idx[k - 2]], b = pts[hull_idx[k - 1]], c = pts[idx];
        int64_t cross = (int64_t)(b.x - a.x) * (int64_t)(c.y - a.y) -
                        (int64_t)(b.y - a.y) * (int64_t)(c.x - a.x);
        if (cross > 0)
          break;
        --k;
      }
      hull_idx[k++] = idx;
    }
  }
  return k > 1 ? k - 1 : k;
}

int64_t monotone_chain_area2(Point2i *work, size_t n) {
  Point2i hull[64];
  if (n > 64)
    return 0;
  size_t m = monotone_chain_xy_shell(work, n, hull);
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
  Point2i w4[N];
  Point2i hull[N * 2];
  size_t order[N];
  size_t hidx[N * 2];
  int32_t seed = (int32_t)argc * 19 + (int32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < N; ++i) {
    pts[i].x = ((seed + (int32_t)i * 31) & 127) - 64;
    pts[i].y = ((seed * 7 + (int32_t)i * 47) & 127) - 64;
    w1[i] = pts[i];
    w2[i] = pts[i];
    w3[i] = pts[i];
    w4[i] = pts[i];
  }

  uint64_t acc = 0;
  acc += (uint64_t)(lex_compare_xy(pts[0], pts[1]) + 2);
  acc += (uint64_t)(lex_compare_yx(pts[0], pts[1]) + 2);
  lex_sort_insertion(w1, N);
  acc += (uint64_t)build_lower_hull(w1, N, hull);
  acc += (uint64_t)build_upper_hull(w1, N, hull);
  acc += (uint64_t)build_lower_hull_collinear(w1, N, hull);
  lex_sort_shell(w2, N);
  acc += (uint64_t)w2[0].x;
  for (size_t i = 0; i < N; ++i) {
    w1[i] = pts[i];
    w2[i] = pts[i];
  }
  acc += (uint64_t)monotone_chain_xy(w1, N, hull);
  acc += (uint64_t)monotone_chain_xy_shell(w2, N, hull);
  acc += (uint64_t)monotone_chain_yx(w3, N, hull);
  acc += (uint64_t)monotone_chain_index_out(pts, N, order, hidx);
  acc += (uint64_t)monotone_chain_area2(w4, N);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
