#include <stddef.h>
#include <stdint.h>

struct mr_decomp {
  uint64_t d;
  uint32_t s;
};

static uint64_t modmul_u64(uint64_t a, uint64_t b, uint64_t mod) {
  uint64_t res = 0u;
  a %= mod;
  b %= mod;
  while (b != 0u) {
    if ((b & 1u) != 0u)
      res = res >= mod - a ? res - (mod - a) : res + a;
    a = a >= mod - a ? a - (mod - a) : a + a;
    b >>= 1;
  }
  return res;
}

static uint64_t modpow_u64(uint64_t base, uint64_t exp, uint64_t mod) {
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

static uint32_t modpow_u32(uint32_t base, uint32_t exp, uint32_t mod) {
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

struct mr_decomp mr_decompose_d_s(uint64_t n) {
  struct mr_decomp out = {n > 0u ? n - 1u : 0u, 0u};
  while (out.d != 0u && (out.d & 1u) == 0u) {
    out.d >>= 1;
    ++out.s;
  }
  return out;
}

uint32_t mr_witness_u32(uint32_t n, uint32_t base) {
  if (n < 2u || (n & 1u) == 0u)
    return 0u;
  uint32_t d = n - 1u;
  uint32_t s = 0u;
  while ((d & 1u) == 0u) {
    d >>= 1;
    ++s;
  }
  uint32_t a = base % n;
  if (a == 0u)
    return 1u;
  uint64_t x = modpow_u32(a, d, n);
  if (x == 1u || x == n - 1u)
    return 1u;
  for (uint32_t r = 1u; r < s; ++r) {
    x = (x * x) % n;
    if (x == n - 1u)
      return 1u;
  }
  return 0u;
}

uint32_t mr_witness_u64_safe(uint64_t n, uint64_t base) {
  if (n < 2u || (n & 1u) == 0u)
    return 0u;
  struct mr_decomp ds = mr_decompose_d_s(n);
  uint64_t a = base % n;
  if (a == 0u)
    return 1u;
  uint64_t x = modpow_u64(a, ds.d, n);
  if (x == 1u || x == n - 1u)
    return 1u;
  for (uint32_t r = 1u; r < ds.s; ++r) {
    x = modmul_u64(x, x, n);
    if (x == n - 1u)
      return 1u;
  }
  return 0u;
}

uint32_t mr_witness_branchless_check(uint32_t n, uint32_t base) {
  if (n < 3u || (n & 1u) == 0u)
    return (uint32_t)(n == 2u);
  uint32_t d = n - 1u;
  uint32_t s = 0u;
  while ((d & 1u) == 0u) {
    d >>= 1;
    ++s;
  }
  uint32_t a = base % n;
  if (a == 0u)
    return 1u;
  uint64_t x = modpow_u32(a, d, n);
  uint32_t passed = (uint32_t)(x == 1u || x == n - 1u);
  for (uint32_t r = 1u; r < s; ++r) {
    x = (x * x) % n;
    passed |= (uint32_t)(x == n - 1u);
  }
  return passed;
}

uint32_t mr_deterministic_u32(uint32_t n) {
  static const uint32_t bases[3] = {2u, 7u, 61u};
  if (n < 2u)
    return 0u;
  if (n == 2u || n == 7u || n == 61u)
    return 1u;
  if ((n & 1u) == 0u)
    return 0u;
  for (size_t i = 0; i < 3u; ++i) {
    if (bases[i] < n && mr_witness_u32(n, bases[i]) == 0u)
      return 0u;
  }
  return 1u;
}

uint32_t mr_deterministic_u64_small(uint64_t n) {
  static const uint64_t bases[7] = {2u, 3u, 5u, 7u, 11u, 13u, 17u};
  if (n < 2u)
    return 0u;
  for (size_t i = 0; i < 7u; ++i) {
    if (n == bases[i])
      return 1u;
    if (n % bases[i] == 0u)
      return 0u;
  }
  for (size_t i = 0; i < 7u; ++i) {
    if (mr_witness_u64_safe(n, bases[i]) == 0u)
      return 0u;
  }
  return 1u;
}

static uint32_t mont_redc_u32(uint64_t t, uint32_t mod, uint32_t inv) {
  uint32_t m = (uint32_t)t * inv;
  uint64_t u = (t + (uint64_t)m * mod) >> 32;
  return u >= mod ? (uint32_t)(u - mod) : (uint32_t)u;
}

uint32_t mr_montgomery_witness(uint32_t n, uint32_t base) {
  if (n < 3u || (n & 1u) == 0u)
    return (uint32_t)(n == 2u);
  uint32_t inv = 1u;
  for (unsigned i = 0; i < 5u; ++i)
    inv *= 2u - n * inv;
  inv = 0u - inv;
  uint32_t r2 =
      (uint32_t)((((uint64_t)1u << 32) % n * (((uint64_t)1u << 32) % n)) % n);
  uint32_t one_m = mont_redc_u32((uint64_t)r2, n, inv);
  uint32_t neg_one_m = n - one_m;
  uint32_t cur = mont_redc_u32((uint64_t)(base % n) * r2, n, inv);
  uint32_t d = n - 1u;
  uint32_t s = 0u;
  while ((d & 1u) == 0u) {
    d >>= 1;
    ++s;
  }
  uint32_t x = one_m;
  while (d != 0u) {
    if ((d & 1u) != 0u)
      x = mont_redc_u32((uint64_t)x * cur, n, inv);
    cur = mont_redc_u32((uint64_t)cur * cur, n, inv);
    d >>= 1;
  }
  if (x == one_m || x == neg_one_m)
    return 1u;
  for (uint32_t r = 1u; r < s; ++r) {
    x = mont_redc_u32((uint64_t)x * x, n, inv);
    if (x == neg_one_m)
      return 1u;
  }
  return 0u;
}

uint32_t mr_strong_probable_prime_base2(uint32_t n) {
  return mr_witness_u32(n, 2u);
}

uint32_t mr_count_liars(uint32_t n, uint32_t max_base) {
  uint32_t count = 0u;
  for (uint32_t b = 2u; b <= max_base && b < n; ++b)
    count += mr_witness_u32(n, b);
  return count;
}

uint32_t mr_next_probable_prime(uint32_t n) {
  if (n <= 2u)
    return 2u;
  if ((n & 1u) == 0u)
    ++n;
  while (mr_deterministic_u32(n) == 0u)
    n += 2u;
  return n;
}

uint32_t mr_count_primes_array(const uint32_t *values, size_t count) {
  uint32_t total = 0u;
  for (size_t i = 0; i < count; ++i)
    total += mr_deterministic_u32(values[i]);
  return total;
}

int main(int argc, char **argv) {
  uint32_t n = (uint32_t)argc * 6u + (unsigned char)argv[0][0] + 1009u;
  if ((n & 1u) == 0u)
    ++n;
  uint32_t composite = 341u;
  uint32_t values[24];
  for (size_t i = 0; i < 24u; ++i)
    values[i] = n + (uint32_t)(i * 2u);

  struct mr_decomp ds = mr_decompose_d_s(n);
  uint64_t acc = ds.d + ds.s + mr_witness_u32(n, 2u) +
                 mr_witness_u64_safe((uint64_t)n * 1000003ULL + 2ULL, 3u) +
                 mr_witness_branchless_check(n, 7u) + mr_deterministic_u32(n) +
                 mr_deterministic_u64_small(n) + mr_montgomery_witness(n, 7u) +
                 mr_strong_probable_prime_base2(composite) +
                 mr_count_liars(composite, 20u) +
                 mr_next_probable_prime(n + 50u) +
                 mr_count_primes_array(values, 24u);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
