#include <stddef.h>
#include <stdint.h>

typedef struct {
  int32_t x;
  int32_t y;
} Point2i;

// Contrasts wrap handling, AoS vs SoA, accumulation order, and area forms.
int64_t signed_area2_mod_index(const Point2i *pts, size_t n) {
  if (n < 3)
    return 0;
  int64_t acc = 0;
  for (size_t i = 0; i < n; ++i) {
    size_t j = (i + 1) % n;
    acc += (int64_t)pts[i].x * (int64_t)pts[j].y -
           (int64_t)pts[j].x * (int64_t)pts[i].y;
  }
  return acc;
}

int64_t signed_area2_prev_wrap(const Point2i *pts, size_t n) {
  if (n < 3)
    return 0;
  int64_t acc = 0;
  size_t prev = n - 1;
  for (size_t i = 0; i < n; ++i) {
    acc += (int64_t)pts[prev].x * (int64_t)pts[i].y -
           (int64_t)pts[i].x * (int64_t)pts[prev].y;
    prev = i;
  }
  return acc;
}

int64_t signed_area2_branch_wrap(const Point2i *pts, size_t n) {
  if (n < 3)
    return 0;
  int64_t acc = 0;
  for (size_t i = 0; i < n; ++i) {
    size_t j = (i + 1 == n) ? 0 : i + 1;
    acc += (int64_t)pts[i].x * (int64_t)pts[j].y -
           (int64_t)pts[j].x * (int64_t)pts[i].y;
  }
  return acc;
}

int64_t signed_area2_soa(const int32_t *xs, const int32_t *ys, size_t n) {
  if (n < 3)
    return 0;
  int64_t acc = 0;
  for (size_t i = 0; i + 1 < n; ++i) {
    acc += (int64_t)xs[i] * (int64_t)ys[i + 1] -
           (int64_t)xs[i + 1] * (int64_t)ys[i];
  }
  acc += (int64_t)xs[n - 1] * (int64_t)ys[0] -
         (int64_t)xs[0] * (int64_t)ys[n - 1];
  return acc;
}

int64_t signed_area2_interleaved(const int32_t *xy, size_t n) {
  if (n < 3)
    return 0;
  int64_t acc = 0;
  for (size_t i = 0; i + 1 < n; ++i) {
    size_t a = i * 2;
    size_t b = a + 2;
    acc += (int64_t)xy[a] * (int64_t)xy[b + 1] -
           (int64_t)xy[b] * (int64_t)xy[a + 1];
  }
  size_t last = (n - 1) * 2;
  acc += (int64_t)xy[last] * (int64_t)xy[1] -
         (int64_t)xy[0] * (int64_t)xy[last + 1];
  return acc;
}

int64_t signed_area2_pointer_walk(const Point2i *pts, size_t n) {
  if (n < 3)
    return 0;
  int64_t acc = 0;
  const Point2i *p = pts;
  const Point2i *end = pts + n - 1;
  while (p != end) {
    const Point2i *q = p + 1;
    acc += (int64_t)p->x * (int64_t)q->y - (int64_t)q->x * (int64_t)p->y;
    p = q;
  }
  acc += (int64_t)end->x * (int64_t)pts->y -
         (int64_t)pts->x * (int64_t)end->y;
  return acc;
}

int64_t signed_area2_reverse(const Point2i *pts, size_t n) {
  if (n < 3)
    return 0;
  int64_t acc = (int64_t)pts[n - 1].x * (int64_t)pts[0].y -
                (int64_t)pts[0].x * (int64_t)pts[n - 1].y;
  size_t i = n - 1;
  while (i > 0) {
    size_t j = i - 1;
    acc += (int64_t)pts[j].x * (int64_t)pts[i].y -
           (int64_t)pts[i].x * (int64_t)pts[j].y;
    i = j;
  }
  return acc;
}

