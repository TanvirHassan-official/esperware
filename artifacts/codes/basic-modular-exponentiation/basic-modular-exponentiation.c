#include <stddef.h>
#include <stdint.h>

static uint64_t modmul_u64(uint64_t a, uint64_t b, uint64_t mod) {
  uint64_t res = 0u;
  a %= mod;
  b %= mod;
  while (b != 0u) {
    if ((b & 1u) != 0u) {
      if (res >= mod - a)
        res -= mod - a;
      else
        res += a;
    }
    if (a >= mod - a)
      a -= mod - a;
    else
      a += a;
    b >>= 1;
  }
  return res;
}

// Contrasts LSB, MSB, recursive, branchless, Montgomery, and Barrett modpow.
uint64_t modpow_u64_lsb(uint64_t base, uint64_t exp, uint64_t mod) {
  if (mod == 1u)
    return 0u;
  uint64_t res = 1u;
  base %= mod;
  while (exp != 0u) {
    if ((exp & 1u) != 0u)
      res = modmul_u64(res, base, mod);
    base = modmul_u64(base, base, mod);
    exp >>= 1;
  }
  return res;
}

uint64_t modpow_u64_msb(uint64_t base, uint64_t exp, uint64_t mod) {
  if (mod == 1u)
    return 0u;
  if (exp == 0u)
    return 1u;
  base %= mod;
  unsigned bit = 63u;
  while (((exp >> bit) & 1u) == 0u)
    --bit;
  uint64_t res = 1u;
  for (;;) {
    res = modmul_u64(res, res, mod);
    if (((exp >> bit) & 1u) != 0u)
      res = modmul_u64(res, base, mod);
    if (bit == 0u)
      break;
    --bit;
  }
  return res;
}

uint64_t modpow_u64_recursive(uint64_t base, uint64_t exp, uint64_t mod) {
  if (mod == 1u)
    return 0u;
  if (exp == 0u)
    return 1u;
  uint64_t half = modpow_u64_recursive(base % mod, exp >> 1, mod);
  uint64_t sq = modmul_u64(half, half, mod);
  return (exp & 1u) != 0u ? modmul_u64(sq, base % mod, mod) : sq;
}

uint32_t modpow_u32_direct(uint32_t base, uint32_t exp, uint32_t mod) {
  if (mod == 1u)
    return 0u;
  uint64_t res = 1u;
  uint64_t cur = base % mod;
  while (exp != 0u) {
    if ((exp & 1u) != 0u)
      res = (res * cur) % mod;
    cur = (cur * cur) % mod;
    exp >>= 1;
  }
  return (uint32_t)res;
}

uint64_t modpow_u64_branchless(uint64_t base, uint64_t exp, uint64_t mod) {
  if (mod == 1u)
    return 0u;
  uint64_t res = 1u;
  base %= mod;
  while (exp != 0u) {
    uint64_t mask = 0ULL - (exp & 1u);
    uint64_t factor = (base & mask) | (1u & ~mask);
    res = modmul_u64(res, factor, mod);
    base = modmul_u64(base, base, mod);
    exp >>= 1;
  }
  return res;
}

uint64_t modpow_u64_base4_window(uint64_t base, uint64_t exp, uint64_t mod) {
  if (mod == 1u)
    return 0u;
  uint64_t tbl[4];
  tbl[0] = 1u;
  tbl[1] = base % mod;
  tbl[2] = modmul_u64(tbl[1], tbl[1], mod);
  tbl[3] = modmul_u64(tbl[2], tbl[1], mod);
  uint64_t res = 1u;
  unsigned started = 0u;
  for (int i = 62; i >= 0; i -= 2) {
    unsigned digit = (unsigned)((exp >> (unsigned)i) & 3u);
    if (started != 0u) {
      res = modmul_u64(res, res, mod);
      res = modmul_u64(res, res, mod);
    }
    if (digit != 0u) {
      res = modmul_u64(res, tbl[digit], mod);
      started = 1u;
    }
  }
  return res;
}

static uint32_t mont_redc(uint64_t t, uint32_t mod, uint32_t inv) {
  uint32_t m = (uint32_t)t * inv;
  uint64_t u = (t + (uint64_t)m * mod) >> 32;
  return u >= mod ? (uint32_t)(u - mod) : (uint32_t)u;
}

