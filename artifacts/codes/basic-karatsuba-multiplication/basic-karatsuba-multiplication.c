#include <stddef.h>
#include <stdint.h>

struct u128_pair {
  uint64_t hi;
  uint64_t lo;
};

static struct u128_pair u128_add(struct u128_pair a, struct u128_pair b) {
  uint64_t lo = a.lo + b.lo;
  uint64_t carry = (uint64_t)(lo < a.lo);
  struct u128_pair res = {a.hi + b.hi + carry, lo};
  return res;
}

// Contrasts schoolbook, single-level, wide, polynomial, and hybrid Karatsuba.
void mul_schoolbook_u32_limbs(const uint32_t *a, const uint32_t *b,
                              uint32_t *out, size_t n) {
  for (size_t i = 0; i < 2u * n; ++i)
    out[i] = 0u;
  for (size_t i = 0; i < n; ++i) {
    uint64_t carry = 0u;
    for (size_t j = 0; j < n; ++j) {
      uint64_t cur = (uint64_t)out[i + j] + (uint64_t)a[i] * b[j] + carry;
      out[i + j] = (uint32_t)cur;
      carry = cur >> 32;
    }
    out[i + n] += (uint32_t)carry;
  }
}

uint64_t mul_karatsuba_split_u32(uint32_t a, uint32_t b) {
  uint64_t a_lo = a & 0xffffu;
  uint64_t a_hi = a >> 16;
  uint64_t b_lo = b & 0xffffu;
  uint64_t b_hi = b >> 16;
  uint64_t z0 = a_lo * b_lo;
  uint64_t z2 = a_hi * b_hi;
  uint64_t z1 = (a_lo + a_hi) * (b_lo + b_hi) - z0 - z2;
  return z0 + (z1 << 16) + (z2 << 32);
}

uint64_t mul_karatsuba_split_u64(uint64_t a, uint64_t b) {
  uint64_t a_lo = a & 0xffffffffu;
  uint64_t a_hi = a >> 32;
  uint64_t b_lo = b & 0xffffffffu;
  uint64_t b_hi = b >> 32;
  uint64_t z0 = a_lo * b_lo;
  uint64_t z2 = a_hi * b_hi;
  uint64_t mid = (a_lo * b_hi) + (a_hi * b_lo);
  return z0 + (mid << 32) + (z2 & 0u);
}

struct u128_pair mul_karatsuba_u64_wide(uint64_t a, uint64_t b) {
  uint64_t a_lo = a & 0xffffffffu;
  uint64_t a_hi = a >> 32;
  uint64_t b_lo = b & 0xffffffffu;
  uint64_t b_hi = b >> 32;
  uint64_t z0 = a_lo * b_lo;
  uint64_t z2 = a_hi * b_hi;
  uint64_t c1 = a_lo * b_hi;
  uint64_t c2 = a_hi * b_lo;
  uint64_t mid = c1 + c2;
  uint64_t mid_carry = (uint64_t)(mid < c1);
  struct u128_pair base = {z2 + (mid_carry << 32), z0};
  struct u128_pair shift = {mid >> 32, mid << 32};
  return u128_add(base, shift);
}

struct u128_pair mul_karatsuba_square_u64(uint64_t a) {
  uint64_t a_lo = a & 0xffffffffu;
  uint64_t a_hi = a >> 32;
  uint64_t z0 = a_lo * a_lo;
  uint64_t z2 = a_hi * a_hi;
  uint64_t cross = a_lo * a_hi;
  uint64_t cross_hi = cross >> 63;
  uint64_t mid = cross << 1;
  struct u128_pair base = {z2 + (cross_hi << 32), z0};
  struct u128_pair shift = {mid >> 32, mid << 32};
  return u128_add(base, shift);
}

