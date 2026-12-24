#include <stddef.h>
#include <stdint.h>

typedef struct Point {
  int32_t x;
  int32_t y;
} Point;

// Variants contrast octant specialization, branching, layout, and memory traffic.
static int32_t abs_i32(int32_t v) {
  return v < 0 ? -v : v;
}

uint32_t bresenham_octant0_branch(uint8_t *grid, size_t w, size_t h,
                                  int32_t x0, int32_t y0, int32_t x1,
                                  int32_t y1) {
  int32_t dx = x1 - x0;
  int32_t dy = y1 - y0;
  int32_t d = 2 * dy - dx;
  int32_t y = y0;
  uint32_t count = 0;
  for (int32_t x = x0; x <= x1; ++x) {
    if (x >= 0 && y >= 0 && (size_t)x < w && (size_t)y < h) {
      grid[(size_t)y * w + (size_t)x] = 1u;
      count += 1u;
    }
    if (d > 0) {
      y += 1;
      d += 2 * (dy - dx);
    } else {
      d += 2 * dy;
    }
  }
  return count;
}

uint32_t bresenham_octant0_branchless(uint8_t *grid, size_t w, size_t h,
                                      int32_t x0, int32_t y0, int32_t x1,
                                      int32_t y1) {
  int32_t dx = x1 - x0;
  int32_t dy = y1 - y0;
  int32_t d = 2 * dy - dx;
  int32_t y = y0;
  uint32_t count = 0;
  for (int32_t x = x0; x <= x1; ++x) {
    if (x >= 0 && y >= 0 && (size_t)x < w && (size_t)y < h) {
      grid[(size_t)y * w + (size_t)x] = 2u;
      count += 1u;
    }
    int32_t step = d > 0 ? 1 : 0;
    y += step;
    d += 2 * dy - 2 * dx * step;
  }
  return count;
}

uint32_t bresenham_octant0_ptr_stride(uint8_t *grid, size_t w, size_t h,
                                      int32_t x0, int32_t y0, int32_t x1,
                                      int32_t y1) {
  if (x0 < 0 || y0 < 0 || x1 < x0 || (size_t)x1 >= w || (size_t)y1 >= h)
    return 0u;
  int32_t dx = x1 - x0;
  int32_t dy = y1 - y0;
  int32_t d = 2 * dy - dx;
  uint8_t *p = grid + (size_t)y0 * w + (size_t)x0;
  uint32_t count = 0;
  for (int32_t i = 0; i <= dx; ++i) {
    *p = 3u;
    count += 1u;
    if (d > 0) {
      p += w + 1u;
      d += 2 * (dy - dx);
    } else {
      p += 1u;
      d += 2 * dy;
    }
  }
  return count;
}

uint32_t bresenham_octant0_unroll2(uint8_t *grid, size_t w, size_t h,
                                   int32_t x0, int32_t y0, int32_t x1,
                                   int32_t y1) {
  int32_t dx = x1 - x0;
  int32_t dy = y1 - y0;
  int32_t d = 2 * dy - dx;
  int32_t x = x0;
  int32_t y = y0;
  uint32_t count = 0;
  while (x + 1 <= x1) {
    if (x >= 0 && y >= 0 && (size_t)x < w && (size_t)y < h) {
      grid[(size_t)y * w + (size_t)x] = 4u;
      count += 1u;
    }
    int32_t s0 = d > 0 ? 1 : 0;
    y += s0;
    d += 2 * dy - 2 * dx * s0;
    x += 1;
    if (x >= 0 && y >= 0 && (size_t)x < w && (size_t)y < h) {
      grid[(size_t)y * w + (size_t)x] = 4u;
      count += 1u;
    }
    int32_t s1 = d > 0 ? 1 : 0;
    y += s1;
    d += 2 * dy - 2 * dx * s1;
    x += 1;
  }
  if (x <= x1 && x >= 0 && y >= 0 && (size_t)x < w && (size_t)y < h) {
    grid[(size_t)y * w + (size_t)x] = 4u;
    count += 1u;
  }
  return count;
}

uint32_t bresenham_all_octants_err(uint8_t *grid, size_t w, size_t h,
                                   int32_t x0, int32_t y0, int32_t x1,
                                   int32_t y1) {
  int32_t dx = abs_i32(x1 - x0);
  int32_t dy = abs_i32(y1 - y0);
  int32_t sx = x0 < x1 ? 1 : -1;
  int32_t sy = y0 < y1 ? 1 : -1;
  int32_t err = dx - dy;
  uint32_t count = 0;
  for (;;) {
    if (x0 >= 0 && y0 >= 0 && (size_t)x0 < w && (size_t)y0 < h) {
      grid[(size_t)y0 * w + (size_t)x0] = 5u;
      count += 1u;
    }
    if (x0 == x1 && y0 == y1)
      break;
    int32_t e2 = 2 * err;
    if (e2 > -dy) {
      err -= dy;
      x0 += sx;
    }
    if (e2 < dx) {
      err += dx;
      y0 += sy;
    }
  }
  return count;
}

