#include <stddef.h>
#include <stdint.h>

typedef struct Point {
  int32_t x;
  int32_t y;
} Point;

// Variants contrast decision updates, octant symmetry writes, fills, and output layout.
static uint32_t plot_clipped(uint8_t *grid, size_t w, size_t h, int32_t x,
                             int32_t y, uint8_t val) {
  if (x >= 0 && y >= 0 && (size_t)x < w && (size_t)y < h) {
    grid[(size_t)y * w + (size_t)x] = val;
    return 1u;
  }
  return 0u;
}

static uint32_t plot_octants(uint8_t *grid, size_t w, size_t h, int32_t cx,
                             int32_t cy, int32_t x, int32_t y, uint8_t val) {
  uint32_t n = 0;
  n += plot_clipped(grid, w, h, cx + x, cy + y, val);
  n += plot_clipped(grid, w, h, cx - x, cy + y, val);
  n += plot_clipped(grid, w, h, cx + x, cy - y, val);
  n += plot_clipped(grid, w, h, cx - x, cy - y, val);
  n += plot_clipped(grid, w, h, cx + y, cy + x, val);
  n += plot_clipped(grid, w, h, cx - y, cy + x, val);
  n += plot_clipped(grid, w, h, cx + y, cy - x, val);
  n += plot_clipped(grid, w, h, cx - y, cy - x, val);
  return n;
}

uint32_t circle_midpoint_classic(uint8_t *grid, size_t w, size_t h, int32_t cx,
                                 int32_t cy, int32_t r) {
  int32_t x = 0;
  int32_t y = r;
  int32_t d = 1 - r;
  uint32_t count = 0;
  while (x <= y) {
    count += plot_octants(grid, w, h, cx, cy, x, y, 1u);
    if (d < 0) {
      d += 2 * x + 3;
    } else {
      d += 2 * (x - y) + 5;
      y -= 1;
    }
    x += 1;
  }
  return count;
}

uint32_t circle_midpoint_incremental(uint8_t *grid, size_t w, size_t h,
                                     int32_t cx, int32_t cy, int32_t r) {
  int32_t x = 0;
  int32_t y = r;
  int32_t d = 1 - r;
  int32_t dd_x = 3;
  int32_t dd_y = 2 - 2 * r;
  uint32_t count = 0;
  while (x <= y) {
    count += plot_octants(grid, w, h, cx, cy, x, y, 2u);
    if (d < 0) {
      d += dd_x;
    } else {
      d += dd_x + dd_y;
      dd_y += 2;
      y -= 1;
    }
    dd_x += 2;
    x += 1;
  }
  return count;
}

uint32_t circle_bresenham_err(uint8_t *grid, size_t w, size_t h, int32_t cx,
                              int32_t cy, int32_t r) {
  int32_t x = 0;
  int32_t y = r;
  int32_t d = 3 - 2 * r;
  uint32_t count = 0;
  while (x <= y) {
    count += plot_octants(grid, w, h, cx, cy, x, y, 3u);
    if (d <= 0) {
      d += 4 * x + 6;
    } else {
      d += 4 * (x - y) + 10;
      y -= 1;
    }
    x += 1;
  }
  return count;
}

uint32_t circle_midpoint_branchless(uint8_t *grid, size_t w, size_t h,
                                    int32_t cx, int32_t cy, int32_t r) {
  int32_t x = 0;
  int32_t y = r;
  int32_t d = 1 - r;
  uint32_t count = 0;
  while (x <= y) {
    count += plot_octants(grid, w, h, cx, cy, x, y, 4u);
    int32_t step_y = d >= 0 ? 1 : 0;
    d += 2 * x + 3 - step_y * (2 * y - 2);
    y -= step_y;
    x += 1;
  }
  return count;
}

