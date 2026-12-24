#include <stddef.h>
#include <stdint.h>

typedef struct {
  int32_t x;
  int32_t y;
} Vec2Q16;

// Variants contrast rotation/vectoring, branchy vs masked, hyperbolic, and linear modes.
static int32_t ashr_i32(int32_t v, unsigned s) {
  if (s == 0u)
    return v;
  if (v >= 0)
    return (int32_t)((uint32_t)v >> s);
  uint32_t mag = 0u - (uint32_t)v;
  return (int32_t)(0u - (((mag - 1u) >> s) + 1u));
}

static int32_t cordic_atan_lut(unsigned i) {
  const int32_t lut[16] = {
      51472, 30386, 16055, 8150, 4091, 2047, 1024, 512,
      256,   128,   64,    32,   16,   8,    4,    2};
  return lut[i & 15u];
}

Vec2Q16 cordic_rotate_branch(int32_t x, int32_t y, int32_t angle_q16) {
  int32_t z = angle_q16;
  for (unsigned i = 0u; i < 16u; ++i) {
    int32_t dx = ashr_i32(y, i);
    int32_t dy = ashr_i32(x, i);
    int32_t a = cordic_atan_lut(i);
    if (z >= 0) {
      x -= dx;
      y += dy;
      z -= a;
    } else {
      x += dx;
      y -= dy;
      z += a;
    }
  }
  Vec2Q16 out = {x, y};
  return out;
}

Vec2Q16 cordic_rotate_branchless(int32_t x, int32_t y, int32_t angle_q16) {
  int32_t z = angle_q16;
  for (unsigned i = 0u; i < 16u; ++i) {
    int32_t dx = ashr_i32(y, i);
    int32_t dy = ashr_i32(x, i);
    int32_t a = cordic_atan_lut(i);
    uint32_t neg = ((uint32_t)z >> 31u);
    uint32_t mask = 0u - neg;
    int32_t sx = (int32_t)(((uint32_t)dx ^ mask) + neg);
    int32_t sy = (int32_t)(((uint32_t)dy ^ mask) + neg);
    int32_t sa = (int32_t)(((uint32_t)a ^ mask) + neg);
    x = (int32_t)((uint32_t)x - (uint32_t)sx);
    y = (int32_t)((uint32_t)y + (uint32_t)sy);
    z = (int32_t)((uint32_t)z - (uint32_t)sa);
  }
  Vec2Q16 out = {x, y};
  return out;
}

Vec2Q16 cordic_rotate_unroll4(int32_t x, int32_t y, int32_t angle_q16) {
  int32_t z = angle_q16;
  for (unsigned base = 0u; base < 16u; base += 4u) {
    for (unsigned j = 0u; j < 4u; ++j) {
      unsigned i = base + j;
      int32_t dx = ashr_i32(y, i);
      int32_t dy = ashr_i32(x, i);
      int32_t a = cordic_atan_lut(i);
      int32_t d = z >= 0 ? 1 : -1;
      x -= d * dx;
      y += d * dy;
      z -= d * a;
    }
  }
  Vec2Q16 out = {x, y};
  return out;
}

Vec2Q16 cordic_sincos_q16(int32_t angle_q16) {
  const int32_t k_inv_q16 = 39797;
  return cordic_rotate_branchless(k_inv_q16, 0, angle_q16);
}

int32_t cordic_vector_mag_q16(int32_t x, int32_t y) {
  const int32_t k_inv_q16 = 39797;
  if (x < 0) {
    x = -x;
    y = -y;
  }
  for (unsigned i = 0u; i < 16u; ++i) {
    int32_t dx = ashr_i32(y, i);
    int32_t dy = ashr_i32(x, i);
    if (y >= 0) {
      x += dx;
      y -= dy;
    } else {
      x -= dx;
      y += dy;
    }
  }
  return (int32_t)(((int64_t)x * (int64_t)k_inv_q16) >> 16u);
}

int32_t cordic_atan2_q16(int32_t y, int32_t x) {
  const int32_t pi_q16 = 205887;
  int32_t z = 0;
  if (x < 0) {
    x = -x;
    if (y >= 0) {
      y = -y;
      z = pi_q16;
    } else {
      y = -y;
      z = -pi_q16;
    }
  }
  for (unsigned i = 0u; i < 16u; ++i) {
    int32_t dx = ashr_i32(y, i);
    int32_t dy = ashr_i32(x, i);
    int32_t a = cordic_atan_lut(i);
    if (y >= 0) {
      x += dx;
      y -= dy;
      z += a;
    } else {
      x -= dx;
      y += dy;
      z -= a;
    }
  }
  return z;
}