uint32_t bresenham_all_octants_swap(uint8_t *grid, size_t w, size_t h,
                                    int32_t x0, int32_t y0, int32_t x1,
                                    int32_t y1) {
  int32_t steep = abs_i32(y1 - y0) > abs_i32(x1 - x0);
  if (steep) {
    int32_t t = x0; x0 = y0; y0 = t;
    t = x1; x1 = y1; y1 = t;
  }
  if (x0 > x1) {
    int32_t t = x0; x0 = x1; x1 = t;
    t = y0; y0 = y1; y1 = t;
  }
  int32_t dx = x1 - x0;
  int32_t dy = abs_i32(y1 - y0);
  int32_t err = dx / 2;
  int32_t sy = y0 < y1 ? 1 : -1;
  int32_t y = y0;
  uint32_t count = 0;
  for (int32_t x = x0; x <= x1; ++x) {
    int32_t px = steep ? y : x;
    int32_t py = steep ? x : y;
    if (px >= 0 && py >= 0 && (size_t)px < w && (size_t)py < h) {
      grid[(size_t)py * w + (size_t)px] = 6u;
      count += 1u;
    }
    err -= dy;
    if (err < 0) {
      y += sy;
      err += dx;
    }
  }
  return count;
}

uint32_t bresenham_split_steep(uint8_t *grid, size_t w, size_t h, int32_t x0,
                               int32_t y0, int32_t x1, int32_t y1) {
  int32_t dx = abs_i32(x1 - x0);
  int32_t dy = abs_i32(y1 - y0);
  int32_t sx = x0 < x1 ? 1 : -1;
  int32_t sy = y0 < y1 ? 1 : -1;
  uint32_t count = 0;
  if (dx >= dy) {
    int32_t d = 2 * dy - dx;
    for (int32_t i = 0; i <= dx; ++i) {
      if (x0 >= 0 && y0 >= 0 && (size_t)x0 < w && (size_t)y0 < h) {
        grid[(size_t)y0 * w + (size_t)x0] = 7u;
        count += 1u;
      }
      if (d > 0) { y0 += sy; d -= 2 * dx; }
      d += 2 * dy;
      x0 += sx;
    }
  } else {
    int32_t d = 2 * dx - dy;
    for (int32_t i = 0; i <= dy; ++i) {
      if (x0 >= 0 && y0 >= 0 && (size_t)x0 < w && (size_t)y0 < h) {
        grid[(size_t)y0 * w + (size_t)x0] = 7u;
        count += 1u;
      }
      if (d > 0) { x0 += sx; d -= 2 * dy; }
      d += 2 * dx;
      y0 += sy;
    }
  }
  return count;
}

uint32_t bresenham_thick_cross(uint8_t *grid, size_t w, size_t h, int32_t x0,
                               int32_t y0, int32_t x1, int32_t y1) {
  int32_t dx = abs_i32(x1 - x0);
  int32_t dy = abs_i32(y1 - y0);
  int32_t sx = x0 < x1 ? 1 : -1;
  int32_t sy = y0 < y1 ? 1 : -1;
  int32_t err = dx - dy;
  uint32_t count = 0;
  for (;;) {
    static const int32_t ox[3] = {0, -1, 1};
    for (size_t k = 0; k < 3; ++k) {
      int32_t px = x0 + (dx < dy ? ox[k] : 0);
      int32_t py = y0 + (dx >= dy ? ox[k] : 0);
      if (px >= 0 && py >= 0 && (size_t)px < w && (size_t)py < h) {
        grid[(size_t)py * w + (size_t)px] = 8u;
        count += 1u;
      }
    }
    if (x0 == x1 && y0 == y1)
      break;
    int32_t e2 = 2 * err;
    if (e2 > -dy) { err -= dy; x0 += sx; }
    if (e2 < dx) { err += dx; y0 += sy; }
  }
  return count;
}

uint32_t bresenham_dashed_mask(uint8_t *grid, size_t w, size_t h, int32_t x0,
                               int32_t y0, int32_t x1, int32_t y1,
                               uint32_t pattern) {
  int32_t dx = abs_i32(x1 - x0);
  int32_t dy = abs_i32(y1 - y0);
  int32_t sx = x0 < x1 ? 1 : -1;
  int32_t sy = y0 < y1 ? 1 : -1;
  int32_t err = dx - dy;
  uint32_t step = 0;
  uint32_t count = 0;
  for (;;) {
    if (((pattern >> (step & 31u)) & 1u) != 0u && x0 >= 0 && y0 >= 0 &&
        (size_t)x0 < w && (size_t)y0 < h) {
      grid[(size_t)y0 * w + (size_t)x0] = 9u;
      count += 1u;
    }
    if (x0 == x1 && y0 == y1)
      break;
    int32_t e2 = 2 * err;
    if (e2 > -dy) { err -= dy; x0 += sx; }
    if (e2 < dx) { err += dx; y0 += sy; }
    step += 1u;
  }
  return count;
}

