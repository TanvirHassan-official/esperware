#include <stddef.h>
#include <stdint.h>

typedef struct Point {
  int32_t x;
  int32_t y;
} Point;

// Fixed-point DDA variants avoid libm while contrasting rounding, layout, and shading.
static int32_t abs_i32(int32_t v) {
  return v < 0 ? -v : v;
}

static int32_t round_div_pos(int64_t num, int64_t den) {
  if (num >= 0)
    return (int32_t)((num + den / 2) / den);
  return (int32_t)(-(((-num) + den / 2) / den));
}

uint32_t dda_q16_trunc(uint8_t *grid, size_t w, size_t h, int32_t x0,
                       int32_t y0, int32_t x1, int32_t y1) {
  int32_t dx = x1 - x0;
  int32_t dy = y1 - y0;
  int32_t adx = abs_i32(dx);
  int32_t ady = abs_i32(dy);
  int32_t steps = adx >= ady ? adx : ady;
  if (steps == 0) {
    if (x0 >= 0 && y0 >= 0 && (size_t)x0 < w && (size_t)y0 < h)
      grid[(size_t)y0 * w + (size_t)x0] = 1u;
    return 1u;
  }
  int64_t x = (int64_t)x0 * 65536;
  int64_t y = (int64_t)y0 * 65536;
  int64_t xinc = ((int64_t)dx * 65536) / steps;
  int64_t yinc = ((int64_t)dy * 65536) / steps;
  uint32_t count = 0;
  for (int32_t i = 0; i <= steps; ++i) {
    int32_t px = (int32_t)(x / 65536);
    int32_t py = (int32_t)(y / 65536);
    if (px >= 0 && py >= 0 && (size_t)px < w && (size_t)py < h) {
      grid[(size_t)py * w + (size_t)px] = 1u;
      count += 1u;
    }
    x += xinc;
    y += yinc;
  }
  return count;
}

uint32_t dda_q16_round(uint8_t *grid, size_t w, size_t h, int32_t x0,
                       int32_t y0, int32_t x1, int32_t y1) {
  int32_t dx = x1 - x0;
  int32_t dy = y1 - y0;
  int32_t steps = abs_i32(dx) >= abs_i32(dy) ? abs_i32(dx) : abs_i32(dy);
  if (steps == 0)
    return 0u;
  int64_t x = (int64_t)x0 * 65536;
  int64_t y = (int64_t)y0 * 65536;
  int64_t xinc = ((int64_t)dx * 65536) / steps;
  int64_t yinc = ((int64_t)dy * 65536) / steps;
  uint32_t count = 0;
  for (int32_t i = 0; i <= steps; ++i) {
    int32_t px = round_div_pos(x, 65536);
    int32_t py = round_div_pos(y, 65536);
    if (px >= 0 && py >= 0 && (size_t)px < w && (size_t)py < h) {
      grid[(size_t)py * w + (size_t)px] = 2u;
      count += 1u;
    }
    x += xinc;
    y += yinc;
  }
  return count;
}

uint32_t dda_q8_round(uint8_t *grid, size_t w, size_t h, int32_t x0, int32_t y0,
                      int32_t x1, int32_t y1) {
  int32_t dx = x1 - x0;
  int32_t dy = y1 - y0;
  int32_t steps = abs_i32(dx) >= abs_i32(dy) ? abs_i32(dx) : abs_i32(dy);
  if (steps == 0)
    return 0u;
  int32_t x = x0 * 256;
  int32_t y = y0 * 256;
  int32_t xinc = (dx * 256) / steps;
  int32_t yinc = (dy * 256) / steps;
  uint32_t count = 0;
  for (int32_t i = 0; i <= steps; ++i) {
    int32_t px = round_div_pos(x, 256);
    int32_t py = round_div_pos(y, 256);
    if (px >= 0 && py >= 0 && (size_t)px < w && (size_t)py < h) {
      grid[(size_t)py * w + (size_t)px] = 3u;
      count += 1u;
    }
    x += xinc;
    y += yinc;
  }
  return count;
}

