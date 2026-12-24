#include <stddef.h>
#include <stdint.h>

// Contrasts trial-division bounds, wheels, recursion, and prime search helpers.
uint32_t is_prime_naive_all(uint32_t n) {
  if (n < 2u)
    return 0u;
  for (uint32_t d = 2u; d < n; ++d) {
    if (n % d == 0u)
      return 0u;
  }
  return 1u;
}

uint32_t is_prime_half_bound(uint32_t n) {
  if (n < 2u)
    return 0u;
  for (uint32_t d = 2u; d <= n / 2u; ++d) {
    if (n % d == 0u)
      return 0u;
  }
  return 1u;
}

uint32_t is_prime_sqrt_bound(uint32_t n) {
  if (n < 2u)
    return 0u;
  for (uint32_t d = 2u; d <= n / d; ++d) {
    if (n % d == 0u)
      return 0u;
  }
  return 1u;
}

uint32_t is_prime_skip_even(uint32_t n) {
  if (n < 2u)
    return 0u;
  if (n == 2u)
    return 1u;
  if ((n & 1u) == 0u)
    return 0u;
  for (uint32_t d = 3u; d <= n / d; d += 2u) {
    if (n % d == 0u)
      return 0u;
  }
  return 1u;
}

uint32_t is_prime_wheel_6k(uint32_t n) {
  if (n < 2u)
    return 0u;
  if (n == 2u || n == 3u)
    return 1u;
  if (n % 2u == 0u || n % 3u == 0u)
    return 0u;
  for (uint32_t d = 5u; d <= n / d; d += 6u) {
    if (n % d == 0u || n % (d + 2u) == 0u)
      return 0u;
  }
  return 1u;
}

uint32_t is_prime_wheel_30(uint32_t n) {
  static const uint8_t inc[8] = {4, 2, 4, 2, 4, 6, 2, 6};
  if (n < 2u)
    return 0u;
  if (n == 2u || n == 3u || n == 5u)
    return 1u;
  if (n % 2u == 0u || n % 3u == 0u || n % 5u == 0u)
    return 0u;
  size_t idx = 0u;
  for (uint32_t d = 7u; d <= n / d; d += inc[idx]) {
    if (n % d == 0u)
      return 0u;
    idx = (idx + 1u) & 7u;
  }
  return 1u;
}

uint32_t is_prime_recursive_div(uint32_t n, uint32_t d) {
  if (n < 2u)
    return 0u;
  if (d > n / d)
    return 1u;
  if (n % d == 0u)
    return 0u;
  return is_prime_recursive_div(n, d == 2u ? 3u : d + 2u);
}

uint32_t is_prime_small_table_then_wheel(uint32_t n) {
  static const uint8_t small[15] = {2,  3,  5,  7,  11, 13, 17, 19,
                                    23, 29, 31, 37, 41, 43, 47};
  if (n < 2u)
    return 0u;
  for (size_t i = 0; i < 15u; ++i) {
    if (n == small[i])
      return 1u;
    if (n % small[i] == 0u)
      return 0u;
  }
  for (uint32_t d = 53u; d <= n / d; d += 6u) {
    if (n % d == 0u || n % (d + 2u) == 0u)
      return 0u;
  }
  return 1u;
}

uint32_t smallest_prime_factor(uint32_t n) {
  if (n < 2u)
    return n;
  if ((n & 1u) == 0u)
    return 2u;
  if (n % 3u == 0u)
    return 3u;
  for (uint32_t d = 5u; d <= n / d; d += 6u) {
    if (n % d == 0u)
      return d;
    if (n % (d + 2u) == 0u)
      return d + 2u;
  }
  return n;
}

uint32_t count_primes_range(uint32_t lo, uint32_t hi) {
  uint32_t count = 0u;
  for (uint32_t n = lo; n <= hi; ++n)
    count += is_prime_wheel_6k(n);
  return count;
}

uint32_t next_prime_wheel(uint32_t n) {
  if (n <= 2u)
    return 2u;
  if ((n & 1u) == 0u)
    ++n;
  while (is_prime_wheel_30(n) == 0u)
    n += 2u;
  return n;
}

int main(int argc, char **argv) {
  uint32_t n = (uint32_t)argc * 4u + (unsigned char)argv[0][0] + 101u;
  uint32_t lo = 50u + ((uint32_t)(unsigned)argc & 31u);
  uint32_t hi = lo + 120u;

  uint32_t acc = is_prime_naive_all(n) + is_prime_half_bound(n) +
                 is_prime_sqrt_bound(n) + is_prime_skip_even(n) +
                 is_prime_wheel_6k(n) + is_prime_wheel_30(n) +
                 is_prime_recursive_div(n, 2u) +
                 is_prime_small_table_then_wheel(n) +
                 smallest_prime_factor(n) + count_primes_range(lo, hi) +
                 next_prime_wheel(n + 1000u);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