uint32_t modpow_montgomery_u32(uint32_t base, uint32_t exp, uint32_t mod) {
  if (mod <= 1u || (mod & 1u) == 0u)
    return modpow_u32_direct(base, exp, mod);
  // Newton iterations for -mod^(-1) mod 2^32.
  uint32_t inv = 1u;
  for (unsigned i = 0; i < 5u; ++i)
    inv *= 2u - mod * inv;
  inv = 0u - inv;
  uint32_t r2 = (uint32_t)((((uint64_t)1u << 32) % mod *
                            (((uint64_t)1u << 32) % mod)) %
                           mod);
  uint32_t cur = mont_redc((uint64_t)(base % mod) * r2, mod, inv);
  uint32_t res = mont_redc((uint64_t)r2, mod, inv);
  while (exp != 0u) {
    if ((exp & 1u) != 0u)
      res = mont_redc((uint64_t)res * cur, mod, inv);
    cur = mont_redc((uint64_t)cur * cur, mod, inv);
    exp >>= 1;
  }
  return mont_redc((uint64_t)res, mod, inv);
}

static uint32_t barrett_reduce(uint64_t x, uint32_t mod, uint64_t mu) {
  uint64_t q = ((x >> 16) * mu) >> 16;
  uint64_t r = x - q * mod;
  while (r >= mod)
    r -= mod;
  return (uint32_t)r;
}

uint32_t modpow_barrett_u32(uint32_t base, uint32_t exp, uint32_t mod) {
  if (mod <= 1u)
    return 0u;
  uint64_t mu = ((uint64_t)1u << 32) / mod;
  uint32_t cur = base % mod;
  uint32_t res = 1u;
  while (exp != 0u) {
    if ((exp & 1u) != 0u)
      res = barrett_reduce((uint64_t)res * cur, mod, mu);
    cur = barrett_reduce((uint64_t)cur * cur, mod, mu);
    exp >>= 1;
  }
  return res;
}

uint32_t modpow_fermat_reduce(uint32_t base, uint64_t exp, uint32_t prime) {
  if (prime <= 1u)
    return 0u;
  uint32_t b = base % prime;
  if (b == 0u)
    return exp == 0u ? 1u : 0u;
  uint32_t e = (uint32_t)(exp % (uint64_t)(prime - 1u));
  return modpow_u32_direct(b, e, prime);
}

uint64_t modpow_unrolled_2x(uint64_t base, uint64_t exp, uint64_t mod) {
  if (mod == 1u)
    return 0u;
  uint64_t res = 1u;
  base %= mod;
  while (exp >= 2u) {
    if ((exp & 1u) != 0u)
      res = modmul_u64(res, base, mod);
    base = modmul_u64(base, base, mod);
    if ((exp & 2u) != 0u)
      res = modmul_u64(res, base, mod);
    base = modmul_u64(base, base, mod);
    exp >>= 2;
  }
  if (exp != 0u)
    res = modmul_u64(res, base, mod);
  return res;
}

void modpow_batch_same_base(uint32_t base, const uint32_t *exps, uint32_t *out,
                            size_t count, uint32_t mod) {
  uint32_t pow2[32];
  pow2[0] = base % mod;
  for (unsigned b = 1u; b < 32u; ++b)
    pow2[b] = (uint32_t)(((uint64_t)pow2[b - 1u] * pow2[b - 1u]) % mod);
  for (size_t i = 0; i < count; ++i) {
    uint32_t e = exps[i];
    uint64_t res = 1u;
    for (unsigned b = 0u; e != 0u; ++b, e >>= 1) {
      if ((e & 1u) != 0u)
        res = (res * pow2[b]) % mod;
    }
    out[i] = (uint32_t)res;
  }
}

int main(int argc, char **argv) {
  uint32_t base = (uint32_t)argc * 7u + (unsigned char)argv[0][0] + 5u;
  uint32_t exp = (uint32_t)argc * 13u + 97u;
  uint32_t mod = 1000000007u;
  uint32_t small_mod = 65521u;
  uint32_t exps[16];
  uint32_t outs[16];
  for (size_t i = 0; i < 16u; ++i)
    exps[i] = exp + (uint32_t)(i * 19u);

  modpow_batch_same_base(base, exps, outs, 16u, mod);
  uint64_t acc = modpow_u64_lsb(base, exp, mod) ^
                 modpow_u64_msb(base, exp, mod) ^
                 modpow_u64_recursive(base, exp, mod) ^
                 modpow_u32_direct(base, exp, mod) ^
                 modpow_u64_branchless(base, exp, mod) ^
                 modpow_u64_base4_window(base, exp, mod) ^
                 modpow_montgomery_u32(base, exp, mod) ^
                 modpow_barrett_u32(base, exp, small_mod) ^
                 modpow_fermat_reduce(base, (uint64_t)exp * 1000003u, mod) ^
                 modpow_unrolled_2x(base, exp, mod);
  for (size_t i = 0; i < 16u; ++i)
    acc ^= outs[i];
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
