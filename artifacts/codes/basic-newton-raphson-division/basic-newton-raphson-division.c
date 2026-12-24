#include <stddef.h>
#include <stdint.h>
#include <string.h>

// Variants contrast fixed-point vs IEEE-754 NR, seed formulas, and Goldschmidt.
static uint32_t normalize_u32(uint32_t d, unsigned *shift_out) {
  unsigned shift = 0u;
  uint32_t x = d;
  while ((x & 0x80000000u) == 0u) {
    x <<= 1u;
    ++shift;
  }
  *shift_out = shift;
  return x;
}

uint32_t recip_nr_q16_fixed(uint32_t d_q16) {
  if (d_q16 == 0u)
    return 0u;
  uint32_t x = 0x00008000u;
  uint64_t two = (uint64_t)2u << 16u;
  for (unsigned i = 0u; i < 6u; ++i) {
    uint64_t dx = ((uint64_t)d_q16 * (uint64_t)x) >> 16u;
    uint64_t factor = two - dx;
    x = (uint32_t)(((uint64_t)x * factor) >> 16u);
  }
  return x;
}

uint32_t recip_nr_q30_fixed(uint32_t d_q30) {
  if (d_q30 == 0u)
    return 0u;
  uint32_t x = 1u << 30u;
  uint64_t two = (uint64_t)2u << 30u;
  for (unsigned i = 0u; i < 6u; ++i) {
    uint64_t dx = ((uint64_t)d_q30 * (uint64_t)x) >> 30u;
    uint64_t factor = two - dx;
    x = (uint32_t)(((uint64_t)x * factor) >> 30u);
  }
  return x;
}

uint32_t recip_nr_q30_lut_seed(uint32_t d_q30) {
  const uint32_t lut[16] = {
      2080374784u, 1953433757u, 1841100770u, 1740996401u,
      1651249828u, 1570316827u, 1496972540u, 1430164195u,
      1369062357u, 1312979541u, 1261296839u, 1213537806u,
      1169270182u, 1128120780u, 1089763195u, 1053914084u};
  unsigned idx = (d_q30 >> 26u) & 0xfu;
  uint32_t x = lut[idx];
  uint64_t two = (uint64_t)2u << 30u;
  for (unsigned i = 0u; i < 3u; ++i) {
    uint64_t dx = ((uint64_t)d_q30 * (uint64_t)x) >> 30u;
    uint64_t factor = two - dx;
    x = (uint32_t)(((uint64_t)x * factor) >> 30u);
  }
  return x;
}

uint32_t recip_nr_q30_linear_seed(uint32_t d_q30) {
  // 48/17 - 32/17 * d for d in [0.5, 1.0) scaled to Q30.
  const uint64_t c0 = 3031523834u;
  const uint64_t c1 = 2021015889u;
  uint32_t x = (uint32_t)(c0 - ((c1 * (uint64_t)d_q30) >> 30u));
  uint64_t two = (uint64_t)2u << 30u;
  for (unsigned i = 0u; i < 4u; ++i) {
    uint64_t dx = ((uint64_t)d_q30 * (uint64_t)x) >> 30u;
    uint64_t factor = two - dx;
    x = (uint32_t)(((uint64_t)x * factor) >> 30u);
  }
  return x;
}

uint32_t recip_nr_q30_early_exit(uint32_t d_q30) {
  if (d_q30 == 0u)
    return 0u;
  uint32_t x = 1u << 30u;
  uint64_t two = (uint64_t)2u << 30u;
  for (unsigned i = 0u; i < 12u; ++i) {
    uint64_t dx = ((uint64_t)d_q30 * (uint64_t)x) >> 30u;
    uint64_t factor = two - dx;
    uint32_t next = (uint32_t)(((uint64_t)x * factor) >> 30u);
    if (next == x)
      break;
    x = next;
  }
  return x;
}

uint32_t div_nr_u32_by_recip(uint32_t n, uint32_t d) {
  if (d == 0u)
    return 0u;
  unsigned shift = 0u;
  uint32_t dn = normalize_u32(d, &shift);
  uint32_t d_q30 = dn >> 2u;
  uint32_t inv = recip_nr_q30_linear_seed(d_q30);
  uint64_t q = ((uint64_t)n * (uint64_t)inv) >> (62u - shift);
  uint64_t prod = q * (uint64_t)d;
  while (prod > (uint64_t)n) {
    --q;
    prod -= (uint64_t)d;
  }
  while ((uint64_t)n - prod >= (uint64_t)d) {
    ++q;
    prod += (uint64_t)d;
  }
  return (uint32_t)q;
}

uint32_t div_nr_goldschmidt_q30(uint32_t n_q30, uint32_t d_q30) {
  uint64_t n = (uint64_t)n_q30;
  uint64_t d = (uint64_t)d_q30;
  uint64_t two = (uint64_t)2u << 30u;
  for (unsigned i = 0u; i < 6u; ++i) {
    uint64_t f = two - d;
    n = (n * f) >> 30u;
    d = (d * f) >> 30u;
  }
  return (uint32_t)n;
}