Vec2Q16 cordic_hyperbolic_rotate_q16(int32_t z_q16) {
  // Repeat i=4 and i=13 to ensure hyperbolic convergence.
  const int32_t atanh_lut[16] = {
      0,     36000, 16739, 8235, 4101, 4101, 2049, 1024,
      512,   256,   128,   64,   32,   16,   16,   8};
  const unsigned shift_lut[16] = {
      1u, 1u, 2u, 3u, 4u, 4u, 5u, 6u,
      7u, 8u, 9u, 10u, 11u, 12u, 13u, 13u};
  int32_t x = 79134;
  int32_t y = 0;
  int32_t z = z_q16;
  for (unsigned k = 1u; k < 16u; ++k) {
    unsigned s = shift_lut[k];
    int32_t dx = ashr_i32(y, s);
    int32_t dy = ashr_i32(x, s);
    if (z >= 0) {
      x += dx;
      y += dy;
      z -= atanh_lut[k];
    } else {
      x -= dx;
      y -= dy;
      z += atanh_lut[k];
    }
  }
  Vec2Q16 out = {x, y};
  return out;
}

int32_t cordic_linear_mul_q16(int32_t x, int32_t z_q16) {
  int32_t y = 0;
  int32_t z = z_q16;
  for (unsigned i = 0u; i < 16u; ++i) {
    int32_t dx = ashr_i32(x, i);
    int32_t step = (int32_t)(65536u >> i);
    if (z >= 0) {
      y += dx;
      z -= step;
    } else {
      y -= dx;
      z += step;
    }
  }
  return y;
}

int32_t cordic_linear_div_q16(int32_t y, int32_t x) {
  if (x == 0)
    return 0;
  int32_t z = 0;
  for (unsigned i = 0u; i < 16u; ++i) {
    int32_t dx = ashr_i32(x, i);
    int32_t step = (int32_t)(65536u >> i);
    if (y >= 0) {
      y -= dx;
      z += step;
    } else {
      y += dx;
      z -= step;
    }
  }
  return z;
}

Vec2Q16 cordic_double_iter_q16(int32_t x, int32_t y, int32_t angle_q16) {
  int32_t z = angle_q16;
  for (unsigned i = 0u; i < 16u; ++i) {
    int32_t a = cordic_atan_lut(i);
    for (unsigned rep = 0u; rep < 2u; ++rep) {
      int32_t dx = ashr_i32(y, i + 1u);
      int32_t dy = ashr_i32(x, i + 1u);
      if (z >= 0) {
        x -= dx;
        y += dy;
        z -= a >> 1;
      } else {
        x += dx;
        y -= dy;
        z += a >> 1;
      }
    }
  }
  Vec2Q16 out = {x, y};
  return out;
}

int32_t cordic_batch_rotate(const Vec2Q16 *pts, size_t count, int32_t angle_q16) {
  uint32_t acc = 0u;
  for (size_t i = 0u; i < count; ++i) {
    Vec2Q16 r = cordic_rotate_branchless(pts[i].x, pts[i].y, angle_q16);
    acc += (uint32_t)r.x ^ ((uint32_t)r.y << 1u);
  }
  return (int32_t)acc;
}

int main(int argc, char **argv) {
  Vec2Q16 pts[24];
  int32_t base = argc + (int32_t)(unsigned char)argv[0][0];
  for (size_t i = 0u; i < 24u; ++i) {
    pts[i].x = ((base + (int32_t)i * 7) & 63) * 512 + 1024;
    pts[i].y = ((base - (int32_t)i * 5) & 63) * 512 - 16384;
  }
  int32_t angle = ((base * 197) & 0x7fff) - 16384;
  Vec2Q16 r0 = cordic_rotate_branch(pts[0].x, pts[0].y, angle);
  Vec2Q16 r1 = cordic_rotate_branchless(pts[0].x, pts[0].y, angle);
  Vec2Q16 r2 = cordic_rotate_unroll4(pts[0].x, pts[0].y, angle);
  Vec2Q16 r3 = cordic_sincos_q16(angle);
  int32_t r4 = cordic_vector_mag_q16(pts[0].x, pts[0].y);
  int32_t r5 = cordic_atan2_q16(pts[0].y, pts[0].x);
  Vec2Q16 r6 = cordic_hyperbolic_rotate_q16(angle >> 1);
  int32_t r7 = cordic_linear_mul_q16(pts[0].x, angle);
  int32_t r8 = cordic_linear_div_q16(pts[0].y, pts[0].x);
  Vec2Q16 r9 = cordic_double_iter_q16(pts[0].x, pts[0].y, angle);
  int32_t r10 = cordic_batch_rotate(pts, 24u, angle);
  uint32_t mix = (uint32_t)(r0.x ^ r0.y ^ r1.x ^ r1.y ^ r2.x ^ r2.y ^
                            r3.x ^ r3.y ^ r4 ^ r5 ^ r6.x ^ r6.y ^
                            r7 ^ r8 ^ r9.x ^ r9.y ^ r10);
  return (int)(mix & 0x7fu) + (argv[0][0] == 0);
}