int64_t signed_area2_unrolled2(const Point2i *pts, size_t n) {
  if (n < 3)
    return 0;
  int64_t acc0 = 0;
  int64_t acc1 = 0;
  size_t i = 0;
  for (; i + 2 < n; i += 2) {
    acc0 += (int64_t)pts[i].x * (int64_t)pts[i + 1].y -
            (int64_t)pts[i + 1].x * (int64_t)pts[i].y;
    acc1 += (int64_t)pts[i + 1].x * (int64_t)pts[i + 2].y -
            (int64_t)pts[i + 2].x * (int64_t)pts[i + 1].y;
  }
  for (; i + 1 < n; ++i) {
    acc0 += (int64_t)pts[i].x * (int64_t)pts[i + 1].y -
            (int64_t)pts[i + 1].x * (int64_t)pts[i].y;
  }
  acc1 += (int64_t)pts[n - 1].x * (int64_t)pts[0].y -
          (int64_t)pts[0].x * (int64_t)pts[n - 1].y;
  return acc0 + acc1;
}

int64_t signed_area2_trapezoid(const Point2i *pts, size_t n) {
  if (n < 3)
    return 0;
  int64_t acc = 0;
  size_t prev = n - 1;
  for (size_t i = 0; i < n; ++i) {
    int64_t dy = (int64_t)pts[i].y + (int64_t)pts[prev].y;
    int64_t dx = (int64_t)pts[prev].x - (int64_t)pts[i].x;
    acc += dy * dx;
    prev = i;
  }
  return acc;
}

int64_t signed_area2_origin_shifted(const Point2i *pts, size_t n) {
  if (n < 3)
    return 0;
  int64_t ox = (int64_t)pts[0].x;
  int64_t oy = (int64_t)pts[0].y;
  int64_t acc = 0;
  for (size_t i = 1; i + 1 < n; ++i) {
    int64_t ax = (int64_t)pts[i].x - ox;
    int64_t ay = (int64_t)pts[i].y - oy;
    int64_t bx = (int64_t)pts[i + 1].x - ox;
    int64_t by = (int64_t)pts[i + 1].y - oy;
    acc += ax * by - ay * bx;
  }
  return acc;
}

int64_t signed_area2_split_terms(const Point2i *pts, size_t n) {
  if (n < 3)
    return 0;
  int64_t pos = 0;
  int64_t neg = 0;
  size_t prev = n - 1;
  for (size_t i = 0; i < n; ++i) {
    pos += (int64_t)pts[prev].x * (int64_t)pts[i].y;
    neg += (int64_t)pts[i].x * (int64_t)pts[prev].y;
    prev = i;
  }
  return pos - neg;
}

uint64_t abs_area2_branchless(const Point2i *pts, size_t n) {
  int64_t s = signed_area2_prev_wrap(pts, n);
  uint64_t u = (uint64_t)s;
  uint64_t mask = (uint64_t)0 - (uint64_t)(s < 0);
  return (u ^ mask) - mask;
}

int main(int argc, char **argv) {
  enum { N = 32 };
  Point2i pts[N];
  int32_t xs[N];
  int32_t ys[N];
  int32_t xy[N * 2];
  int32_t seed = (int32_t)argc * 7 + (int32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < N; ++i) {
    int32_t side = (int32_t)(i / 8);
    int32_t step = (int32_t)(i % 8) * 16 - 64;
    int32_t wobble = ((seed + (int32_t)i * 13) & 15) - 7;
    int32_t x = 0;
    int32_t y = 0;
    if (side == 0) {
      x = step;
      y = -64 + wobble;
    } else if (side == 1) {
      x = 64 + wobble;
      y = step;
    } else if (side == 2) {
      x = -step;
      y = 64 + wobble;
    } else {
      x = -64 + wobble;
      y = -step;
    }
    pts[i].x = x;
    pts[i].y = y;
    xs[i] = x;
    ys[i] = y;
    xy[i * 2] = x;
    xy[i * 2 + 1] = y;
  }

  uint64_t acc = 0;
  acc += (uint64_t)signed_area2_mod_index(pts, N);
  acc += (uint64_t)signed_area2_prev_wrap(pts, N);
  acc += (uint64_t)signed_area2_branch_wrap(pts, N);
  acc += (uint64_t)signed_area2_soa(xs, ys, N);
  acc += (uint64_t)signed_area2_interleaved(xy, N);
  acc += (uint64_t)signed_area2_pointer_walk(pts, N);
  acc += (uint64_t)signed_area2_reverse(pts, N);
  acc += (uint64_t)signed_area2_unrolled2(pts, N);
  acc += (uint64_t)signed_area2_trapezoid(pts, N);
  acc += (uint64_t)signed_area2_origin_shifted(pts, N);
  acc += (uint64_t)signed_area2_split_terms(pts, N);
  acc += abs_area2_branchless(pts, N);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
