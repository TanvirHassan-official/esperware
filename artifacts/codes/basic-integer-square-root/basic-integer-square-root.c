#include <stddef.h>
#include <stdint.h>

// Variants contrast linear odd-sum, binary search, Heron/Newton, and digit-by-digit.
uint32_t isqrt_u32_linear_odd(uint32_t n) {
  uint32_t root = 0u;
  uint32_t odd = 1u;
  uint32_t rem = n;
  while (rem >= odd) {
    rem -= odd;
    odd += 2u;
    ++root;
  }
  return root;
}

uint32_t isqrt_u32_binary_search(uint32_t n) {
  uint32_t lo = 0u;
  uint32_t hi = 65535u;
  uint32_t ans = 0u;
  while (lo <= hi) {
    uint32_t mid = lo + ((hi - lo) >> 1u);
    uint32_t sq = mid * mid;
    if (sq <= n) {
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

uint32_t isqrt_u32_binary_div(uint32_t n) {
  if (n < 2u)
    return n;
  uint32_t lo = 1u;
  uint32_t hi = n >> 1u;
  uint32_t ans = 1u;
  while (lo <= hi) {
    uint32_t mid = lo + ((hi - lo) >> 1u);
    if (mid <= n / mid) {
      ans = mid;
      lo = mid + 1u;
    } else {
      hi = mid - 1u;
    }
  }
  return ans;
}

uint32_t isqrt_u32_newton(uint32_t n) {
  if (n < 2u)
    return n;
  uint32_t x = n >> 1u;
  while (1) {
    uint32_t next = (x + n / x) >> 1u;
    if (next >= x)
      return x;
    x = next;
  }
}

uint32_t isqrt_u32_newton_pow2_seed(uint32_t n) {
  if (n < 2u)
    return n;
  unsigned bits = 0u;
  uint32_t tmp = n;
  while (tmp != 0u) {
    tmp >>= 1u;
    ++bits;
  }
  uint32_t x = 1u << ((bits + 1u) >> 1u);
  while (1) {
    uint32_t next = (x + n / x) >> 1u;
    if (next >= x)
      return x;
    x = next;
  }
}

uint32_t isqrt_u32_digit_by_digit(uint32_t n) {
  uint32_t res = 0u;
  uint32_t bit = 1u << 30u;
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

uint32_t isqrt_u32_digit_branchless(uint32_t n) {
  uint32_t res = 0u;
  uint32_t bit = 1u << 30u;
  for (unsigned i = 0u; i < 16u; ++i) {
    uint32_t trial = res + bit;
    uint32_t take = n >= trial ? 1u : 0u;
    uint32_t mask = 0u - take;
    n -= trial & mask;
    res = (res >> 1u) + (bit & mask);
    bit >>= 2u;
  }
  return res;
}

uint32_t isqrt_u32_nonrestoring(uint32_t n) {
  uint32_t rem = 0u;
  uint32_t q = 0u;
  for (int i = 15; i >= 0; --i) {
    uint32_t pair = (n >> (unsigned)(i * 2)) & 3u;
    uint32_t neg = rem >> 31u;
    rem = (rem << 2u) | pair;
    uint32_t trial = neg ? ((q << 2u) | 3u) : ((q << 2u) | 1u);
    rem = neg ? (rem + trial) : (rem - trial);
    q = (q << 1u) | ((rem >> 31u) ^ 1u);
  }
  return q;
}

uint32_t isqrt_u32_unroll4(uint32_t n) {
  uint32_t res = 0u;
  uint32_t bit = 1u << 30u;
  for (unsigned i = 0u; i < 4u; ++i) {
    uint32_t t0 = res + bit;
    uint32_t m0 = 0u - (uint32_t)(n >= t0);
    n -= t0 & m0;
    res = (res >> 1u) + (bit & m0);
    bit >>= 2u;
    uint32_t t1 = res + bit;
    uint32_t m1 = 0u - (uint32_t)(n >= t1);
    n -= t1 & m1;
    res = (res >> 1u) + (bit & m1);
    bit >>= 2u;
    uint32_t t2 = res + bit;
    uint32_t m2 = 0u - (uint32_t)(n >= t2);
    n -= t2 & m2;
    res = (res >> 1u) + (bit & m2);
    bit >>= 2u;
    uint32_t t3 = res + bit;
    uint32_t m3 = 0u - (uint32_t)(n >= t3);
    n -= t3 & m3;
    res = (res >> 1u) + (bit & m3);
    bit >>= 2u;
  }
  return res;
}

uint32_t isqrt_u32_ceil(uint32_t n) {
  uint32_t r = isqrt_u32_digit_branchless(n);
  return (r * r < n) ? (r + 1u) : r;
}

uint64_t isqrt_u64_digit(uint64_t n) {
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

uint64_t isqrt_u64_newton(uint64_t n) {
  if (n < 2u)
    return n;
  unsigned bits = 0u;
  uint64_t tmp = n;
  while (tmp != 0u) {
    tmp >>= 1u;
    ++bits;
  }
  uint64_t x = 1ull << ((bits + 1u) >> 1u);
  while (1) {
    uint64_t next = (x + n / x) >> 1u;
    if (next >= x)
      return x;
    x = next;
  }
}

int main(int argc, char **argv) {
  uint32_t base = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  uint32_t n = (base * 2654435761u) ^ (base << 9u);
  uint32_t small = n & 0xffffu;
  uint64_t wide = ((uint64_t)n << 21u) | (uint64_t)(n ^ 0x5a5a5a5au);
  uint32_t mix = isqrt_u32_linear_odd(small) ^
                 isqrt_u32_binary_search(n) ^
                 isqrt_u32_binary_div(n) ^
                 isqrt_u32_newton(n) ^
                 isqrt_u32_newton_pow2_seed(n) ^
                 isqrt_u32_digit_by_digit(n) ^
                 isqrt_u32_digit_branchless(n) ^
                 isqrt_u32_nonrestoring(n) ^
                 isqrt_u32_unroll4(n) ^
                 isqrt_u32_ceil(n) ^
                 (uint32_t)(isqrt_u64_digit(wide) ^ isqrt_u64_newton(wide));
  return (int)(mix & 0x7fu) + (argv[0][0] == 0);
}
