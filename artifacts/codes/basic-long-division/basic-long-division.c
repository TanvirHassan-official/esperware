#include <stddef.h>
#include <stdint.h>

struct div_u32 {
  uint32_t q;
  uint32_t r;
};

struct div_u64 {
  uint64_t q;
  uint64_t r;
};

struct div_i32 {
  int32_t q;
  int32_t r;
};

// Contrasts restoring, non-restoring, branchless, radix-4, and GF(2) division.
struct div_u32 udiv_restoring_32(uint32_t dividend, uint32_t divisor) {
  struct div_u32 out = {0u, 0u};
  if (divisor == 0u)
    return out;
  for (int i = 31; i >= 0; --i) {
    out.r = (out.r << 1) | ((dividend >> (unsigned)i) & 1u);
    if (out.r >= divisor) {
      out.r -= divisor;
      out.q |= 1u << (unsigned)i;
    }
  }
  return out;
}

struct div_u32 udiv_nonrestoring_32(uint32_t dividend, uint32_t divisor) {
  struct div_u32 out = {0u, 0u};
  if (divisor == 0u)
    return out;
  int64_t rem = 0;
  int64_t d = (int64_t)divisor;
  for (int i = 31; i >= 0; --i) {
    int64_t bit = (int64_t)((dividend >> (unsigned)i) & 1u);
    rem = rem * 2 + bit;
    if (rem >= 0)
      rem -= d;
    else
      rem += d;
    if (rem >= 0)
      out.q |= 1u << (unsigned)i;
  }
  if (rem < 0)
    rem += d;
  out.r = (uint32_t)rem;
  return out;
}

struct div_u64 udiv_shift_sub_u64(uint64_t dividend, uint64_t divisor) {
  struct div_u64 out = {0u, 0u};
  if (divisor == 0u)
    return out;
  for (int i = 63; i >= 0; --i) {
    out.r = (out.r << 1) | ((dividend >> (unsigned)i) & 1u);
    if (out.r >= divisor) {
      out.r -= divisor;
      out.q |= 1ULL << (unsigned)i;
    }
  }
  return out;
}

struct div_u32 udiv_restoring_branchless(uint32_t dividend, uint32_t divisor) {
  struct div_u32 out = {0u, 0u};
  if (divisor == 0u)
    return out;
  for (int i = 31; i >= 0; --i) {
    out.r = (out.r << 1) | ((dividend >> (unsigned)i) & 1u);
    uint32_t ge = (uint32_t)(out.r >= divisor);
    uint32_t mask = 0u - ge;
    out.r -= divisor & mask;
    out.q |= ge << (unsigned)i;
  }
  return out;
}

struct div_u32 udiv_early_skip_u32(uint32_t dividend, uint32_t divisor) {
  struct div_u32 out = {0u, dividend};
  if (divisor == 0u || dividend < divisor)
    return out;
  uint32_t shifted = divisor;
  unsigned shift = 0u;
  while ((shifted >> 31) == 0u && (shifted << 1) <= dividend) {
    shifted <<= 1;
    ++shift;
  }
  for (;;) {
    if (out.r >= shifted) {
      out.r -= shifted;
      out.q |= 1u << shift;
    }
    if (shift == 0u)
      break;
    shifted >>= 1;
    --shift;
  }
  return out;
}

struct div_u32 udiv_recursive_halving(uint32_t dividend, uint32_t divisor) {
  struct div_u32 out = {0u, dividend};
  if (divisor == 0u || dividend < divisor)
    return out;
  if (divisor <= (UINT32_MAX >> 1) && (divisor << 1) <= dividend) {
    struct div_u32 sub = udiv_recursive_halving(dividend, divisor << 1);
    out.q = sub.q << 1;
    out.r = sub.r;
  }
  if (out.r >= divisor) {
    out.r -= divisor;
    out.q |= 1u;
  }
  return out;
}

struct div_u32 udiv_radix4_32(uint32_t dividend, uint32_t divisor) {
  struct div_u32 out = {0u, 0u};
  if (divisor == 0u)
    return out;
  uint64_t rem = 0u;
  uint64_t d1 = divisor;
  uint64_t d2 = d1 * 2u;
  uint64_t d3 = d1 * 3u;
  for (int i = 30; i >= 0; i -= 2) {
    rem = (rem << 2) | ((dividend >> (unsigned)i) & 3u);
    uint32_t digit = 0u;
    if (rem >= d3) {
      rem -= d3;
      digit = 3u;
    } else if (rem >= d2) {
      rem -= d2;
      digit = 2u;
    } else if (rem >= d1) {
      rem -= d1;
      digit = 1u;
    }
    out.q = (out.q << 2) | digit;
  }
  out.r = (uint32_t)rem;
  return out;
}

