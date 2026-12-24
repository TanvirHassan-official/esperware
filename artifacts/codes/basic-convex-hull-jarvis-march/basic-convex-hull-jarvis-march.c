#include <stddef.h>
#include <stdint.h>

typedef struct {
  int32_t x;
  int32_t y;
} Point2i;

// Contrasts wrapping direction, collinear policy, AoS vs SoA, and masking.
size_t find_leftmost_index(const Point2i *pts, size_t n) {
  size_t best = 0;
  for (size_t i = 1; i < n; ++i) {
    if (pts[i].x < pts[best].x ||
        (pts[i].x == pts[best].x && pts[i].y < pts[best].y)) {
      best = i;
    }
  }
  return best;
}

size_t find_rightmost_index(const Point2i *pts, size_t n) {
  size_t best = 0;
  for (size_t i = 1; i < n; ++i) {
    if (pts[i].x > pts[best].x ||
        (pts[i].x == pts[best].x && pts[i].y > pts[best].y)) {
      best = i;
    }
  }
  return best;
}

size_t jarvis_next_ccw(const Point2i *pts, size_t n, size_t cur) {
  size_t next = (cur + 1 == n) ? 0 : cur + 1;
  Point2i a = pts[cur];
  for (size_t i = 0; i < n; ++i) {
    if (i == cur)
      continue;
    Point2i b = pts[next];
    Point2i c = pts[i];
    int64_t cross = (int64_t)(b.x - a.x) * (int64_t)(c.y - a.y) -
                    (int64_t)(b.y - a.y) * (int64_t)(c.x - a.x);
    if (cross < 0) {
      next = i;
    } else if (cross == 0) {
      int64_t db = (int64_t)(b.x - a.x) * (int64_t)(b.x - a.x) +
                   (int64_t)(b.y - a.y) * (int64_t)(b.y - a.y);
      int64_t dc = (int64_t)(c.x - a.x) * (int64_t)(c.x - a.x) +
                   (int64_t)(c.y - a.y) * (int64_t)(c.y - a.y);
      if (dc > db)
        next = i;
    }
  }
  return next;
}

size_t jarvis_next_cw(const Point2i *pts, size_t n, size_t cur) {
  size_t next = (cur + 1 == n) ? 0 : cur + 1;
  Point2i a = pts[cur];
  for (size_t i = 0; i < n; ++i) {
    if (i == cur)
      continue;
    Point2i b = pts[next];
    Point2i c = pts[i];
    int64_t cross = (int64_t)(b.x - a.x) * (int64_t)(c.y - a.y) -
                    (int64_t)(b.y - a.y) * (int64_t)(c.x - a.x);
    if (cross > 0) {
      next = i;
    } else if (cross == 0) {
      int64_t db = (int64_t)(b.x - a.x) * (int64_t)(b.x - a.x) +
                   (int64_t)(b.y - a.y) * (int64_t)(b.y - a.y);
      int64_t dc = (int64_t)(c.x - a.x) * (int64_t)(c.x - a.x) +
                   (int64_t)(c.y - a.y) * (int64_t)(c.y - a.y);
      if (dc > db)
        next = i;
    }
  }
  return next;
}

size_t jarvis_next_nearest_collinear(const Point2i *pts, size_t n, size_t cur) {
  size_t next = (cur + 1 == n) ? 0 : cur + 1;
  Point2i a = pts[cur];
  for (size_t i = 0; i < n; ++i) {
    if (i == cur)
      continue;
    Point2i b = pts[next];
    Point2i c = pts[i];
    int64_t cross = (int64_t)(b.x - a.x) * (int64_t)(c.y - a.y) -
                    (int64_t)(b.y - a.y) * (int64_t)(c.x - a.x);
    if (cross < 0) {
      next = i;
    } else if (cross == 0) {
      int64_t db = (int64_t)(b.x - a.x) * (int64_t)(b.x - a.x) +
                   (int64_t)(b.y - a.y) * (int64_t)(b.y - a.y);
      int64_t dc = (int64_t)(c.x - a.x) * (int64_t)(c.x - a.x) +
                   (int64_t)(c.y - a.y) * (int64_t)(c.y - a.y);
      if (dc > 0 && (db == 0 || dc < db))
        next = i;
    }
  }
  return next;
}

size_t jarvis_march_ccw(const Point2i *pts, size_t n, Point2i *hull) {
  if (n < 3) {
    for (size_t i = 0; i < n; ++i)
      hull[i] = pts[i];
    return n;
  }
  size_t start = find_leftmost_index(pts, n);
  size_t cur = start;
  size_t count = 0;
  do {
    hull[count++] = pts[cur];
    cur = jarvis_next_ccw(pts, n, cur);
  } while (cur != start && count < n);
  return count;
}

