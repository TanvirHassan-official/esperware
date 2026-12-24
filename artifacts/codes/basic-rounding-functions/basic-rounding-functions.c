#include <stddef.h>
#include <stdint.h>
#include <string.h>

// Variants contrast IEEE-754 bitmask rounding modes and branchless fixed-point forms.
static double bits_to_f64(uint64_t b) {
  double d = 0.0;
  memcpy(&d, &b, sizeof(d));
  return d;
}

static uint64_t f64_to_bits(double d) {
  uint64_t b = 0u;
  memcpy(&b, &d, sizeof(b));
  return b;
}

double round_trunc_f64_bits(double x) {
  uint64_t b = f64_to_bits(x);
  int64_t exp = (int64_t)((b >> 52u) & 0x7ffu) - 1023;
  if (exp < 0)
    return bits_to_f64(b & 0x8000000000000000ull);
  if (exp >= 52)
    return x;
  uint64_t frac_mask = (1ull << (unsigned)(52 - exp)) - 1ull;
  return bits_to_f64(b & ~frac_mask);
}

double round_floor_f64_bits(double x) {
  double t = round_trunc_f64_bits(x);
  return (x < t) ? (t - 1.0) : t;
}

double round_ceil_f64_bits(double x) {
  double t = round_trunc_f64_bits(x);
  return (x > t) ? (t + 1.0) : t;
}

double round_nearest_even_f64(double x) {
  uint64_t b = f64_to_bits(x);
  int64_t exp = (int64_t)((b >> 52u) & 0x7ffu) - 1023;
  if (exp >= 52)
    return x;
  if (exp < -1)
    return bits_to_f64(b & 0x8000000000000000ull);
  if (exp == -1) {
    uint64_t mant = b & 0x000fffffffffffffull;
    return mant == 0u ? bits_to_f64(b & 0x8000000000000000ull)
                      : bits_to_f64((b & 0x8000000000000000ull) | 0x3ff0000000000000ull);
  }
  uint64_t lsb = 1ull << (unsigned)(52 - exp);
  uint64_t half = lsb >> 1u;
  uint64_t frac_mask = lsb - 1ull;
  uint64_t frac = b & frac_mask;
  uint64_t base = b & ~frac_mask;
  if (frac > half || (frac == half && (base & lsb) != 0u))
    base += lsb;
  return bits_to_f64(base);
}

double round_nearest_away_f64(double x) {
  double t = round_trunc_f64_bits(x);
  double frac = x >= 0.0 ? (x - t) : (t - x);
  if (frac >= 0.5)
    return x >= 0.0 ? (t + 1.0) : (t - 1.0);
  return t;
}

double round_nearest_up_f64(double x) {
  return round_floor_f64_bits(x + 0.5);
}

double round_ties_to_odd_f64(double x) {
  uint64_t b = f64_to_bits(x);
  int64_t exp = (int64_t)((b >> 52u) & 0x7ffu) - 1023;
  if (exp >= 52)
    return x;
  if (exp < -1)
    return bits_to_f64(b & 0x8000000000000000ull);
  if (exp == -1)
    return bits_to_f64((b & 0x8000000000000000ull) | 0x3ff0000000000000ull);
  uint64_t lsb = 1ull << (unsigned)(52 - exp);
  uint64_t half = lsb >> 1u;
  uint64_t frac_mask = lsb - 1ull;
  uint64_t frac = b & frac_mask;
  uint64_t base = b & ~frac_mask;
  if (frac > half || (frac == half && (base & lsb) == 0u))
    base += lsb;
  return bits_to_f64(base);
}

int32_t round_stochastic_q16(int32_t q16, uint32_t seed) {
  uint32_t u = (uint32_t)q16;
  uint32_t frac = u & 0xffffu;
  uint32_t h = (seed * 2654435761u) & 0xffffu;
  int32_t base = (int32_t)(u >> 16u);
  if ((u >> 31u) != 0u)
    base = (int32_t)(u >> 16u) - 65536;
  return base + (frac > h ? 1 : 0);
}

int32_t round_floor_q16_branchless(int32_t q16) {
  uint32_t u = (uint32_t)q16;
  uint32_t sign = 0u - (u >> 31u);
  return (int32_t)((u >> 16u) | (sign & 0xffff0000u));
}

int32_t round_ceil_q16_branchless(int32_t q16) {
  uint32_t u = (uint32_t)q16 + 0x0000ffffu;
  uint32_t sign = 0u - (u >> 31u);
  return (int32_t)((u >> 16u) | (sign & 0xffff0000u));
}

int32_t round_div_nearest_i32(int32_t num, int32_t den) {
  if (den == 0)
    return 0;
  uint32_t neg = (uint32_t)((num < 0) != (den < 0));
  uint32_t un = num < 0 ? 0u - (uint32_t)num : (uint32_t)num;
  uint32_t ud = den < 0 ? 0u - (uint32_t)den : (uint32_t)den;
  uint32_t q = (un + (ud >> 1u)) / ud;
  return neg ? (int32_t)(0u - q) : (int32_t)q;
}

uint32_t round_to_multiple_u32(uint32_t value, uint32_t multiple) {
  if (multiple == 0u)
    return value;
  uint32_t rem = value % multiple;
  uint32_t half = multiple >> 1u;
  return rem >= half ? (value + (multiple - rem)) : (value - rem);
}

int main(int argc, char **argv) {
  uint32_t base = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  double x = ((double)(int32_t)(base * 73u - 1000u)) / 8.0 + 0.5;
  double y = -((double)(int32_t)(base * 37u)) / 4.0 + 0.25;
  int32_t q16 = (int32_t)((base * 1337u) ^ 0xfff00000u);
  uint64_t fmix = f64_to_bits(round_trunc_f64_bits(x)) ^
                  f64_to_bits(round_floor_f64_bits(y)) ^
                  f64_to_bits(round_ceil_f64_bits(y)) ^
                  f64_to_bits(round_nearest_even_f64(x)) ^
                  f64_to_bits(round_nearest_away_f64(x)) ^
                  f64_to_bits(round_nearest_up_f64(y)) ^
                  f64_to_bits(round_ties_to_odd_f64(x));
  uint32_t imix = (uint32_t)round_stochastic_q16(q16, base) ^
                  (uint32_t)round_floor_q16_branchless(q16) ^
                  (uint32_t)round_ceil_q16_branchless(q16) ^
                  (uint32_t)round_div_nearest_i32((int32_t)base * 19 - 50, 7) ^
                  round_to_multiple_u32(base * 41u, 16u);
  uint32_t mix = (uint32_t)(fmix ^ (fmix >> 32u)) ^ imix;
  return (int)(mix & 0x7fu) + (argv[0][0] == 0);
}