uint32_t dda_q16_ptr_walk(uint8_t *grid, size_t w, size_t h, int32_t x0,
                          int32_t y0, int32_t x1, int32_t y1) {
  int32_t dx = x1 - x0;
  int32_t dy = y1 - y0;
  int32_t steps = abs_i32(dx) >= abs_i32(dy) ? abs_i32(dx) : abs_i32(dy);
  if (steps == 0)
    return 0u;
  int64_t x = (int64_t)x0 * 65536;
  int64_t y = (int64_t)y0 * 65536;
  int64_t xinc = ((int64_t)dx * 65536) / steps;
  int64_t yinc = ((int64_t)dy * 65536) / steps;
  uint32_t count = 0;
  for (int32_t i = 0; i <= steps; ++i) {
    int32_t px = round_div_pos(x, 65536);
    int32_t py = round_div_pos(y, 65536);
    if (px >= 0 && py >= 0 && (size_t)px < w && (size_t)py < h) {
      uint8_t *p = grid + (size_t)py * w + (size_t)px;
      *p = 4u;
      count += 1u;
    }
    x += xinc;
    y += yinc;
  }
  return count;
}

uint32_t dda_q16_split_major(uint8_t *grid, size_t w, size_t h, int32_t x0,
                             int32_t y0, int32_t x1, int32_t y1) {
  int32_t dx = x1 - x0;
  int32_t dy = y1 - y0;
  int32_t adx = abs_i32(dx);
  int32_t ady = abs_i32(dy);
  uint32_t count = 0;
  if (adx == 0 && ady == 0)
    return 0u;
  if (adx >= ady) {
    int32_t sx = dx >= 0 ? 1 : -1;
    int64_t y = (int64_t)y0 * 65536;
    int64_t yinc = ((int64_t)dy * 65536) / adx;
    for (int32_t i = 0; i <= adx; ++i) {
      int32_t py = round_div_pos(y, 65536);
      if (x0 >= 0 && py >= 0 && (size_t)x0 < w && (size_t)py < h) {
        grid[(size_t)py * w + (size_t)x0] = 5u;
        count += 1u;
      }
      x0 += sx;
      y += yinc;
    }
  } else {
    int32_t sy = dy >= 0 ? 1 : -1;
    int64_t x = (int64_t)x0 * 65536;
    int64_t xinc = ((int64_t)dx * 65536) / ady;
    for (int32_t i = 0; i <= ady; ++i) {
      int32_t px = round_div_pos(x, 65536);
      if (px >= 0 && y0 >= 0 && (size_t)px < w && (size_t)y0 < h) {
        grid[(size_t)y0 * w + (size_t)px] = 5u;
        count += 1u;
      }
      y0 += sy;
      x += xinc;
    }
  }
  return count;
}

uint32_t dda_q16_branchless_clip(uint8_t *grid, size_t w, size_t h, int32_t x0,
                                 int32_t y0, int32_t x1, int32_t y1) {
  int32_t dx = x1 - x0;
  int32_t dy = y1 - y0;
  int32_t steps = abs_i32(dx) >= abs_i32(dy) ? abs_i32(dx) : abs_i32(dy);
  if (steps == 0)
    return 0u;
  int64_t x = (int64_t)x0 * 65536;
  int64_t y = (int64_t)y0 * 65536;
  int64_t xinc = ((int64_t)dx * 65536) / steps;
  int64_t yinc = ((int64_t)dy * 65536) / steps;
  uint32_t count = 0;
  for (int32_t i = 0; i <= steps; ++i) {
    int32_t px = round_div_pos(x, 65536);
    int32_t py = round_div_pos(y, 65536);
    uint32_t in_b = (uint32_t)((uint32_t)px < w) & (uint32_t)((uint32_t)py < h);
    if (in_b != 0u)
      grid[(size_t)py * w + (size_t)px] = 6u;
    count += in_b;
    x += xinc;
    y += yinc;
  }
  return count;
}

uint32_t dda_q16_saturate_add(uint8_t *grid, size_t w, size_t h, int32_t x0,
                              int32_t y0, int32_t x1, int32_t y1,
                              uint8_t delta) {
  int32_t dx = x1 - x0;
  int32_t dy = y1 - y0;
  int32_t steps = abs_i32(dx) >= abs_i32(dy) ? abs_i32(dx) : abs_i32(dy);
  if (steps == 0)
    return 0u;
  int64_t x = (int64_t)x0 * 65536;
  int64_t y = (int64_t)y0 * 65536;
  int64_t xinc = ((int64_t)dx * 65536) / steps;
  int64_t yinc = ((int64_t)dy * 65536) / steps;
  uint32_t acc = 0;
  for (int32_t i = 0; i <= steps; ++i) {
    int32_t px = round_div_pos(x, 65536);
    int32_t py = round_div_pos(y, 65536);
    if (px >= 0 && py >= 0 && (size_t)px < w && (size_t)py < h) {
      size_t idx = (size_t)py * w + (size_t)px;
      uint32_t val = (uint32_t)grid[idx] + delta;
      grid[idx] = val > 255u ? 255u : (uint8_t)val;
      acc += grid[idx];
    }
    x += xinc;
    y += yinc;
  }
  return acc;
}

