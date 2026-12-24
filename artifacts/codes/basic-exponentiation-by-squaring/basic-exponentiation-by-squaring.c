#include <stddef.h>
#include <stdint.h>

// Contrasts LSB, MSB, recursive, branchless, windowed, matrix, and GF(2) pow.
uint64_t pow_u64_lsb_iter(uint64_t base, uint64_t exp) {
  uint64_t result = 1u;
  while (exp != 0u) {
    if ((exp & 1u) != 0u)
      result *= base;
    base *= base;
    exp >>= 1;
  }
  return result;
}

uint64_t pow_u64_msb_iter(uint64_t base, uint64_t exp) {
  if (exp == 0u)
    return 1u;
  unsigned bit = 63u;
  while (((exp >> bit) & 1u) == 0u)
    --bit;
  uint64_t result = 1u;
  for (;;) {
    result *= result;
    if (((exp >> bit) & 1u) != 0u)
      result *= base;
    if (bit == 0u)
      break;
    --bit;
  }
  return result;
}

uint64_t pow_u64_recursive(uint64_t base, uint64_t exp) {
  if (exp == 0u)
    return 1u;
  uint64_t half = pow_u64_recursive(base, exp >> 1);
  uint64_t sq = half * half;
  return (exp & 1u) != 0u ? sq * base : sq;
}

uint64_t pow_u64_branchless(uint64_t base, uint64_t exp) {
  uint64_t result = 1u;
  while (exp != 0u) {
    uint64_t mask = 0ULL - (exp & 1u);
    uint64_t factor = (base & mask) | (1u & ~mask);
    result *= factor;
    base *= base;
    exp >>= 1;
  }
  return result;
}

uint64_t pow_u64_unrolled_2x(uint64_t base, uint64_t exp) {
  uint64_t result = 1u;
  while (exp >= 2u) {
    if ((exp & 1u) != 0u)
      result *= base;
    base *= base;
    if ((exp & 2u) != 0u)
      result *= base;
    base *= base;
    exp >>= 2;
  }
  if (exp != 0u)
    result *= base;
  return result;
}

uint64_t pow_u64_base4_lut(uint64_t base, uint64_t exp) {
  uint64_t tbl[4];
  tbl[0] = 1u;
  tbl[1] = base;
  tbl[2] = base * base;
  tbl[3] = tbl[2] * base;
  uint64_t result = 1u;
  unsigned started = 0u;
  for (int i = 30; i >= 0; i -= 2) {
    unsigned digit = (unsigned)((exp >> (unsigned)i) & 3u);
    if (started != 0u) {
      result *= result;
      result *= result;
    }
    if (digit != 0u) {
      result *= tbl[digit];
      started = 1u;
    }
  }
  return result;
}

uint64_t pow_u64_base16_window(uint64_t base, uint64_t exp) {
  uint64_t tbl[16];
  tbl[0] = 1u;
  for (size_t i = 1u; i < 16u; ++i)
    tbl[i] = tbl[i - 1u] * base;
  uint64_t result = 1u;
  unsigned started = 0u;
  for (int i = 60; i >= 0; i -= 4) {
    unsigned digit = (unsigned)((exp >> (unsigned)i) & 0x0fu);
    if (started != 0u) {
      result *= result;
      result *= result;
      result *= result;
      result *= result;
    }
    if (digit != 0u) {
      result *= tbl[digit];
      started = 1u;
    }
  }
  return result;
}

uint64_t pow_u64_saturating(uint64_t base, uint64_t exp) {
  uint64_t result = 1u;
  uint64_t cur = base;
  while (exp != 0u) {
    if ((exp & 1u) != 0u) {
      if (cur != 0u && result > UINT64_MAX / cur)
        return UINT64_MAX;
      result *= cur;
    }
    exp >>= 1;
    if (exp != 0u) {
      if (cur != 0u && cur > UINT64_MAX / cur)
        return UINT64_MAX;
      cur *= cur;
    }
  }
  return result;
}

uint32_t pow_q16_fixed(uint32_t base_q16, uint32_t exp) {
  uint64_t result = 1ULL << 16;
  uint64_t cur = base_q16;
  while (exp != 0u) {
    if ((exp & 1u) != 0u)
      result = (result * cur) >> 16;
    cur = (cur * cur) >> 16;
    exp >>= 1;
  }
  return (uint32_t)result;
}

static void mat2x2_mul(uint64_t out[4], const uint64_t a[4],
                       const uint64_t b[4]) {
  uint64_t c0 = a[0] * b[0] + a[1] * b[2];
  uint64_t c1 = a[0] * b[1] + a[1] * b[3];
  uint64_t c2 = a[2] * b[0] + a[3] * b[2];
  uint64_t c3 = a[2] * b[1] + a[3] * b[3];
  out[0] = c0;
  out[1] = c1;
  out[2] = c2;
  out[3] = c3;
}

uint64_t pow_mat2x2_u64(const uint64_t base[4], uint64_t exp) {
  uint64_t result[4] = {1u, 0u, 0u, 1u};
  uint64_t cur[4] = {base[0], base[1], base[2], base[3]};
  while (exp != 0u) {
    if ((exp & 1u) != 0u)
      mat2x2_mul(result, result, cur);
    mat2x2_mul(cur, cur, cur);
    exp >>= 1;
  }
  return result[0] ^ result[1] ^ result[2] ^ result[3];
}

static uint32_t gf2_mul_mod(uint32_t a, uint32_t b, uint32_t poly) {
  uint32_t prod = 0u;
  for (unsigned i = 0; i < 8u; ++i) {
    if ((b & 1u) != 0u)
      prod ^= a;
    uint32_t hi = a & 0x80u;
    a <<= 1;
    if (hi != 0u)
      a ^= poly;
    b >>= 1;
  }
  return prod & 0xffu;
}

uint32_t pow_poly_xor_gf2(uint32_t base, uint32_t exp) {
  const uint32_t poly = 0x11bu;
  uint32_t result = 1u;
  uint32_t cur = base & 0xffu;
  while (exp != 0u) {
    if ((exp & 1u) != 0u)
      result = gf2_mul_mod(result, cur, poly);
    cur = gf2_mul_mod(cur, cur, poly);
    exp >>= 1;
  }
  return result;
}

int main(int argc, char **argv) {
  uint64_t base = (uint64_t)(unsigned)argc * 3u + (unsigned char)argv[0][0] + 3u;
  uint64_t exp = (uint64_t)((unsigned)argc & 15u) + 19u;
  uint64_t mat[4] = {1u, 1u, 1u, 0u};
  uint32_t qbase = (1u << 16) + ((uint32_t)(unsigned)argc << 10);

  uint64_t acc = pow_u64_lsb_iter(base, exp) ^ pow_u64_msb_iter(base, exp) ^
                 pow_u64_recursive(base, exp) ^ pow_u64_branchless(base, exp) ^
                 pow_u64_unrolled_2x(base, exp) ^
                 pow_u64_base4_lut(base, exp) ^
                 pow_u64_base16_window(base, exp) ^
                 pow_u64_saturating(3u + (base & 3u), exp & 15u) ^
                 pow_q16_fixed(qbase, (uint32_t)(exp & 7u)) ^
                 pow_mat2x2_u64(mat, exp) ^
                 pow_poly_xor_gf2((uint32_t)base, (uint32_t)exp);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