uint32_t bresenham_symmetric_ends(uint8_t *grid, size_t w, size_t h,
                                  int32_t x0, int32_t y0, int32_t x1,
                                  int32_t y1) {
  int32_t dx = abs_i32(x1 - x0);
  int32_t dy = abs_i32(y1 - y0);
  int32_t sx = x0 < x1 ? 1 : -1;
  int32_t sy = y0 < y1 ? 1 : -1;
  int32_t steps = dx >= dy ? dx : dy;
  int32_t half = steps / 2;
  int32_t err = dx - dy;
  uint32_t count = 0;
  for (int32_t i = 0; i <= half; ++i) {
    if (x0 >= 0 && y0 >= 0 && (size_t)x0 < w && (size_t)y0 < h) {
      grid[(size_t)y0 * w + (size_t)x0] = 10u;
      count += 1u;
    }
    if (x1 >= 0 && y1 >= 0 && (size_t)x1 < w && (size_t)y1 < h) {
      grid[(size_t)y1 * w + (size_t)x1] = 10u;
      count += 1u;
    }
    int32_t e2 = 2 * err;
    if (e2 > -dy) { err -= dy; x0 += sx; x1 -= sx; }
    if (e2 < dx) { err += dx; y0 += sy; y1 -= sy; }
  }
  return count;
}

size_t bresenham_record_points(Point *out, size_t cap, int32_t x0, int32_t y0,
                               int32_t x1, int32_t y1) {
  int32_t dx = abs_i32(x1 - x0);
  int32_t dy = abs_i32(y1 - y0);
  int32_t sx = x0 < x1 ? 1 : -1;
  int32_t sy = y0 < y1 ? 1 : -1;
  int32_t err = dx - dy;
  size_t n = 0;
  for (;;) {
    if (n < cap) {
      out[n].x = x0;
      out[n].y = y0;
      n += 1u;
    }
    if (x0 == x1 && y0 == y1)
      break;
    int32_t e2 = 2 * err;
    if (e2 > -dy) { err -= dy; x0 += sx; }
    if (e2 < dx) { err += dx; y0 += sy; }
  }
  return n;
}

uint32_t bresenham_checksum_only(int32_t x0, int32_t y0, int32_t x1,
                                 int32_t y1) {
  int32_t dx = abs_i32(x1 - x0);
  int32_t dy = abs_i32(y1 - y0);
  int32_t sx = x0 < x1 ? 1 : -1;
  int32_t sy = y0 < y1 ? 1 : -1;
  int32_t err = dx - dy;
  uint32_t acc = 0;
  for (;;) {
    acc = acc * 31u + (uint32_t)(x0 + 64) * 3u + (uint32_t)(y0 + 64);
    if (x0 == x1 && y0 == y1)
      break;
    int32_t e2 = 2 * err;
    if (e2 > -dy) { err -= dy; x0 += sx; }
    if (e2 < dx) { err += dx; y0 += sy; }
  }
  return acc;
}

int main(int argc, char **argv) {
  enum { W = 32, H = 32 };
  uint8_t grid[W * H];
  Point pts[64];
  for (size_t i = 0; i < W * H; ++i)
    grid[i] = 0u;
  int32_t base = (int32_t)((unsigned)argc + (unsigned char)argv[0][0]) & 7;
  int32_t x0 = base;
  int32_t y0 = (base + 2) & 7;
  int32_t x1 = 22 + (base & 7);
  int32_t y1 = y0 + 8 + (base & 3);
  uint32_t sum = 0;
  sum += bresenham_octant0_branch(grid, W, H, x0, y0, x1, y1);
  sum += bresenham_octant0_branchless(grid, W, H, x0, y0 + 1, x1, y1 + 1);
  sum += bresenham_octant0_ptr_stride(grid, W, H, x0, y0 + 2, x1, y1 + 2);
  sum += bresenham_octant0_unroll2(grid, W, H, x0, y0 + 3, x1, y1 + 3);
  sum += bresenham_all_octants_err(grid, W, H, x1, y0, x0, y1);
  sum += bresenham_all_octants_swap(grid, W, H, x0, y1, x1, y0);
  sum += bresenham_split_steep(grid, W, H, x0 + 4, 2, x0 + 10, 29);
  sum += bresenham_thick_cross(grid, W, H, x0, 15, x1, 20);
  sum += bresenham_dashed_mask(grid, W, H, x0, 5, x1, 25, 0x3333cc0fu);
  sum += bresenham_symmetric_ends(grid, W, H, 1, 28, 30, 4);
  size_t np = bresenham_record_points(pts, 64, x0, y0, x1, y1);
  for (size_t i = 0; i < np; ++i)
    sum += (uint32_t)(pts[i].x + pts[i].y);
  sum += bresenham_checksum_only(x0, y0, x1, y1);
  for (size_t i = 0; i < W * H; ++i)
    sum += grid[i];
  return (int)(sum & 0x7fu) + (argv[0][0] == 0);
}
