#include <stddef.h>
#include <stdint.h>

typedef struct {
  int32_t x;
  int32_t y;
} Point2i;

// Contrasts ray casting, winding number, AoS vs SoA, and convex queries.
int pip_ray_cast_cross(const Point2i *pts, size_t n, Point2i q) {
  int inside = 0;
  size_t prev = n - 1;
  for (size_t i = 0; i < n; ++i) {
    Point2i a = pts[prev];
    Point2i b = pts[i];
    int64_t cross = (int64_t)(b.x - a.x) * (int64_t)(q.y - a.y) -
                    (int64_t)(b.y - a.y) * (int64_t)(q.x - a.x);
    if (a.y <= q.y) {
      if (b.y > q.y && cross > 0)
        inside ^= 1;
    } else if (b.y <= q.y && cross < 0) {
      inside ^= 1;
    }
    prev = i;
  }
  return inside;
}

int pip_ray_cast_branch_y(const Point2i *pts, size_t n, Point2i q) {
  int inside = 0;
  for (size_t i = 0; i < n; ++i) {
    Point2i a = pts[i];
    Point2i b = pts[(i + 1 == n) ? 0 : i + 1];
    int up = (a.y <= q.y) && (q.y < b.y);
    int down = (b.y <= q.y) && (q.y < a.y);
    if (!up && !down)
      continue;
    int64_t cross = (int64_t)(b.x - a.x) * (int64_t)(q.y - a.y) -
                    (int64_t)(b.y - a.y) * (int64_t)(q.x - a.x);
    if ((up && cross > 0) || (down && cross < 0))
      inside ^= 1;
  }
  return inside;
}

int pip_ray_cast_soa(const int32_t *xs, const int32_t *ys, size_t n,
                     Point2i q) {
  int inside = 0;
  size_t prev = n - 1;
  for (size_t i = 0; i < n; ++i) {
    int32_t ax = xs[prev];
    int32_t ay = ys[prev];
    int32_t bx = xs[i];
    int32_t by = ys[i];
    int64_t cross = (int64_t)(bx - ax) * (int64_t)(q.y - ay) -
                    (int64_t)(by - ay) * (int64_t)(q.x - ax);
    if (ay <= q.y) {
      if (by > q.y && cross > 0)
        inside ^= 1;
    } else if (by <= q.y && cross < 0) {
      inside ^= 1;
    }
    prev = i;
  }
  return inside;
}

int pip_ray_cast_pointer(const Point2i *pts, size_t n, Point2i q) {
  int inside = 0;
  const Point2i *a = pts + n - 1;
  const Point2i *end = pts + n;
  for (const Point2i *b = pts; b != end; ++b) {
    int64_t cross = (int64_t)(b->x - a->x) * (int64_t)(q.y - a->y) -
                    (int64_t)(b->y - a->y) * (int64_t)(q.x - a->x);
    if (a->y <= q.y) {
      if (b->y > q.y && cross > 0)
        inside ^= 1;
    } else if (b->y <= q.y && cross < 0) {
      inside ^= 1;
    }
    a = b;
  }
  return inside;
}

int pip_ray_cast_bbox_guard(const Point2i *pts, size_t n, Point2i q) {
  if (n < 3)
    return 0;
  int32_t minx = pts[0].x;
  int32_t maxx = pts[0].x;
  int32_t miny = pts[0].y;
  int32_t maxy = pts[0].y;
  for (size_t i = 1; i < n; ++i) {
    if (pts[i].x < minx)
      minx = pts[i].x;
    if (pts[i].x > maxx)
      maxx = pts[i].x;
    if (pts[i].y < miny)
      miny = pts[i].y;
    if (pts[i].y > maxy)
      maxy = pts[i].y;
  }
  if (q.x < minx || q.x > maxx || q.y < miny || q.y > maxy)
    return 0;
  return pip_ray_cast_cross(pts, n, q);
}

int pip_winding_number(const Point2i *pts, size_t n, Point2i q) {
  int32_t wn = 0;
  size_t prev = n - 1;
  for (size_t i = 0; i < n; ++i) {
    Point2i a = pts[prev];
    Point2i b = pts[i];
    int64_t cross = (int64_t)(b.x - a.x) * (int64_t)(q.y - a.y) -
                    (int64_t)(b.y - a.y) * (int64_t)(q.x - a.x);
    if (a.y <= q.y) {
      if (b.y > q.y && cross > 0)
        ++wn;
    } else if (b.y <= q.y && cross < 0) {
      --wn;
    }
    prev = i;
  }
  return wn;
}

int pip_winding_soa(const int32_t *xs, const int32_t *ys, size_t n,
                    Point2i q) {
  int32_t wn = 0;
  size_t prev = n - 1;
  for (size_t i = 0; i < n; ++i) {
    int64_t cross = (int64_t)(xs[i] - xs[prev]) * (int64_t)(q.y - ys[prev]) -
                    (int64_t)(ys[i] - ys[prev]) * (int64_t)(q.x - xs[prev]);
    if (ys[prev] <= q.y) {
      if (ys[i] > q.y && cross > 0)
        ++wn;
    } else if (ys[i] <= q.y && cross < 0) {
      --wn;
    }
    prev = i;
  }
  return wn;
}

int pip_winding_branchless(const Point2i *pts, size_t n, Point2i q) {
  int32_t wn = 0;
  size_t prev = n - 1;
  for (size_t i = 0; i < n; ++i) {
    Point2i a = pts[prev];
    Point2i b = pts[i];
    int64_t cross = (int64_t)(b.x - a.x) * (int64_t)(q.y - a.y) -
                    (int64_t)(b.y - a.y) * (int64_t)(q.x - a.x);
    int32_t inc = (a.y <= q.y && b.y > q.y && cross > 0);
    int32_t dec = (a.y > q.y && b.y <= q.y && cross < 0);
    wn += inc - dec;
    prev = i;
  }
  return wn != 0;
}