uint32_t circle_midpoint_unique_axes(uint8_t *grid, size_t w, size_t h,
                                     int32_t cx, int32_t cy, int32_t r) {
  int32_t x = 0;
  int32_t y = r;
  int32_t d = 1 - r;
  uint32_t count = 0;
  while (x <= y) {
    if (x == 0) {
      count += plot_clipped(grid, w, h, cx, cy + y, 5u);
      count += plot_clipped(grid, w, h, cx, cy - y, 5u);
      count += plot_clipped(grid, w, h, cx + y, cy, 5u);
      count += plot_clipped(grid, w, h, cx - y, cy, 5u);
    } else if (x == y) {
      count += plot_clipped(grid, w, h, cx + x, cy + y, 5u);
      count += plot_clipped(grid, w, h, cx - x, cy + y, 5u);
      count += plot_clipped(grid, w, h, cx + x, cy - y, 5u);
      count += plot_clipped(grid, w, h, cx - x, cy - y, 5u);
    } else {
      count += plot_octants(grid, w, h, cx, cy, x, y, 5u);
    }
    if (d < 0) {
      d += 2 * x + 3;
    } else {
      d += 2 * (x - y) + 5;
      y -= 1;
    }
    x += 1;
  }
  return count;
}

uint32_t circle_midpoint_row_ptrs(uint8_t *grid, size_t w, size_t h, int32_t cx,
                                  int32_t cy, int32_t r) {
  if (cx < r || cy < r || (size_t)(cx + r) >= w || (size_t)(cy + r) >= h)
    return 0u;
  int32_t x = 0;
  int32_t y = r;
  int32_t d = 1 - r;
  uint32_t count = 0;
  while (x <= y) {
    uint8_t *rp_y = grid + (size_t)(cy + y) * w + (size_t)cx;
    uint8_t *rm_y = grid + (size_t)(cy - y) * w + (size_t)cx;
    uint8_t *rp_x = grid + (size_t)(cy + x) * w + (size_t)cx;
    uint8_t *rm_x = grid + (size_t)(cy - x) * w + (size_t)cx;
    rp_y[x] = 6u; rp_y[-x] = 6u;
    rm_y[x] = 6u; rm_y[-x] = 6u;
    rp_x[y] = 6u; rp_x[-y] = 6u;
    rm_x[y] = 6u; rm_x[-y] = 6u;
    count += 8u;
    if (d < 0) { d += 2 * x + 3; } else { d += 2 * (x - y) + 5; y -= 1; }
    x += 1;
  }
  return count;
}

static uint32_t hline(uint8_t *grid, size_t w, size_t h, int32_t x0, int32_t x1,
                      int32_t y, uint8_t val) {
  if (y < 0 || (size_t)y >= h)
    return 0u;
  if (x0 < 0) x0 = 0;
  if ((size_t)x1 >= w) x1 = (int32_t)w - 1;
  uint32_t n = 0;
  uint8_t *row = grid + (size_t)y * w;
  for (int32_t x = x0; x <= x1; ++x) {
    row[x] = val;
    n += 1u;
  }
  return n;
}

uint32_t circle_filled_scanlines(uint8_t *grid, size_t w, size_t h, int32_t cx,
                                 int32_t cy, int32_t r) {
  int32_t x = 0;
  int32_t y = r;
  int32_t d = 1 - r;
  uint32_t count = 0;
  while (x <= y) {
    count += hline(grid, w, h, cx - x, cx + x, cy + y, 7u);
    count += hline(grid, w, h, cx - x, cx + x, cy - y, 7u);
    count += hline(grid, w, h, cx - y, cx + y, cy + x, 7u);
    count += hline(grid, w, h, cx - y, cx + y, cy - x, 7u);
    if (d < 0) { d += 2 * x + 3; } else { d += 2 * (x - y) + 5; y -= 1; }
    x += 1;
  }
  return count;
}

uint32_t circle_filled_no_overlap(uint8_t *grid, size_t w, size_t h, int32_t cx,
                                  int32_t cy, int32_t r) {
  int32_t x = 0;
  int32_t y = r;
  int32_t d = 1 - r;
  int32_t prev_y = -1;
  uint32_t count = 0;
  while (x <= y) {
    if (x != 0) {
      count += hline(grid, w, h, cx - y, cx + y, cy + x, 8u);
      count += hline(grid, w, h, cx - y, cx + y, cy - x, 8u);
    } else {
      count += hline(grid, w, h, cx - y, cx + y, cy, 8u);
    }
    if (y != prev_y && y > x) {
      count += hline(grid, w, h, cx - x, cx + x, cy + y, 8u);
      count += hline(grid, w, h, cx - x, cx + x, cy - y, 8u);
      prev_y = y;
    }
    if (d < 0) { d += 2 * x + 3; } else { d += 2 * (x - y) + 5; y -= 1; }
    x += 1;
  }
  return count;
}

