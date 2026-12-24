#include <stddef.h>
#include <stdint.h>

// Variants contrast general k-th root search, Newton, Halley, and bit-serial cube root.
static uint64_t pow_sat_u64(uint64_t base, unsigned exp, uint64_t limit) {
  uint64_t acc = 1u;
  for (unsigned i = 0u; i < exp; ++i) {
    if (base != 0u && acc > limit / base)
      return limit + 1u;
    acc *= base;
  }
  return acc;
}

uint64_t iroot_u64_binary_search(uint64_t n, unsigned k) {
  if (k == 0u)
    return 0u;
  if (k == 1u || n < 2u)
    return n;
  uint64_t lo = 1u;
  uint64_t hi = n;
  uint64_t ans = 1u;
  while (lo <= hi) {
    uint64_t mid = lo + ((hi - lo) >> 1u);
    uint64_t p = pow_sat_u64(mid, k, n);
    if (p <= n) {
      ans = mid;
      lo = mid + 1u;
    } else {
      hi = mid - 1u;
    }
  }
  return ans;
}

uint64_t iroot_u64_newton(uint64_t n, unsigned k) {
  if (k == 0u)
    return 0u;
  if (k == 1u || n < 2u)
    return n;
  uint64_t km1 = (uint64_t)(k - 1u);
  uint64_t x = n;
  while (1) {
    uint64_t p = pow_sat_u64(x, k - 1u, n);
    uint64_t q = p > n ? 0u : (n / p);
    uint64_t next = (km1 * x + q) / (uint64_t)k;
    if (next >= x)
      return x;
    x = next;
  }
}

uint64_t iroot_u64_newton_shift_seed(uint64_t n, unsigned k) {
  if (k == 0u)
    return 0u;
  if (k == 1u || n < 2u)
    return n;
  unsigned bits = 0u;
  uint64_t tmp = n;
  while (tmp != 0u) {
    tmp >>= 1u;
    ++bits;
  }
  unsigned shift = (bits + k - 1u) / k;
  uint64_t x = 1ull << (shift < 63u ? shift : 62u);
  uint64_t km1 = (uint64_t)(k - 1u);
  while (1) {
    uint64_t p = pow_sat_u64(x, k - 1u, n);
    uint64_t q = p > n ? 0u : (n / p);
    uint64_t next = (km1 * x + q) / (uint64_t)k;
    if (next >= x)
      return x;
    x = next;
  }
}

uint32_t icbrt_u32_binary_search(uint32_t n) {
  uint32_t lo = 0u;
  uint32_t hi = 1625u;
  uint32_t ans = 0u;
  while (lo <= hi) {
    uint32_t mid = lo + ((hi - lo) >> 1u);
    uint64_t cube = (uint64_t)mid * (uint64_t)mid * (uint64_t)mid;
    if (cube <= (uint64_t)n) {
      ans = mid;
      lo = mid + 1u;
    } else {
      if (mid == 0u)
        break;
      hi = mid - 1u;
    }
  }
  return ans;
}

uint32_t icbrt_u32_digit_by_digit(uint32_t n) {
  uint32_t y = 0u;
  for (int s = 30; s >= 0; s -= 3) {
    y += y;
    uint32_t b = 3u * y * (y + 1u) + 1u;
    if ((n >> (unsigned)s) >= b) {
      n -= b << (unsigned)s;
      y += 1u;
    }
  }
  return y;
}

uint32_t icbrt_u32_newton(uint32_t n) {
  if (n < 2u)
    return n;
  uint64_t x = (uint64_t)n;
  uint64_t target = (uint64_t)n;
  while (1) {
    uint64_t sq = x * x;
    uint64_t q = sq > target ? 0u : (target / sq);
    uint64_t next = (2u * x + q) / 3u;
    if (next >= x)
      return (uint32_t)x;
    x = next;
  }
}

