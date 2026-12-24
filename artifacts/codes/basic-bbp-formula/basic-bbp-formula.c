#include <stddef.h>
#include <stdint.h>
#include <string.h>

// Variants contrast mod-pow lowering, BBP vs Bellard, fused loops, and ln(2).
static double bbp_frac_f64(double x) {
  uint64_t b = 0u;
  memcpy(&b, &x, sizeof(b));
  int64_t exp = (int64_t)((b >> 52u) & 0x7ffu) - 1023;
  double t = x;
  if (exp < 0) {
    t = 0.0;
  } else if (exp < 52) {
    uint64_t mask = (1ull << (unsigned)(52 - exp)) - 1ull;
    uint64_t tb = b & ~mask;
    memcpy(&t, &tb, sizeof(t));
  }
  double f = x - t;
  if (f < 0.0)
    f += 1.0;
  return f;
}

uint32_t bbp_mod_pow16_branch(uint32_t exp, uint32_t mod) {
  if (mod == 1u)
    return 0u;
  uint64_t res = 1u;
  uint64_t base = 16u % (uint64_t)mod;
  while (exp != 0u) {
    if ((exp & 1u) != 0u)
      res = (res * base) % (uint64_t)mod;
    base = (base * base) % (uint64_t)mod;
    exp >>= 1u;
  }
  return (uint32_t)res;
}

uint32_t bbp_mod_pow16_branchless(uint32_t exp, uint32_t mod) {
  if (mod == 1u)
    return 0u;
  uint64_t res = 1u;
  uint64_t base = 16u % (uint64_t)mod;
  for (unsigned i = 0u; i < 32u; ++i) {
    uint64_t prod = (res * base) % (uint64_t)mod;
    uint64_t mask = 0u - (uint64_t)((exp >> i) & 1u);
    res = (prod & mask) | (res & ~mask);
    base = (base * base) % (uint64_t)mod;
  }
  return (uint32_t)res;
}

uint32_t bbp_mod_pow16_msb_first(uint32_t exp, uint32_t mod) {
  if (mod == 1u)
    return 0u;
  uint64_t res = 1u;
  for (int i = 31; i >= 0; --i) {
    res = (res * res) % (uint64_t)mod;
    if (((exp >> (unsigned)i) & 1u) != 0u)
      res = (res * 16u) % (uint64_t)mod;
  }
  return (uint32_t)res;
}

double bbp_series_term_f64(uint32_t d, uint32_t j) {
  double s = 0.0;
  for (uint32_t k = 0u; k <= d; ++k) {
    uint32_t m = 8u * k + j;
    uint32_t p = bbp_mod_pow16_branch(d - k, m);
    s = bbp_frac_f64(s + (double)p / (double)m);
  }
  double t = 1.0 / 16.0;
  for (uint32_t k = d + 1u; k <= d + 12u; ++k) {
    double term = t / (double)(8u * k + j);
    if (term < 1e-16)
      break;
    s = bbp_frac_f64(s + term);
    t /= 16.0;
  }
  return s;
}

uint32_t bbp_hex_digit_standard(uint32_t d) {
  double s1 = bbp_series_term_f64(d, 1u);
  double s4 = bbp_series_term_f64(d, 4u);
  double s5 = bbp_series_term_f64(d, 5u);
  double s6 = bbp_series_term_f64(d, 6u);
  double pid = bbp_frac_f64(4.0 * s1 - 2.0 * s4 - s5 - s6);
  return (uint32_t)(pid * 16.0) & 0xfu;
}

uint32_t bbp_hex_digit_unrolled(uint32_t d) {
  double s = 0.0;
  for (uint32_t k = 0u; k <= d; ++k) {
    uint32_t e = d - k;
    uint32_t m1 = 8u * k + 1u;
    uint32_t m4 = 8u * k + 4u;
    uint32_t m5 = 8u * k + 5u;
    uint32_t m6 = 8u * k + 6u;
    double term = 4.0 * (double)bbp_mod_pow16_msb_first(e, m1) / (double)m1 -
                  2.0 * (double)bbp_mod_pow16_msb_first(e, m4) / (double)m4 -
                  (double)bbp_mod_pow16_msb_first(e, m5) / (double)m5 -
                  (double)bbp_mod_pow16_msb_first(e, m6) / (double)m6;
    s = bbp_frac_f64(s + term);
  }
  return (uint32_t)(bbp_frac_f64(s) * 16.0) & 0xfu;
}