uint32_t div_nr_double_basic(uint32_t n, uint32_t d) {
  if (d == 0u)
    return 0u;
  double num = (double)n;
  double den = (double)d;
  uint64_t bits = 0u;
  memcpy(&bits, &den, sizeof(bits));
  int64_t exp = (int64_t)((bits >> 52u) & 0x7ffu) - 1023;
  uint64_t norm_bits = (bits & 0x000fffffffffffffull) | 0x3fe0000000000000ull;
  double dm = 0.0;
  memcpy(&dm, &norm_bits, sizeof(dm));
  double x = 1.5;
  for (unsigned i = 0u; i < 6u; ++i)
    x = x * (2.0 - dm * x);
  uint64_t x_bits = 0u;
  memcpy(&x_bits, &x, sizeof(x_bits));
  uint64_t new_exp = (uint64_t)((int64_t)((x_bits >> 52u) & 0x7ffu) - exp - 1);
  x_bits = (x_bits & 0x800fffffffffffffull) | (new_exp << 52u);
  double inv = 0.0;
  memcpy(&inv, &x_bits, sizeof(inv));
  return (uint32_t)(num * inv);
}

uint32_t div_nr_double_linear_seed(uint32_t n, uint32_t d) {
  if (d == 0u)
    return 0u;
  double num = (double)n;
  double den = (double)d;
  uint64_t bits = 0u;
  memcpy(&bits, &den, sizeof(bits));
  int64_t exp = (int64_t)((bits >> 52u) & 0x7ffu) - 1023;
  uint64_t norm_bits = (bits & 0x000fffffffffffffull) | 0x3fe0000000000000ull;
  double dm = 0.0;
  memcpy(&dm, &norm_bits, sizeof(dm));
  double x = (48.0 / 17.0) - (32.0 / 17.0) * dm;
  for (unsigned i = 0u; i < 4u; ++i)
    x = x * (2.0 - dm * x);
  uint64_t x_bits = 0u;
  memcpy(&x_bits, &x, sizeof(x_bits));
  uint64_t new_exp = (uint64_t)((int64_t)((x_bits >> 52u) & 0x7ffu) - exp - 1);
  x_bits = (x_bits & 0x800fffffffffffffull) | (new_exp << 52u);
  double inv = 0.0;
  memcpy(&inv, &x_bits, sizeof(inv));
  return (uint32_t)(num * inv);
}

uint32_t div_nr_double_unrolled(uint32_t n, uint32_t d) {
  if (d == 0u)
    return 0u;
  double den = (double)d;
  uint64_t bits = 0u;
  memcpy(&bits, &den, sizeof(bits));
  int64_t exp = (int64_t)((bits >> 52u) & 0x7ffu) - 1023;
  uint64_t norm_bits = (bits & 0x000fffffffffffffull) | 0x3fe0000000000000ull;
  double dm = 0.0;
  memcpy(&dm, &norm_bits, sizeof(dm));
  double x = (48.0 / 17.0) - (32.0 / 17.0) * dm;
  x *= (2.0 - dm * x);
  x *= (2.0 - dm * x);
  x *= (2.0 - dm * x);
  x *= (2.0 - dm * x);
  uint64_t x_bits = 0u;
  memcpy(&x_bits, &x, sizeof(x_bits));
  uint64_t new_exp = (uint64_t)((int64_t)((x_bits >> 52u) & 0x7ffu) - exp - 1);
  x_bits = (x_bits & 0x800fffffffffffffull) | (new_exp << 52u);
  double inv = 0.0;
  memcpy(&inv, &x_bits, sizeof(inv));
  return (uint32_t)((double)n * inv);
}

uint32_t div_nr_batch_const_divisor(const uint32_t *nums, size_t count, uint32_t d) {
  if (d == 0u)
    return 0u;
  unsigned shift = 0u;
  uint32_t dn = normalize_u32(d, &shift);
  uint32_t inv = recip_nr_q30_linear_seed(dn >> 2u);
  unsigned rshift = 62u - shift;
  uint32_t sum = 0u;
  for (size_t i = 0u; i < count; ++i) {
    uint64_t q = ((uint64_t)nums[i] * (uint64_t)inv) >> rshift;
    uint64_t prod = q * (uint64_t)d;
    if (prod > (uint64_t)nums[i])
      --q;
    else if ((uint64_t)nums[i] - prod >= (uint64_t)d)
      ++q;
    sum += (uint32_t)q;
  }
  return sum;
}

int main(int argc, char **argv) {
  uint32_t nums[32];
  uint32_t base = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0u; i < 32u; ++i)
    nums[i] = (base + (uint32_t)i * 97u) * 1664525u + 1013904223u;
  uint32_t d_q16 = 0x0000c000u + ((base * 37u) & 0x3fffu);
  uint32_t d_q30 = (1u << 29u) + ((base * 8191u) & 0x1fffffffu);
  uint32_t n_q30 = (1u << 28u) + ((base * 4093u) & 0x0fffffffu);
  uint32_t n = nums[0];
  uint32_t d = (base * 13u) % 997u + 17u;
  uint32_t mix = recip_nr_q16_fixed(d_q16) ^
                 recip_nr_q30_fixed(d_q30) ^
                 recip_nr_q30_lut_seed(d_q30) ^
                 recip_nr_q30_linear_seed(d_q30) ^
                 recip_nr_q30_early_exit(d_q30) ^
                 div_nr_u32_by_recip(n, d) ^
                 div_nr_goldschmidt_q30(n_q30, d_q30) ^
                 div_nr_double_basic(n, d) ^
                 div_nr_double_linear_seed(n, d) ^
                 div_nr_double_unrolled(n, d) ^
                 div_nr_batch_const_divisor(nums, 32u, d);
  return (int)(mix & 0x7fu) + (argv[0][0] == 0);
}