uint32_t udiv_base10_digits(const uint8_t *digits, size_t count,
                            uint32_t divisor, uint8_t *quot_out) {
  uint32_t rem = 0u;
  for (size_t i = 0; i < count; ++i) {
    uint32_t cur = rem * 10u + digits[i];
    uint32_t q = 0u;
    while (cur >= divisor) {
      cur -= divisor;
      ++q;
    }
    quot_out[i] = (uint8_t)q;
    rem = cur;
  }
  return rem;
}

struct div_i32 udiv_signed_trunc(int32_t a, int32_t b) {
  struct div_i32 out = {0, 0};
  if (b == 0)
    return out;
  uint32_t ua = a < 0 ? (0u - (uint32_t)a) : (uint32_t)a;
  uint32_t ub = b < 0 ? (0u - (uint32_t)b) : (uint32_t)b;
  struct div_u32 mag = udiv_restoring_32(ua, ub);
  out.q = ((a < 0) ^ (b < 0)) ? (int32_t)(0u - mag.q) : (int32_t)mag.q;
  out.r = (a < 0) ? (int32_t)(0u - mag.r) : (int32_t)mag.r;
  return out;
}

uint32_t udiv_multi_limb_small(const uint32_t limbs_hi_to_lo[2],
                               uint32_t divisor, uint32_t quot_out[2]) {
  uint64_t rem = 0u;
  for (size_t i = 0; i < 2u; ++i) {
    uint64_t cur = (rem << 32) | limbs_hi_to_lo[i];
    struct div_u64 step = udiv_shift_sub_u64(cur, divisor);
    quot_out[i] = (uint32_t)step.q;
    rem = step.r;
  }
  return (uint32_t)rem;
}

uint32_t udiv_ceil_div(uint32_t dividend, uint32_t divisor) {
  if (divisor == 0u)
    return 0u;
  struct div_u32 d = udiv_restoring_32(dividend, divisor);
  return d.q + (uint32_t)(d.r != 0u);
}

struct div_u32 udiv_poly_gf2(uint32_t dividend, uint32_t divisor) {
  struct div_u32 out = {0u, dividend};
  if (divisor == 0u)
    return out;
  unsigned deg_d = 31u;
  while (((divisor >> deg_d) & 1u) == 0u)
    --deg_d;
  for (int bit = 31; bit >= (int)deg_d; --bit) {
    if (((out.r >> (unsigned)bit) & 1u) != 0u) {
      unsigned shift = (unsigned)bit - deg_d;
      out.r ^= divisor << shift;
      out.q |= 1u << shift;
    }
  }
  return out;
}

int main(int argc, char **argv) {
  uint32_t a = (uint32_t)argc * 1009u + (unsigned char)argv[0][0] * 17u + 503u;
  uint32_t b = (uint32_t)((unsigned)argc & 15u) + 7u;
  uint8_t digits[8] = {1, 2, 3, 4, 5, 6, 7, 8};
  uint8_t quot[8];
  for (size_t i = 0; i < 8u; ++i)
    digits[i] = (uint8_t)((a + (uint32_t)i * 3u) % 10u);
  uint32_t limbs[2] = {a, a ^ 0x12345678u};
  uint32_t limb_q[2];

  struct div_u32 r1 = udiv_restoring_32(a, b);
  struct div_u32 r2 = udiv_nonrestoring_32(a, b);
  struct div_u64 r3 = udiv_shift_sub_u64(((uint64_t)a << 16) | b, b);
  struct div_u32 r4 = udiv_restoring_branchless(a, b);
  struct div_u32 r5 = udiv_early_skip_u32(a, b);
  struct div_u32 r6 = udiv_recursive_halving(a, b);
  struct div_u32 r7 = udiv_radix4_32(a, b);
  uint32_t r8 = udiv_base10_digits(digits, 8u, b, quot);
  struct div_i32 r9 = udiv_signed_trunc(-(int32_t)a, (int32_t)b);
  uint32_t r10 = udiv_multi_limb_small(limbs, b, limb_q);
  uint32_t r11 = udiv_ceil_div(a, b);
  struct div_u32 r12 = udiv_poly_gf2(a, 0x11bu);

  uint64_t acc = (r1.q ^ r1.r) + (r2.q ^ r2.r) + (r3.q ^ r3.r) +
                 (r4.q ^ r4.r) + (r5.q ^ r5.r) + (r6.q ^ r6.r) +
                 (r7.q ^ r7.r) + r8 + (uint32_t)(r9.q ^ r9.r) +
                 (r10 ^ limb_q[0] ^ limb_q[1]) + r11 + (r12.q ^ r12.r);
  for (size_t i = 0; i < 8u; ++i)
    acc += quot[i];
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
