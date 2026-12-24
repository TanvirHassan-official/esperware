#include <stddef.h>
#include <stdint.h>

struct factor_power {
  uint32_t prime;
  uint32_t exp;
};

static uint32_t gcd_u32(uint32_t a, uint32_t b) {
  while (b != 0u) {
    uint32_t t = a % b;
    a = b;
    b = t;
  }
  return a;
}

static uint32_t isqrt_u32(uint32_t n) {
  uint32_t x = n;
  uint32_t y = (x + 1u) / 2u;
  while (y < x) {
    x = y;
    y = (x + n / x) / 2u;
  }
  return x;
}

static uint32_t rho_step(uint32_t x, uint32_t c, uint32_t n) {
  return (uint32_t)(((uint64_t)x * x + c) % n);
}

// Contrasts trial, wheel, Pollard rho (Floyd/Brent), Fermat, and arithmetic fns.
size_t factor_trial_basic(uint32_t n, uint32_t *out, size_t max_out) {
  size_t k = 0u;
  for (uint32_t d = 2u; d <= n / d && k < max_out; ++d) {
    while (n % d == 0u && k < max_out) {
      out[k++] = d;
      n /= d;
    }
  }
  if (n > 1u && k < max_out)
    out[k++] = n;
  return k;
}

size_t factor_trial_wheel_6k(uint32_t n, uint32_t *out, size_t max_out) {
  size_t k = 0u;
  while ((n & 1u) == 0u && k < max_out) {
    out[k++] = 2u;
    n >>= 1;
  }
  while (n % 3u == 0u && k < max_out) {
    out[k++] = 3u;
    n /= 3u;
  }
  for (uint32_t d = 5u; d <= n / d && k < max_out; d += 6u) {
    while (n % d == 0u && k < max_out) {
      out[k++] = d;
      n /= d;
    }
    while (n % (d + 2u) == 0u && k < max_out) {
      out[k++] = d + 2u;
      n /= d + 2u;
    }
  }
  if (n > 1u && k < max_out)
    out[k++] = n;
  return k;
}

size_t factor_with_exponents(uint32_t n, struct factor_power *out,
                             size_t max_out) {
  size_t k = 0u;
  for (uint32_t d = 2u; d <= n / d && k < max_out; ++d) {
    if (n % d == 0u) {
      uint32_t e = 0u;
      while (n % d == 0u) {
        n /= d;
        ++e;
      }
      out[k].prime = d;
      out[k].exp = e;
      ++k;
    }
  }
  if (n > 1u && k < max_out) {
    out[k].prime = n;
    out[k].exp = 1u;
    ++k;
  }
  return k;
}

uint32_t factor_pollard_rho_floyd(uint32_t n, uint32_t seed_c) {
  if (n <= 1u)
    return n;
  if ((n & 1u) == 0u)
    return 2u;
  uint32_t c = (seed_c % (n - 1u)) + 1u;
  uint32_t x = 2u % n;
  uint32_t y = x;
  uint32_t d = 1u;
  for (uint32_t iter = 0u; d == 1u && iter < 100000u; ++iter) {
    x = rho_step(x, c, n);
    y = rho_step(rho_step(y, c, n), c, n);
    uint32_t diff = x > y ? x - y : y - x;
    d = gcd_u32(diff, n);
  }
  return d == n ? 0u : d;
}

uint32_t factor_pollard_rho_brent(uint32_t n, uint32_t seed_c) {
  if (n <= 1u)
    return n;
  if ((n & 1u) == 0u)
    return 2u;
  uint32_t c = (seed_c % (n - 1u)) + 1u;
  uint32_t y = 2u % n, x = y, ys = y;
  uint32_t r = 1u, g = 1u, q = 1u;
  const uint32_t m = 16u;
  while (g == 1u && r < 65536u) {
    x = y;
    for (uint32_t i = 0; i < r; ++i)
      y = rho_step(y, c, n);
    uint32_t k = 0u;
    while (k < r && g == 1u) {
      ys = y;
      uint32_t lim = m < (r - k) ? m : (r - k);
      for (uint32_t i = 0; i < lim; ++i) {
        y = rho_step(y, c, n);
        uint32_t diff = x > y ? x - y : y - x;
        q = (uint32_t)(((uint64_t)q * diff) % n);
      }
      g = gcd_u32(q, n);
      k += m;
    }
    r <<= 1;
  }
  if (g == n) {
    do {
      ys = rho_step(ys, c, n);
      uint32_t diff = x > ys ? x - ys : ys - x;
      g = gcd_u32(diff, n);
    } while (g == 1u);
  }
  return g == n ? 0u : g;
}