uint32_t dda_q16_gradient(uint8_t *grid, size_t w, size_t h, int32_t x0,
                          int32_t y0, int32_t x1, int32_t y1, uint8_t c0,
                          uint8_t c1) {
  int32_t dx = x1 - x0;
  int32_t dy = y1 - y0;
  int32_t steps = abs_i32(dx) >= abs_i32(dy) ? abs_i32(dx) : abs_i32(dy);
  if (steps == 0)
    return 0u;
  int64_t x = (int64_t)x0 * 65536;
  int64_t y = (int64_t)y0 * 65536;
  int64_t c = (int64_t)c0 * 65536;
  int64_t xinc = ((int64_t)dx * 65536) / steps;
  int64_t yinc = ((int64_t)dy * 65536) / steps;
  int64_t cinc = (((int64_t)c1 - (int64_t)c0) * 65536) / steps;
  uint32_t acc = 0;
  for (int32_t i = 0; i <= steps; ++i) {
    int32_t px = round_div_pos(x, 65536);
    int32_t py = round_div_pos(y, 65536);
    int32_t cv = round_div_pos(c, 65536);
    if (cv < 0) cv = 0;
    if (cv > 255) cv = 255;
    if (px >= 0 && py >= 0 && (size_t)px < w && (size_t)py < h) {
      grid[(size_t)py * w + (size_t)px] = (uint8_t)cv;
      acc += (uint32_t)cv;
    }
    x += xinc;
    y += yinc;
    c += cinc;
  }
  return acc;
}

uint32_t dda_q16_aa_pair(uint8_t *grid, size_t w, size_t h, int32_t x0,
                         int32_t y0, int32_t x1, int32_t y1) {
  int32_t dx = x1 - x0;
  int32_t dy = y1 - y0;
  if (dx <= 0 || abs_i32(dy) > dx)
    return 0u;
  int64_t y = (int64_t)y0 * 256;
  int64_t yinc = ((int64_t)dy * 256) / dx;
  uint32_t acc = 0;
  for (int32_t x = x0; x <= x1; ++x) {
    if (y >= 0 && x >= 0 && (size_t)x < w) {
      int32_t py = (int32_t)(y / 256);
      uint8_t frac = (uint8_t)((uint64_t)y & 255u);
      uint8_t inv = (uint8_t)(255u - frac);
      if ((size_t)py < h) {
        grid[(size_t)py * w + (size_t)x] = inv;
        acc += inv;
      }
      if ((size_t)(py + 1) < h) {
        grid[(size_t)(py + 1) * w + (size_t)x] = frac;
        acc += frac;
      }
    }
    y += yinc;
  }
  return acc;
}

uint32_t dda_q16_unroll2(uint8_t *grid, size_t w, size_t h, int32_t x0,
                         int32_t y0, int32_t x1, int32_t y1) {
  int32_t dx = x1 - x0;
  int32_t dy = y1 - y0;
  int32_t steps = abs_i32(dx) >= abs_i32(dy) ? abs_i32(dx) : abs_i32(dy);
  if (steps == 0)
    return 0u;
  int64_t x = (int64_t)x0 * 65536;
  int64_t y = (int64_t)y0 * 65536;
  int64_t xinc = ((int64_t)dx * 65536) / steps;
  int64_t yinc = ((int64_t)dy * 65536) / steps;
  uint32_t count = 0;
  int32_t i = 0;
  for (; i + 1 <= steps; i += 2) {
    int32_t px0 = round_div_pos(x, 65536);
    int32_t py0 = round_div_pos(y, 65536);
    if (px0 >= 0 && py0 >= 0 && (size_t)px0 < w && (size_t)py0 < h) {
      grid[(size_t)py0 * w + (size_t)px0] = 7u;
      count += 1u;
    }
    int32_t px1 = round_div_pos(x + xinc, 65536);
    int32_t py1 = round_div_pos(y + yinc, 65536);
    if (px1 >= 0 && py1 >= 0 && (size_t)px1 < w && (size_t)py1 < h) {
      grid[(size_t)py1 * w + (size_t)px1] = 7u;
      count += 1u;
    }
    x += 2 * xinc;
    y += 2 * yinc;
  }
  if (i <= steps) {
    int32_t px = round_div_pos(x, 65536);
    int32_t py = round_div_pos(y, 65536);
    if (px >= 0 && py >= 0 && (size_t)px < w && (size_t)py < h) {
      grid[(size_t)py * w + (size_t)px] = 7u;
      count += 1u;
    }
  }
  return count;
}