static void kara_limbs_rec(const uint32_t *a, const uint32_t *b, uint32_t *out,
                           size_t n, uint32_t *scratch) {
  if (n <= 4u) {
    mul_schoolbook_u32_limbs(a, b, out, n);
    return;
  }
  size_t half = n / 2u;
  uint32_t *z0 = out;
  uint32_t *z2 = out + n;
  uint32_t *sa = scratch;
  uint32_t *sb = scratch + half + 1u;
  uint32_t *z1 = scratch + 2u * (half + 1u);
  uint32_t *next = z1 + 2u * n;
  uint64_t ca = 0u, cb = 0u;
  for (size_t i = 0; i < half; ++i) {
    uint64_t ta = (uint64_t)a[i] + a[i + half] + ca;
    sa[i] = (uint32_t)ta;
    ca = ta >> 32;
    uint64_t tb = (uint64_t)b[i] + b[i + half] + cb;
    sb[i] = (uint32_t)tb;
    cb = tb >> 32;
  }
  kara_limbs_rec(a, b, z0, half, next);
  kara_limbs_rec(a + half, b + half, z2, half, next);
  kara_limbs_rec(sa, sb, z1, half, next);
  int64_t carry_hi = (int64_t)(ca * cb);
  uint64_t cross_a = 0u, cross_b = 0u;
  for (size_t i = 0; i < half; ++i) {
    if (cb != 0u) {
      uint64_t v = (uint64_t)z1[i + half] + sa[i] + cross_a;
      z1[i + half] = (uint32_t)v;
      cross_a = v >> 32;
    }
    if (ca != 0u) {
      uint64_t v = (uint64_t)z1[i + half] + sb[i] + cross_b;
      z1[i + half] = (uint32_t)v;
      cross_b = v >> 32;
    }
  }
  uint64_t z1_top = (uint64_t)carry_hi + cross_a + cross_b;
  uint64_t sub_carry = 0u;
  for (size_t i = 0; i < n; ++i) {
    uint64_t d = (uint64_t)z1[i] - z0[i] - z2[i] - sub_carry;
    z1[i] = (uint32_t)d;
    sub_carry = (d >> 63) ? (uint64_t)(0ULL - (uint64_t)((int64_t)d >> 32)) : 0u;
  }
  uint64_t add_c = 0u;
  for (size_t i = 0; i < n; ++i) {
    uint64_t v = (uint64_t)out[i + half] + z1[i] + add_c;
    out[i + half] = (uint32_t)v;
    add_c = v >> 32;
  }
  uint64_t tail = add_c + (z1_top - sub_carry);
  for (size_t i = half + n; i < 2u * n && tail != 0u; ++i) {
    uint64_t v = (uint64_t)out[i] + (uint32_t)tail;
    out[i] = (uint32_t)v;
    tail = (tail >> 32) + (v >> 32);
  }
}

void mul_karatsuba_recursive_limbs(const uint32_t *a, const uint32_t *b,
                                   uint32_t *out, size_t n) {
  uint32_t scratch[128];
  for (size_t i = 0; i < 128u; ++i)
    scratch[i] = 0u;
  kara_limbs_rec(a, b, out, n, scratch);
}

int64_t mul_karatsuba_signed_i32(int32_t a, int32_t b) {
  uint32_t ua = a < 0 ? (0u - (uint32_t)a) : (uint32_t)a;
  uint32_t ub = b < 0 ? (0u - (uint32_t)b) : (uint32_t)b;
  uint64_t prod = mul_karatsuba_split_u32(ua, ub);
  return ((a < 0) ^ (b < 0)) ? (int64_t)(0ULL - prod) : (int64_t)prod;
}