uint32_t factor_fermat_diff_sq(uint32_t n) {
  if (n <= 1u)
    return n;
  if ((n & 1u) == 0u)
    return 2u;
  uint32_t a = isqrt_u32(n);
  if (a * a < n)
    ++a;
  for (uint32_t iter = 0u; iter < 4096u; ++iter) {
    uint32_t b2 = a * a - n;
    uint32_t b = isqrt_u32(b2);
    if (b * b == b2)
      return a - b;
    ++a;
  }
  return 1u;
}

uint32_t factor_omega_distinct(uint32_t n) {
  uint32_t count = 0u;
  for (uint32_t d = 2u; d <= n / d; ++d) {
    if (n % d == 0u) {
      ++count;
      while (n % d == 0u)
        n /= d;
    }
  }
  if (n > 1u)
    ++count;
  return count;
}

uint32_t factor_big_omega_total(uint32_t n) {
  uint32_t count = 0u;
  for (uint32_t d = 2u; d <= n / d; ++d) {
    while (n % d == 0u) {
      ++count;
      n /= d;
    }
  }
  if (n > 1u)
    ++count;
  return count;
}

uint32_t factor_totient_phi(uint32_t n) {
  uint32_t result = n;
  for (uint32_t d = 2u; d <= n / d; ++d) {
    if (n % d == 0u) {
      while (n % d == 0u)
        n /= d;
      result -= result / d;
    }
  }
  if (n > 1u)
    result -= result / n;
  return result;
}

uint32_t factor_divisor_count(uint32_t n) {
  uint32_t total = 1u;
  for (uint32_t d = 2u; d <= n / d; ++d) {
    if (n % d == 0u) {
      uint32_t e = 0u;
      while (n % d == 0u) {
        n /= d;
        ++e;
      }
      total *= e + 1u;
    }
  }
  if (n > 1u)
    total *= 2u;
  return total;
}

uint32_t factor_largest_prime(uint32_t n) {
  uint32_t last = 1u;
  for (uint32_t d = 2u; d <= n / d; ++d) {
    while (n % d == 0u) {
      last = d;
      n /= d;
    }
  }
  return n > 1u ? n : last;
}

int main(int argc, char **argv) {
  uint32_t n = (uint32_t)argc * 30u + (unsigned char)argv[0][0] + 210u;
  uint32_t semiprime = 10403u;
  uint32_t f1[32], f2[32];
  struct factor_power fp[16];

  size_t c1 = factor_trial_basic(n, f1, 32u);
  size_t c2 = factor_trial_wheel_6k(n, f2, 32u);
  size_t c3 = factor_with_exponents(n, fp, 16u);
  uint32_t acc = (uint32_t)(c1 + c2 + c3) +
                 factor_pollard_rho_floyd(semiprime, (uint32_t)argc) +
                 factor_pollard_rho_brent(semiprime, (uint32_t)argc + 2u) +
                 factor_fermat_diff_sq(semiprime) + factor_omega_distinct(n) +
                 factor_big_omega_total(n) + factor_totient_phi(n) +
                 factor_divisor_count(n) + factor_largest_prime(n);
  for (size_t i = 0; i < c1; ++i)
    acc ^= f1[i];
  for (size_t i = 0; i < c2; ++i)
    acc ^= f2[i];
  for (size_t i = 0; i < c3; ++i)
    acc += fp[i].prime * fp[i].exp;
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
