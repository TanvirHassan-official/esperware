#include <stddef.h>
#include <stdint.h>

// Variants contrast coefficient choices, branchless abs/swap, piecewise, and 3D.
static uint32_t abs_i32_to_u32(int32_t v) {
  uint32_t uv = (uint32_t)v;
  uint32_t sign = 0u - (uv >> 31u);
  return (uv ^ sign) + (uv >> 31u);
}

uint32_t hypot_ambm_basic_q16(int32_t x, int32_t y) {
  uint32_t ax = abs_i32_to_u32(x);
  uint32_t ay = abs_i32_to_u32(y);
  uint32_t hi = ax >= ay ? ax : ay;
  uint32_t lo = ax >= ay ? ay : ax;
  // alpha = 0.96043387, beta = 0.39782473 in Q16.16.
  uint64_t est = (uint64_t)hi * 62943u + (uint64_t)lo * 26072u;
  return (uint32_t)(est >> 16u);
}

uint32_t hypot_ambm_shift_1_3_8(int32_t x, int32_t y) {
  uint32_t ax = abs_i32_to_u32(x);
  uint32_t ay = abs_i32_to_u32(y);
  uint32_t hi = ax >= ay ? ax : ay;
  uint32_t lo = ax >= ay ? ay : ax;
  return hi + (lo >> 2u) + (lo >> 3u);
}

uint32_t hypot_ambm_shift_15_16_15_32(int32_t x, int32_t y) {
  uint32_t ax = abs_i32_to_u32(x);
  uint32_t ay = abs_i32_to_u32(y);
  uint32_t hi = ax >= ay ? ax : ay;
  uint32_t lo = ax >= ay ? ay : ax;
  uint64_t s = (uint64_t)hi - (uint64_t)(hi >> 4u) +
               ((uint64_t)lo >> 1u) - ((uint64_t)lo >> 5u);
  return (uint32_t)s;
}

uint32_t hypot_ambm_unbiased_7_8_1_2(int32_t x, int32_t y) {
  uint32_t ax = abs_i32_to_u32(x);
  uint32_t ay = abs_i32_to_u32(y);
  uint32_t hi = ax >= ay ? ax : ay;
  uint32_t lo = ax >= ay ? ay : ax;
  uint64_t alt = ((uint64_t)hi * 7u + (uint64_t)lo * 4u) >> 3u;
  return alt > (uint64_t)hi ? (uint32_t)alt : hi;
}

uint32_t hypot_ambm_branchless_sort(int32_t x, int32_t y) {
  uint32_t ax = abs_i32_to_u32(x);
  uint32_t ay = abs_i32_to_u32(y);
  uint32_t swap = 0u - (uint32_t)(ax < ay);
  uint32_t diff = (ax ^ ay) & swap;
  uint32_t hi = ax ^ diff;
  uint32_t lo = ay ^ diff;
  uint64_t est = (uint64_t)hi * 62943u + (uint64_t)lo * 26072u;
  return (uint32_t)(est >> 16u);
}

uint32_t hypot_ambm_3_piece(int32_t x, int32_t y) {
  uint32_t ax = abs_i32_to_u32(x);
  uint32_t ay = abs_i32_to_u32(y);
  uint32_t hi = ax >= ay ? ax : ay;
  uint32_t lo = ax >= ay ? ay : ax;
  uint64_t e0 = (uint64_t)hi;
  uint64_t e1 = ((uint64_t)hi * 61717u + (uint64_t)lo * 24445u) >> 16u;
  uint64_t e2 = ((uint64_t)hi * 54596u + (uint64_t)lo * 38160u) >> 16u;
  uint64_t best = e0 >= e1 ? e0 : e1;
  best = best >= e2 ? best : e2;
  return (uint32_t)best;
}

uint32_t hypot_ambm_octant_split(int32_t x, int32_t y) {
  uint32_t ax = abs_i32_to_u32(x);
  uint32_t ay = abs_i32_to_u32(y);
  uint32_t hi = ax >= ay ? ax : ay;
  uint32_t lo = ax >= ay ? ay : ax;
  uint64_t est = (lo <= (hi >> 1u))
                     ? (((uint64_t)hi * 64627u + (uint64_t)lo * 15994u) >> 16u)
                     : (((uint64_t)hi * 57644u + (uint64_t)lo * 35107u) >> 16u);
  return (uint32_t)est;
}

uint32_t hypot_ambm_3d_sorted(int32_t x, int32_t y, int32_t z) {
  uint32_t a = abs_i32_to_u32(x);
  uint32_t b = abs_i32_to_u32(y);
  uint32_t c = abs_i32_to_u32(z);
  if (a < b) {
    uint32_t t = a;
    a = b;
    b = t;
  }
  if (b < c) {
    uint32_t t = b;
    b = c;
    c = t;
  }
  if (a < b) {
    uint32_t t = a;
    a = b;
    b = t;
  }
  uint64_t est = (uint64_t)a * 61591u + (uint64_t)b * 26072u + (uint64_t)c * 15913u;
  return (uint32_t)(est >> 16u);
}

uint64_t hypot_ambm_u64_wide(uint64_t x, uint64_t y) {
  uint64_t hi = x >= y ? x : y;
  uint64_t lo = x >= y ? y : x;
  return hi - (hi >> 4u) + (lo >> 1u) - (lo >> 5u);
}

uint32_t hypot_ambm_upper_bound(int32_t x, int32_t y) {
  uint32_t ax = abs_i32_to_u32(x);
  uint32_t ay = abs_i32_to_u32(y);
  uint32_t hi = ax >= ay ? ax : ay;
  uint32_t lo = ax >= ay ? ay : ax;
  // alpha = 1, beta = sqrt(2) - 1 guarantees est >= hypot(x, y).
  uint64_t est = (uint64_t)hi + (((uint64_t)lo * 27146u + 65535u) >> 16u);
  return (uint32_t)est;
}

uint32_t hypot_ambm_batch_soa(const int32_t *xs, const int32_t *ys, size_t count) {
  uint32_t sum = 0u;
  for (size_t i = 0u; i < count; ++i)
    sum += hypot_ambm_branchless_sort(xs[i], ys[i]);
  return sum;
}

int main(int argc, char **argv) {
  int32_t xs[32];
  int32_t ys[32];
  int32_t base = argc + (int32_t)(unsigned char)argv[0][0];
  for (size_t i = 0u; i < 32u; ++i) {
    xs[i] = (base * 17 + (int32_t)i * 29) * 13 - 2000;
    ys[i] = (base * 11 - (int32_t)i * 41) * 19 + 1500;
  }
  int32_t x = xs[0];
  int32_t y = ys[0];
  int32_t z = xs[1] ^ ys[1];
  uint32_t mix = hypot_ambm_basic_q16(x, y) ^
                 hypot_ambm_shift_1_3_8(x, y) ^
                 hypot_ambm_shift_15_16_15_32(x, y) ^
                 hypot_ambm_unbiased_7_8_1_2(x, y) ^
                 hypot_ambm_branchless_sort(x, y) ^
                 hypot_ambm_3_piece(x, y) ^
                 hypot_ambm_octant_split(x, y) ^
                 hypot_ambm_3d_sorted(x, y, z) ^
                 (uint32_t)hypot_ambm_u64_wide((uint64_t)(uint32_t)x << 12u,
                                               (uint64_t)(uint32_t)y << 12u) ^
                 hypot_ambm_upper_bound(x, y) ^
                 hypot_ambm_batch_soa(xs, ys, 32u);
  return (int)(mix & 0x7fu) + (argv[0][0] == 0);
}
