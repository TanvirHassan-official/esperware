#include <stddef.h>
#include <stdint.h>

struct gcd_result {
  uint64_t value;
  uint32_t steps;
};

struct fraction_u64 {
  uint64_t num;
  uint64_t den;
};

// Contrasts modulo, subtraction, recursive, branchless, and array-fold GCD.
uint64_t gcd_modulo_iter(uint64_t a, uint64_t b) {
  while (b != 0u) {
    uint64_t t = a % b;
    a = b;
    b = t;
  }
  return a;
}

uint64_t gcd_modulo_rec(uint64_t a, uint64_t b) {
  return b == 0u ? a : gcd_modulo_rec(b, a % b);
}

uint64_t gcd_sub_iter(uint64_t a, uint64_t b) {
  if (a == 0u)
    return b;
  if (b == 0u)
    return a;
  while (a != b) {
    if (a > b)
      a -= b;
    else
      b -= a;
  }
  return a;
}

uint64_t gcd_sub_branchless(uint64_t a, uint64_t b) {
  if (a == 0u)
    return b;
  if (b == 0u)
    return a;
  while (a != b) {
    uint64_t gt = 0ULL - (uint64_t)(a > b);
    uint64_t diff_ab = a - b;
    uint64_t diff_ba = b - a;
    a = (gt & diff_ab) | (~gt & a);
    b = (gt & b) | (~gt & diff_ba);
  }
  return a;
}

uint64_t gcd_modulo_swap_branch(uint64_t a, uint64_t b) {
  if (a < b) {
    uint64_t tmp = a;
    a = b;
    b = tmp;
  }
  while (b != 0u) {
    uint64_t r = a % b;
    a = b;
    b = r;
  }
  return a;
}

uint64_t gcd_modulo_unrolled_2x(uint64_t a, uint64_t b) {
  while (b != 0u) {
    a %= b;
    if (a == 0u)
      return b;
    b %= a;
  }
  return a;
}

uint64_t gcd_signed_abs(int64_t a, int64_t b) {
  uint64_t ua = a < 0 ? (0ULL - (uint64_t)a) : (uint64_t)a;
  uint64_t ub = b < 0 ? (0ULL - (uint64_t)b) : (uint64_t)b;
  while (ub != 0u) {
    uint64_t r = ua % ub;
    ua = ub;
    ub = r;
  }
  return ua;
}

uint64_t gcd_array_fold(const uint64_t *values, size_t count) {
  if (count == 0u)
    return 0u;
  uint64_t g = values[0];
  for (size_t i = 1u; i < count && g != 1u; ++i)
    g = gcd_modulo_iter(g, values[i]);
  return g;
}

uint64_t gcd_lcm_safe(uint64_t a, uint64_t b) {
  if (a == 0u || b == 0u)
    return 0u;
  return (a / gcd_modulo_iter(a, b)) * b;
}

struct gcd_result gcd_count_steps(uint64_t a, uint64_t b) {
  struct gcd_result res = {0u, 0u};
  while (b != 0u) {
    uint64_t r = a % b;
    a = b;
    b = r;
    ++res.steps;
  }
  res.value = a;
  return res;
}

struct fraction_u64 gcd_reduce_fraction(uint64_t num, uint64_t den) {
  struct fraction_u64 out = {num, den};
  if (den == 0u)
    return out;
  uint64_t g = gcd_modulo_iter(num, den);
  out.num = num / g;
  out.den = den / g;
  return out;
}

uint64_t gcd_pairwise_min(const uint64_t *values, size_t count) {
  uint64_t best = UINT64_MAX;
  for (size_t i = 0; i + 1u < count; ++i) {
    uint64_t g = gcd_modulo_iter(values[i], values[i + 1u]);
    if (g < best)
      best = g;
  }
  return count < 2u ? 0u : best;
}

int main(int argc, char **argv) {
  uint64_t a = (uint64_t)(unsigned)argc * 12u + (unsigned char)argv[0][0] + 6u;
  uint64_t b = a + 36u + (uint64_t)((unsigned)argc & 7u) * 6u;
  uint64_t values[16];
  for (size_t i = 0; i < 16u; ++i)
    values[i] = 12u * ((uint64_t)i + 1u) + (uint64_t)((unsigned)argc & 3u) * 6u;

  struct gcd_result counted = gcd_count_steps(a * 7u, b * 5u);
  struct fraction_u64 frac = gcd_reduce_fraction(a * 3u, b * 3u);

  uint64_t acc = gcd_modulo_iter(a, b) + gcd_modulo_rec(a, b) +
                 gcd_sub_iter(a & 255u, b & 255u) +
                 gcd_sub_branchless(a & 255u, b & 255u) +
                 gcd_modulo_swap_branch(a, b) + gcd_modulo_unrolled_2x(b, a) +
                 gcd_signed_abs(-(int64_t)a, (int64_t)b) +
                 gcd_array_fold(values, 16u) + gcd_lcm_safe(a, b) +
                 counted.value + counted.steps + frac.num + frac.den +
                 gcd_pairwise_min(values, 16u);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