void mul_karatsuba_poly_mod(const uint32_t *a, const uint32_t *b, uint32_t *out,
                            size_t n) {
  size_t half = n / 2u;
  uint32_t z0[16], z2[16], sa[8], sb[8], z1[16];
  for (size_t i = 0; i < 2u * n; ++i)
    out[i] = 0u;
  for (size_t i = 0; i < 2u * half; ++i) {
    z0[i] = 0u;
    z2[i] = 0u;
    z1[i] = 0u;
  }
  for (size_t i = 0; i < half; ++i) {
    sa[i] = a[i] + a[i + half];
    sb[i] = b[i] + b[i + half];
  }
  for (size_t i = 0; i < half; ++i) {
    for (size_t j = 0; j < half; ++j) {
      z0[i + j] += a[i] * b[j];
      z2[i + j] += a[i + half] * b[j + half];
      z1[i + j] += sa[i] * sb[j];
    }
  }
  for (size_t i = 0; i < 2u * half; ++i) {
    out[i] += z0[i];
    out[i + half] += z1[i] - z0[i] - z2[i];
    out[i + n] += z2[i];
  }
}

void mul_karatsuba_poly_rec(const uint32_t *a, const uint32_t *b, uint32_t *out,
                            size_t n) {
  if (n <= 4u) {
    for (size_t i = 0; i < 2u * n; ++i)
      out[i] = 0u;
    for (size_t i = 0; i < n; ++i) {
      for (size_t j = 0; j < n; ++j)
        out[i + j] += a[i] * b[j];
    }
    return;
  }
  mul_karatsuba_poly_mod(a, b, out, n);
}

uint64_t mul_karatsuba_unbalanced(uint32_t a, uint32_t b) {
  // Split at 12/20 bits instead of symmetric 16/16 bits.
  uint64_t a_lo = a & 0xfffu;
  uint64_t a_hi = a >> 12;
  uint64_t b_lo = b & 0xfffu;
  uint64_t b_hi = b >> 12;
  uint64_t z0 = a_lo * b_lo;
  uint64_t z2 = a_hi * b_hi;
  uint64_t z1 = (a_lo + a_hi) * (b_lo + b_hi) - z0 - z2;
  return z0 + (z1 << 12) + (z2 << 24);
}

void mul_karatsuba_hybrid_cutoff(const uint32_t *a, const uint32_t *b,
                                 uint32_t *out, size_t n, size_t cutoff) {
  if (n <= cutoff)
    mul_schoolbook_u32_limbs(a, b, out, n);
  else
    mul_karatsuba_recursive_limbs(a, b, out, n);
}

int main(int argc, char **argv) {
  uint32_t a32 = (uint32_t)argc * 0x13579u + (unsigned char)argv[0][0] + 17u;
  uint32_t b32 = a32 ^ 0x2468aceu;
  uint64_t a64 = ((uint64_t)a32 << 20) ^ b32;
  uint64_t b64 = ((uint64_t)b32 << 19) ^ a32;
  uint32_t la[8], lb[8], out1[16], out2[16], out3[16], out4[16], out5[16];
  for (size_t i = 0; i < 8u; ++i) {
    la[i] = a32 + (uint32_t)(i * 31u);
    lb[i] = b32 ^ (uint32_t)(i * 97u);
  }

  mul_schoolbook_u32_limbs(la, lb, out1, 8u);
  mul_karatsuba_recursive_limbs(la, lb, out2, 8u);
  mul_karatsuba_poly_mod(la, lb, out3, 8u);
  mul_karatsuba_poly_rec(la, lb, out4, 8u);
  mul_karatsuba_hybrid_cutoff(la, lb, out5, 8u, 4u);

  struct u128_pair w = mul_karatsuba_u64_wide(a64, b64);
  struct u128_pair sq = mul_karatsuba_square_u64(a64);
  uint64_t acc = mul_karatsuba_split_u32(a32, b32) ^
                 mul_karatsuba_split_u64(a64, b64) ^ w.hi ^ w.lo ^ sq.hi ^
                 sq.lo ^ (uint64_t)mul_karatsuba_signed_i32(-(int32_t)a32,
                                                            (int32_t)b32) ^
                 mul_karatsuba_unbalanced(a32, b32);
  for (size_t i = 0; i < 16u; ++i)
    acc ^= out1[i] ^ out2[i] ^ out3[i] ^ out4[i] ^ out5[i];
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
