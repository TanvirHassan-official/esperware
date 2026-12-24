#include <stddef.h>
#include <stdint.h>

#define LERP_SCALE 1024

// Contrasts lerp forms, clamping, inverse/remap, table lookup, bilinear, and batch.
int64_t lerp_classic(int64_t a, int64_t b, int64_t t) {
  return a + ((b - a) * t) / LERP_SCALE;
}

int64_t lerp_weighted(int64_t a, int64_t b, int64_t t) {
  return (a * (LERP_SCALE - t) + b * t) / LERP_SCALE;
}

int64_t lerp_clamped(int64_t a, int64_t b, int64_t t) {
  t = (t < 0) ? 0 : t;
  t = (t > LERP_SCALE) ? LERP_SCALE : t;
  return (a * (LERP_SCALE - t) + b * t) / LERP_SCALE;
}

int64_t lerp_rounded(int64_t a, int64_t b, int64_t t) {
  int64_t num = a * (LERP_SCALE - t) + b * t;
  if (num >= 0)
    return (num + LERP_SCALE / 2) / LERP_SCALE;
  return (num - LERP_SCALE / 2) / LERP_SCALE;
}

int64_t lerp_inv(int64_t a, int64_t b, int64_t v) {
  int64_t span = b - a;
  if (span == 0)
    return 0;
  return ((v - a) * LERP_SCALE) / span;
}

int64_t lerp_remap(int64_t v, int64_t in_lo, int64_t in_hi, int64_t out_lo,
                   int64_t out_hi) {
  int64_t t = lerp_inv(in_lo, in_hi, v);
  return lerp_clamped(out_lo, out_hi, t);
}

int64_t lerp_array_uniform(const int64_t *ys, size_t count, int64_t x_q10) {
  if (count == 0u)
    return 0;
  if (x_q10 <= 0)
    return ys[0];
  int64_t max_x = (int64_t)(count - 1u) * LERP_SCALE;
  if (x_q10 >= max_x)
    return ys[count - 1u];
  size_t idx = (size_t)(x_q10 / LERP_SCALE);
  int64_t frac = x_q10 - (int64_t)idx * LERP_SCALE;
  return lerp_weighted(ys[idx], ys[idx + 1u], frac);
}

int64_t lerp_table_linear_scan(const int64_t *xs, const int64_t *ys,
                               size_t count, int64_t x) {
  if (count == 0u)
    return 0;
  if (x <= xs[0])
    return ys[0];
  for (size_t i = 0; i + 1u < count; ++i) {
    if (x <= xs[i + 1u]) {
      int64_t t = lerp_inv(xs[i], xs[i + 1u], x);
      return lerp_weighted(ys[i], ys[i + 1u], t);
    }
  }
  return ys[count - 1u];
}

int64_t lerp_table_binary_search(const int64_t *xs, const int64_t *ys,
                                 size_t count, int64_t x) {
  if (count == 0u)
    return 0;
  if (x <= xs[0])
    return ys[0];
  if (x >= xs[count - 1u])
    return ys[count - 1u];
  size_t lo = 0u;
  size_t hi = count - 1u;
  while (lo + 1u < hi) {
    size_t mid = lo + (hi - lo) / 2u;
    if (xs[mid] <= x)
      lo = mid;
    else
      hi = mid;
  }
  int64_t t = lerp_inv(xs[lo], xs[hi], x);
  return lerp_weighted(ys[lo], ys[hi], t);
}

int64_t lerp_smoothstep(int64_t a, int64_t b, int64_t t) {
  t = (t < 0) ? 0 : t;
  t = (t > LERP_SCALE) ? LERP_SCALE : t;
  int64_t t2 = (t * t) / LERP_SCALE;
  int64_t s = (t2 * (3 * LERP_SCALE - 2 * t)) / LERP_SCALE;
  return lerp_weighted(a, b, s);
}