size_t jarvis_march_cw(const Point2i *pts, size_t n, Point2i *hull) {
  if (n < 3) {
    for (size_t i = 0; i < n; ++i)
      hull[i] = pts[i];
    return n;
  }
  size_t start = find_rightmost_index(pts, n);
  size_t cur = start;
  size_t count = 0;
  do {
    hull[count++] = pts[cur];
    cur = jarvis_next_cw(pts, n, cur);
  } while (cur != start && count < n);
  return count;
}

size_t jarvis_march_soa(const int32_t *xs, const int32_t *ys, size_t n,
                        size_t *hull_idx) {
  if (n < 3)
    return n;
  size_t start = 0;
  for (size_t i = 1; i < n; ++i) {
    if (xs[i] < xs[start] || (xs[i] == xs[start] && ys[i] < ys[start]))
      start = i;
  }
  size_t cur = start;
  size_t count = 0;
  do {
    hull_idx[count++] = cur;
    size_t next = (cur + 1 == n) ? 0 : cur + 1;
    for (size_t i = 0; i < n; ++i) {
      if (i == cur)
        continue;
      int64_t cross =
          (int64_t)(xs[next] - xs[cur]) * (int64_t)(ys[i] - ys[cur]) -
          (int64_t)(ys[next] - ys[cur]) * (int64_t)(xs[i] - xs[cur]);
      if (cross < 0)
        next = i;
    }
    cur = next;
  } while (cur != start && count < n);
  return count;
}

size_t jarvis_march_index_out(const Point2i *pts, size_t n, size_t *hull_idx) {
  if (n < 3) {
    for (size_t i = 0; i < n; ++i)
      hull_idx[i] = i;
    return n;
  }
  size_t start = find_leftmost_index(pts, n);
  size_t cur = start;
  size_t count = 0;
  do {
    hull_idx[count++] = cur;
    cur = jarvis_next_ccw(pts, n, cur);
  } while (cur != start && count < n);
  return count;
}

size_t jarvis_march_skip_visited(const Point2i *pts, size_t n, Point2i *hull) {
  if (n < 3 || n > 64)
    return 0;
  uint8_t visited[64] = {0};
  size_t start = find_leftmost_index(pts, n), cur = start, count = 0;
  do {
    hull[count++] = pts[cur];
    if (cur != start)
      visited[cur] = 1;
    size_t next = start;
    for (size_t i = 0; i < n; ++i) {
      if (i == cur || visited[i])
        continue;
      if (next == cur) {
        next = i;
        continue;
      }
      int64_t cross =
          (int64_t)(pts[next].x - pts[cur].x) * (int64_t)(pts[i].y - pts[cur].y) -
          (int64_t)(pts[next].y - pts[cur].y) * (int64_t)(pts[i].x - pts[cur].x);
      if (cross < 0)
        next = i;
    }
    cur = next;
  } while (cur != start && count < n);
  return count;
}

uint64_t jarvis_hull_perimeter2(const Point2i *pts, size_t n) {
  Point2i hull[64];
  if (n > 64)
    return 0;
  size_t m = jarvis_march_ccw(pts, n, hull);
  if (m < 2)
    return 0;
  uint64_t sum = 0;
  size_t prev = m - 1;
  for (size_t i = 0; i < m; ++i) {
    int64_t dx = (int64_t)(hull[i].x - hull[prev].x);
    int64_t dy = (int64_t)(hull[i].y - hull[prev].y);
    sum += (uint64_t)(dx * dx + dy * dy);
    prev = i;
  }
  return sum;
}

int main(int argc, char **argv) {
  enum { N = 32 };
  Point2i pts[N];
  Point2i hull[N];
  int32_t xs[N];
  int32_t ys[N];
  size_t hidx[N];
  int32_t seed = (int32_t)argc * 17 + (int32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < N; ++i) {
    int32_t x = ((seed + (int32_t)i * 43) & 127) - 64;
    int32_t y = ((seed * 5 + (int32_t)i * 29) & 127) - 64;
    pts[i].x = x;
    pts[i].y = y;
    xs[i] = x;
    ys[i] = y;
  }

  uint64_t acc = 0;
  size_t left = find_leftmost_index(pts, N);
  acc += (uint64_t)left;
  acc += (uint64_t)find_rightmost_index(pts, N);
  acc += (uint64_t)jarvis_next_ccw(pts, N, left);
  acc += (uint64_t)jarvis_next_cw(pts, N, left);
  acc += (uint64_t)jarvis_next_nearest_collinear(pts, N, left);
  acc += (uint64_t)jarvis_march_ccw(pts, N, hull);
  acc += (uint64_t)jarvis_march_cw(pts, N, hull);
  acc += (uint64_t)jarvis_march_soa(xs, ys, N, hidx);
  acc += (uint64_t)jarvis_march_index_out(pts, N, hidx);
  acc += (uint64_t)jarvis_march_skip_visited(pts, N, hull);
  acc += jarvis_hull_perimeter2(pts, N);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
