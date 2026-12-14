#include <stdint.h>

// Q16.16 fixed point stored in uint32_t; all wraparound is intended.

uint32_t q16_mul_widening(uint32_t a, uint32_t b) {
  uint64_t wide = (uint64_t)a * (uint64_t)b;
  return (uint32_t)(wide >> 16);
}

uint32_t q16_mul_rounded(uint32_t a, uint32_t b) {
  uint64_t wide = (uint64_t)a * (uint64_t)b;
  return (uint32_t)((wide + 0x8000u) >> 16);
}

uint32_t q16_div_widening(uint32_t a, uint32_t b) {
  uint64_t wide = (uint64_t)a << 16;
  return (uint32_t)(wide / (uint64_t)(b | 1u));
}

uint32_t q16_mul_split_halves(uint32_t a, uint32_t b) {
  uint32_t a_hi = a >> 16;
  uint32_t a_lo = a & 0xffffu;
  uint32_t b_hi = b >> 16;
  uint32_t b_lo = b & 0xffffu;
  uint32_t high = (a_hi * b_hi) << 16;
  uint32_t mid = a_hi * b_lo + a_lo * b_hi;
  uint32_t low = (a_lo * b_lo) >> 16;
  return high + mid + low;
}

uint32_t q16_mul_const_three_quarters(uint32_t a) {
  return (a >> 1) + (a >> 2);
}

uint32_t q16_from_int(uint32_t value) { return value << 16; }

uint32_t q16_to_int_rounded(uint32_t value) { return (value + 0x8000u) >> 16; }

int main(int argc, char **argv) {
  uint32_t a = (uint32_t)argc;
  uint32_t seed = (uint32_t)(unsigned char)argv[0][0];
  uint32_t values[16];
  for (uint32_t i = 0; i < 16; ++i)
    values[i] = q16_from_int(i + a) + ((seed + i * 977u) & 0xffffu);

  uint32_t acc = 0;
  for (uint32_t i = 0; i < 15; ++i) {
    uint32_t x = values[i];
    uint32_t y = values[i + 1];
    acc += q16_mul_widening(x, y);
    acc ^= q16_mul_rounded(x, y);
    acc += q16_div_widening(x, y);
    acc ^= q16_mul_split_halves(x & 0x00ffffffu, y & 0x00ffffffu);
    acc += q16_mul_const_three_quarters(x);
    acc += q16_to_int_rounded(x);
  }
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}