int pip_convex_all_left(const Point2i *pts, size_t n, Point2i q) {
  if (n < 3)
    return 0;
  size_t prev = n - 1;
  for (size_t i = 0; i < n; ++i) {
    Point2i a = pts[prev];
    Point2i b = pts[i];
    int64_t cross = (int64_t)(b.x - a.x) * (int64_t)(q.y - a.y) -
                    (int64_t)(b.y - a.y) * (int64_t)(q.x - a.x);
    if (cross < 0)
      return 0;
    prev = i;
  }
  return 1;
}

int pip_convex_binary_search(const Point2i *pts, size_t n, Point2i q) {
  if (n < 3)
    return 0;
  Point2i o = pts[0];
  int64_t c1 = (int64_t)(pts[1].x - o.x) * (int64_t)(q.y - o.y) -
               (int64_t)(pts[1].y - o.y) * (int64_t)(q.x - o.x);
  int64_t cn = (int64_t)(pts[n - 1].x - o.x) * (int64_t)(q.y - o.y) -
               (int64_t)(pts[n - 1].y - o.y) * (int64_t)(q.x - o.x);
  if (c1 < 0 || cn > 0)
    return 0;
  size_t lo = 1;
  size_t hi = n - 1;
  while (hi - lo > 1) {
    size_t mid = lo + (hi - lo) / 2;
    int64_t cm = (int64_t)(pts[mid].x - o.x) * (int64_t)(q.y - o.y) -
                 (int64_t)(pts[mid].y - o.y) * (int64_t)(q.x - o.x);
    if (cm >= 0)
      lo = mid;
    else
      hi = mid;
  }
  int64_t edge =
      (int64_t)(pts[hi].x - pts[lo].x) * (int64_t)(q.y - pts[lo].y) -
      (int64_t)(pts[hi].y - pts[lo].y) * (int64_t)(q.x - pts[lo].x);
  return edge >= 0;
}

int pip_boundary_on_edge(const Point2i *pts, size_t n, Point2i q) {
  if (n < 2)
    return 0;
  size_t prev = n - 1;
  for (size_t i = 0; i < n; ++i) {
    Point2i a = pts[prev];
    Point2i b = pts[i];
    int64_t cross = (int64_t)(b.x - a.x) * (int64_t)(q.y - a.y) -
                    (int64_t)(b.y - a.y) * (int64_t)(q.x - a.x);
    if (cross == 0) {
      int32_t minx = a.x < b.x ? a.x : b.x;
      int32_t maxx = a.x > b.x ? a.x : b.x;
      int32_t miny = a.y < b.y ? a.y : b.y;
      int32_t maxy = a.y > b.y ? a.y : b.y;
      if (q.x >= minx && q.x <= maxx && q.y >= miny && q.y <= maxy)
        return 1;
    }
    prev = i;
  }
  return 0;
}

size_t pip_count_inside_batch(const Point2i *pts, size_t n,
                              const Point2i *queries, size_t qcount) {
  size_t hits = 0;
  for (size_t k = 0; k < qcount; ++k)
    hits += (size_t)pip_ray_cast_cross(pts, n, queries[k]);
  return hits;
}

int main(int argc, char **argv) {
  enum { N = 16, Q = 16 };
  Point2i poly[N];
  int32_t xs[N];
  int32_t ys[N];
  Point2i queries[Q];
  int32_t seed = (int32_t)argc * 5 + (int32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < N; ++i) {
    int32_t side = (int32_t)(i / 4);
    int32_t t = (int32_t)(i % 4) * 32 - 64;
    int32_t x = 0;
    int32_t y = 0;
    if (side == 0) {
      x = t;
      y = -64;
    } else if (side == 1) {
      x = 64;
      y = t;
    } else if (side == 2) {
      x = -t;
      y = 64;
    } else {
      x = -64;
      y = -t;
    }
    poly[i].x = x;
    poly[i].y = y;
    xs[i] = x;
    ys[i] = y;
  }

  for (size_t i = 0; i < Q; ++i) {
    queries[i].x = ((seed + (int32_t)i * 29) & 255) - 128;
    queries[i].y = ((seed * 3 + (int32_t)i * 19) & 255) - 128;
  }

  Point2i probe = queries[(size_t)seed % Q];
  uint32_t acc = 0;
  acc += (uint32_t)pip_ray_cast_cross(poly, N, probe);
  acc += (uint32_t)pip_ray_cast_branch_y(poly, N, probe);
  acc += (uint32_t)pip_ray_cast_soa(xs, ys, N, probe);
  acc += (uint32_t)pip_ray_cast_pointer(poly, N, probe);
  acc += (uint32_t)pip_ray_cast_bbox_guard(poly, N, probe);
  acc += (uint32_t)pip_winding_number(poly, N, probe);
  acc += (uint32_t)pip_winding_soa(xs, ys, N, probe);
  acc += (uint32_t)pip_winding_branchless(poly, N, probe);
  acc += (uint32_t)pip_convex_all_left(poly, N, probe);
  acc += (uint32_t)pip_convex_binary_search(poly, N, probe);
  acc += (uint32_t)pip_boundary_on_edge(poly, N, poly[0]);
  acc += (uint32_t)pip_count_inside_batch(poly, N, queries, Q);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