uint32_t circle_annulus_sq_test(uint8_t *grid, size_t w, size_t h, int32_t cx,
                                int32_t cy, int32_t r_in, int32_t r_out) {
  int64_t inner = (int64_t)r_in * r_in;
  int64_t outer = (int64_t)r_out * r_out;
  uint32_t count = 0;
  for (int32_t dy = -r_out; dy <= r_out; ++dy) {
    int64_t dy2 = (int64_t)dy * dy;
    for (int32_t dx = -r_out; dx <= r_out; ++dx) {
      int64_t dist2 = dy2 + (int64_t)dx * dx;
      if (dist2 >= inner && dist2 <= outer)
        count += plot_clipped(grid, w, h, cx + dx, cy + dy, 9u);
    }
  }
  return count;
}

size_t circle_octant_record_aos(Point *out, size_t cap, int32_t r) {
  int32_t x = 0;
  int32_t y = r;
  int32_t d = 1 - r;
  size_t n = 0;
  while (x <= y && n < cap) {
    out[n].x = x;
    out[n].y = y;
    n += 1u;
    if (d < 0) { d += 2 * x + 3; } else { d += 2 * (x - y) + 5; y -= 1; }
    x += 1;
  }
  return n;
}

size_t circle_octant_record_soa(int32_t *xs, int32_t *ys, size_t cap,
                                int32_t r) {
  int32_t x = 0;
  int32_t y = r;
  int32_t d = 1 - r;
  size_t n = 0;
  while (x <= y && n < cap) {
    xs[n] = x;
    ys[n] = y;
    n += 1u;
    if (d < 0) { d += 2 * x + 3; } else { d += 2 * (x - y) + 5; y -= 1; }
    x += 1;
  }
  return n;
}

uint32_t circle_midpoint_checksum(int32_t cx, int32_t cy, int32_t r) {
  int32_t x = 0;
  int32_t y = r;
  int32_t d = 1 - r;
  uint32_t acc = 0;
  while (x <= y) {
    acc = acc * 17u + (uint32_t)(cx + x + 64) + (uint32_t)(cy + y + 64) * 3u;
    if (d < 0) { d += 2 * x + 3; } else { d += 2 * (x - y) + 5; y -= 1; }
    x += 1;
  }
  return acc;
}

int main(int argc, char **argv) {
  enum { W = 40, H = 40 };
  uint8_t grid[W * H];
  Point pts[32];
  int32_t xs[32];
  int32_t ys[32];
  for (size_t i = 0; i < W * H; ++i)
    grid[i] = 0u;
  int32_t seed = (int32_t)((unsigned)argc + (unsigned char)argv[0][0]) & 7;
  int32_t cx = 18 + (seed & 3);
  int32_t cy = 18 + ((seed >> 1) & 3);
  int32_t r = 7 + (seed & 7);
  uint32_t sum = 0;
  sum += circle_midpoint_classic(grid, W, H, cx, cy, r);
  sum += circle_midpoint_incremental(grid, W, H, cx, cy, r + 1);
  sum += circle_bresenham_err(grid, W, H, cx, cy, r + 2);
  sum += circle_midpoint_branchless(grid, W, H, cx, cy, r);
  sum += circle_midpoint_unique_axes(grid, W, H, cx, cy, r - 1);
  sum += circle_midpoint_row_ptrs(grid, W, H, cx, cy, r - 2);
  sum += circle_filled_scanlines(grid, W, H, cx, cy, r - 3);
  sum += circle_filled_no_overlap(grid, W, H, cx, cy, r - 2);
  sum += circle_annulus_sq_test(grid, W, H, cx, cy, r - 2, r + 1);
  size_t na = circle_octant_record_aos(pts, 32, r);
  size_t ns = circle_octant_record_soa(xs, ys, 32, r);
  for (size_t i = 0; i < na; ++i)
    sum += (uint32_t)(pts[i].x + pts[i].y);
  for (size_t i = 0; i < ns; ++i)
    sum += (uint32_t)(xs[i] ^ ys[i]);
  sum += circle_midpoint_checksum(cx, cy, r);
  for (size_t i = 0; i < W * H; ++i)
    sum += grid[i];
  return (int)(sum & 0x7fu) + (argv[0][0] == 0);
}