int64_t lerp_bilinear_flat(const int64_t *grid, size_t rows, size_t cols,
                           int64_t x_q10, int64_t y_q10) {
  if (rows < 2u || cols < 2u)
    return 0;
  size_t r = (x_q10 < 0) ? 0u : (size_t)(x_q10 / LERP_SCALE);
  size_t c = (y_q10 < 0) ? 0u : (size_t)(y_q10 / LERP_SCALE);
  if (r + 1u >= rows)
    r = rows - 2u;
  if (c + 1u >= cols)
    c = cols - 2u;
  int64_t tx = x_q10 - (int64_t)r * LERP_SCALE;
  int64_t ty = y_q10 - (int64_t)c * LERP_SCALE;
  int64_t top = lerp_weighted(grid[r * cols + c], grid[r * cols + c + 1u], ty);
  int64_t bot = lerp_weighted(grid[(r + 1u) * cols + c],
                              grid[(r + 1u) * cols + c + 1u], ty);
  return lerp_clamped(top, bot, tx);
}

int64_t lerp_trilinear_cell(const int64_t c[8], int64_t tx, int64_t ty,
                            int64_t tz) {
  int64_t c00 = lerp_weighted(c[0], c[1], tx);
  int64_t c10 = lerp_weighted(c[2], c[3], tx);
  int64_t c01 = lerp_weighted(c[4], c[5], tx);
  int64_t c11 = lerp_weighted(c[6], c[7], tx);
  int64_t c0 = lerp_weighted(c00, c10, ty);
  int64_t c1 = lerp_weighted(c01, c11, ty);
  return lerp_weighted(c0, c1, tz);
}

int64_t lerp_batch_pointer(const int64_t *a, const int64_t *b, int64_t *out,
                           size_t count, int64_t t) {
  const int64_t *pa = a;
  const int64_t *pb = b;
  int64_t *po = out;
  int64_t *end = out + count;
  int64_t sum = 0;
  while (po != end) {
    int64_t v = lerp_weighted(*pa++, *pb++, t);
    *po++ = v;
    sum += v;
  }
  return sum;
}

int main(int argc, char **argv) {
  int64_t base = (int64_t)(argc & 15);
  int64_t a = 100 + base * 13;
  int64_t b = 900 + base * 29;
  int64_t t = 256 + base * 32;
  int64_t xs[32];
  int64_t ys[32];
  int64_t bs[32];
  int64_t out[32];
  for (size_t i = 0; i < 32u; ++i) {
    xs[i] = (int64_t)(i * i) * 8 + (int64_t)i * 16;
    ys[i] = a + (int64_t)i * (20 + base);
    bs[i] = b - (int64_t)i * 11;
  }
  int64_t grid[64];
  for (size_t r = 0; r < 8u; ++r) {
    for (size_t c = 0; c < 8u; ++c)
      grid[r * 8u + c] = (int64_t)(r * 64u + c * 32u) + base * 17;
  }
  int64_t cube[8];
  for (size_t i = 0; i < 8u; ++i)
    cube[i] = (int64_t)i * 128 + base * 9;
  int64_t xq = xs[12] + (xs[13] - xs[12]) / 3;
  int64_t acc = 0;
  acc += lerp_classic(a, b, t);
  acc += lerp_weighted(a, b, t);
  acc += lerp_clamped(a, b, t + 1024);
  acc += lerp_rounded(a, b, t);
  acc += lerp_inv(a, b, a + (b - a) / 3);
  acc += lerp_remap(a + 200, a, b, 0, 2048);
  acc += lerp_array_uniform(ys, 32u, 12 * 1024 + t);
  acc += lerp_table_linear_scan(xs, ys, 32u, xq);
  acc += lerp_table_binary_search(xs, ys, 32u, xq);
  acc += lerp_smoothstep(a, b, t);
  acc += lerp_bilinear_flat(grid, 8u, 8u, 3 * 1024 + t, 4 * 1024 + t / 2);
  acc += lerp_trilinear_cell(cube, t, 512, 768);
  acc += lerp_batch_pointer(ys, bs, out, 32u, t);
  uint64_t mix = (uint64_t)acc ^ (uint64_t)(argv[0][0] == 0);
  return (int)(mix & 0x7fu);
}