static uint32_t mod_pow2(uint32_t exp, uint32_t mod) {
  if (mod == 1u)
    return 0u;
  uint64_t res = 1u;
  uint64_t base = 2u % (uint64_t)mod;
  while (exp != 0u) {
    if ((exp & 1u) != 0u)
      res = (res * base) % (uint64_t)mod;
    base = (base * base) % (uint64_t)mod;
    exp >>= 1u;
  }
  return (uint32_t)res;
}

uint32_t bbp_hex_digit_bellard(uint32_t d) {
  double s = 0.0;
  uint32_t bit_pos = 4u * d;
  for (uint32_t k = 0u; k <= d; ++k) {
    uint32_t sign = (k & 1u) ? 1u : 0u;
    double acc = 0.0;
    uint32_t m0 = 4u * k + 1u;
    uint32_t m1 = 4u * k + 3u;
    uint32_t m2 = 10u * k + 1u;
    uint32_t m3 = 10u * k + 3u;
    uint32_t m4 = 10u * k + 5u;
    uint32_t m5 = 10u * k + 7u;
    uint32_t m6 = 10u * k + 9u;
    uint32_t sh = 10u * k;
    if (bit_pos >= sh) {
      uint32_t e = bit_pos - sh;
      acc -= 32.0 * (double)mod_pow2(e, m0) / (double)m0;
      acc -= 1.0 * (double)mod_pow2(e, m1) / (double)m1;
      acc += 256.0 * (double)mod_pow2(e, m2) / (double)m2;
      acc -= 64.0 * (double)mod_pow2(e, m3) / (double)m3;
      acc -= 4.0 * (double)mod_pow2(e, m4) / (double)m4;
      acc -= 4.0 * (double)mod_pow2(e, m5) / (double)m5;
      acc += 1.0 * (double)mod_pow2(e, m6) / (double)m6;
    }
    s = bbp_frac_f64(s + (sign ? -acc : acc));
  }
  return (uint32_t)(bbp_frac_f64(s / 64.0) * 16.0) & 0xfu;
}

uint32_t bbp_hex_window_pack(uint32_t start) {
  uint32_t packed = 0u;
  for (uint32_t i = 0u; i < 6u; ++i)
    packed = (packed << 4u) | bbp_hex_digit_standard(start + i);
  return packed;
}

uint32_t bbp_log2_digit_f64(uint32_t d) {
  double s = 0.0;
  for (uint32_t k = 1u; k <= d; ++k) {
    uint32_t p = mod_pow2(d - k, k);
    s = bbp_frac_f64(s + (double)p / (double)k);
  }
  double t = 0.5;
  for (uint32_t k = d + 1u; k <= d + 12u; ++k) {
    s = bbp_frac_f64(s + t / (double)k);
    t *= 0.5;
  }
  return (uint32_t)(s * 2.0) & 1u;
}

uint64_t bbp_frac_reduce_f64(double x) {
  double f = bbp_frac_f64(x);
  uint64_t b = 0u;
  memcpy(&b, &f, sizeof(b));
  return b;
}

uint32_t bbp_hex_digit_batch(uint32_t start, size_t count) {
  uint32_t acc = 0u;
  for (size_t i = 0u; i < count; ++i)
    acc = (acc * 33u) ^ bbp_hex_digit_standard(start + (uint32_t)i);
  return acc;
}

int main(int argc, char **argv) {
  uint32_t base = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  uint32_t d = base % 12u;
  uint32_t m = (base * 7u) | 3u;
  double x = (double)(base * 19u) / 7.0 - 5.25;
  uint64_t fb = bbp_frac_reduce_f64(x);
  uint32_t mix = bbp_mod_pow16_branch(d + 5u, m) ^
                 bbp_mod_pow16_branchless(d + 5u, m) ^
                 bbp_mod_pow16_msb_first(d + 5u, m) ^
                 (uint32_t)(bbp_series_term_f64(d, 1u) * 65536.0) ^
                 bbp_hex_digit_standard(d) ^
                 bbp_hex_digit_unrolled(d) ^
                 bbp_hex_digit_bellard(d) ^
                 bbp_hex_window_pack(d) ^
                 bbp_log2_digit_f64(d + 4u) ^
                 (uint32_t)(fb ^ (fb >> 32u)) ^
                 bbp_hex_digit_batch(d, 6u);
  return (int)(mix & 0x7fu) + (argv[0][0] == 0);
}