size_t dda_q16_record_aos(Point *out, size_t cap, int32_t x0, int32_t y0,
                          int32_t x1, int32_t y1) {
  int32_t dx = x1 - x0;
  int32_t dy = y1 - y0;
  int32_t steps = abs_i32(dx) >= abs_i32(dy) ? abs_i32(dx) : abs_i32(dy);
  if (steps == 0)
    return 0u;
  int64_t x = (int64_t)x0 * 65536;
  int64_t y = (int64_t)y0 * 65536;
  int64_t xinc = ((int64_t)dx * 65536) / steps;
  int64_t yinc = ((int64_t)dy * 65536) / steps;
  size_t n = 0;
  for (int32_t i = 0; i <= steps && n < cap; ++i) {
    out[n].x = round_div_pos(x, 65536);
    out[n].y = round_div_pos(y, 65536);
    n += 1u;
    x += xinc;
    y += yinc;
  }
  return n;
}

size_t dda_q16_record_soa(int32_t *xs, int32_t *ys, size_t cap, int32_t x0,
                          int32_t y0, int32_t x1, int32_t y1) {
  int32_t dx = x1 - x0;
  int32_t dy = y1 - y0;
  int32_t steps = abs_i32(dx) >= abs_i32(dy) ? abs_i32(dx) : abs_i32(dy);
  if (steps == 0)
    return 0u;
  int64_t x = (int64_t)x0 * 65536;
  int64_t y = (int64_t)y0 * 65536;
  int64_t xinc = ((int64_t)dx * 65536) / steps;
  int64_t yinc = ((int64_t)dy * 65536) / steps;
  size_t n = 0;
  for (int32_t i = 0; i <= steps && n < cap; ++i) {
    xs[n] = round_div_pos(x, 65536);
    ys[n] = round_div_pos(y, 65536);
    n += 1u;
    x += xinc;
    y += yinc;
  }
  return n;
}

int main(int argc, char **argv) {
  enum { W = 32, H = 32 };
  uint8_t grid[W * H];
  Point pts[64];
  int32_t xs[64];
  int32_t ys[64];
  for (size_t i = 0; i < W * H; ++i)
    grid[i] = 0u;
  int32_t seed = (int32_t)((unsigned)argc + (unsigned char)argv[0][0]) & 7;
  int32_t x0 = seed;
  int32_t y0 = (seed + 1) & 7;
  int32_t x1 = 22 + (seed & 7);
  int32_t y1 = y0 + 9 + (seed & 3);
  uint32_t sum = 0;
  sum += dda_q16_trunc(grid, W, H, x0, y0, x1, y1);
  sum += dda_q16_round(grid, W, H, x0, y0 + 2, x1, y1 + 2);
  sum += dda_q8_round(grid, W, H, x1, y0, x0, y1);
  sum += dda_q16_ptr_walk(grid, W, H, x0, y1, x1, y0);
  sum += dda_q16_split_major(grid, W, H, 3, 2, 11, 29);
  sum += dda_q16_branchless_clip(grid, W, H, -3, y0, x1 + 4, y1);
  sum += dda_q16_saturate_add(grid, W, H, x0, 12, x1, 24, 40u);
  sum += dda_q16_gradient(grid, W, H, x0, 18, x1, 28, 10u, 220u);
  sum += dda_q16_aa_pair(grid, W, H, x0, 4, x1, 14);
  sum += dda_q16_unroll2(grid, W, H, x0, 8, x1, 16);
  size_t na = dda_q16_record_aos(pts, 64, x0, y0, x1, y1);
  size_t ns = dda_q16_record_soa(xs, ys, 64, x0, y0, x1, y1);
  for (size_t i = 0; i < na; ++i)
    sum += (uint32_t)(pts[i].x + pts[i].y);
  for (size_t i = 0; i < ns; ++i)
    sum += (uint32_t)(xs[i] ^ ys[i]);
  for (size_t i = 0; i < W * H; ++i)
    sum += grid[i];
  return (int)(sum & 0x7fu) + (argv[0][0] == 0);
}