static uint64_t isqrt_local(uint64_t n) {
  uint64_t res = 0u;
  uint64_t bit = 1ull << 62u;
  while (bit > n)
    bit >>= 2u;
  while (bit != 0u) {
    if (n >= res + bit) {
      n -= res + bit;
      res = (res >> 1u) + bit;
    } else {
      res >>= 1u;
    }
    bit >>= 2u;
  }
  return res;
}

uint64_t iroot4_u64_nested_isqrt(uint64_t n) {
  return isqrt_local(isqrt_local(n));
}

uint64_t iroot_u64_halley(uint64_t n, unsigned k) {
  if (k == 0u)
    return 0u;
  if (k == 1u || n < 2u)
    return n;
  uint64_t x = iroot_u64_newton_shift_seed(n, k);
  uint64_t kp1 = (uint64_t)(k + 1u);
  uint64_t km1 = (uint64_t)(k - 1u);
  uint64_t p = pow_sat_u64(x, k, n);
  uint64_t num = kp1 * n + km1 * p;
  uint64_t den = km1 * n + kp1 * p;
  if (den == 0u)
    return x;
  uint64_t cand = (x * (num / 1u)) / den;
  while (cand != 0u && pow_sat_u64(cand, k, n) > n)
    --cand;
  while (pow_sat_u64(cand + 1u, k, n) <= n)
    ++cand;
  return cand;
}

uint64_t iroot_u64_ceil(uint64_t n, unsigned k) {
  uint64_t r = iroot_u64_newton_shift_seed(n, k);
  if (k == 0u)
    return 0u;
  uint64_t p = pow_sat_u64(r, k, n);
  return (p < n) ? (r + 1u) : r;
}

uint64_t iroot_u64_exact_flag(uint64_t n, unsigned k) {
  uint64_t r = iroot_u64_newton_shift_seed(n, k);
  uint64_t exact = (k != 0u && pow_sat_u64(r, k, n) == n) ? 1u : 0u;
  return (exact << 32u) | (r & 0xffffffffu);
}

uint32_t iroot_u32_fixed_q16(uint32_t n_int, unsigned k) {
  if (k == 0u)
    return 0u;
  if (k == 1u)
    return n_int << 16u;
  uint64_t target = (uint64_t)n_int;
  uint32_t base = (uint32_t)iroot_u64_newton_shift_seed(target, k);
  uint64_t x = (uint64_t)base << 16u;
  for (unsigned i = 0u; i < 4u; ++i) {
    uint64_t p = 1u << 16u;
    for (unsigned j = 0u; j < k - 1u; ++j)
      p = (p * x) >> 16u;
    if (p == 0u)
      break;
    uint64_t q = (target << 32u) / p;
    x = ((uint64_t)(k - 1u) * x + q) / (uint64_t)k;
  }
  return (uint32_t)x;
}

int main(int argc, char **argv) {
  uint32_t base = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  uint32_t n32 = (base * 2654435761u) ^ (base << 7u);
  uint64_t n64 = ((uint64_t)n32 << 16u) | (uint64_t)(base * 997u);
  unsigned k = (base % 4u) + 2u;
  uint64_t mix = iroot_u64_binary_search(n64, k) ^
                 iroot_u64_newton(n64, k) ^
                 iroot_u64_newton_shift_seed(n64, k) ^
                 (uint64_t)icbrt_u32_binary_search(n32) ^
                 (uint64_t)icbrt_u32_digit_by_digit(n32) ^
                 (uint64_t)icbrt_u32_newton(n32) ^
                 iroot4_u64_nested_isqrt(n64) ^
                 iroot_u64_halley(n64, k) ^
                 iroot_u64_ceil(n64, k) ^
                 iroot_u64_exact_flag(n64, k) ^
                 (uint64_t)iroot_u32_fixed_q16((n32 & 0xfffu) + 2u, 3u);
  return (int)((mix ^ (mix >> 32u)) & 0x7fu) + (argv[0][0] == 0);
}
