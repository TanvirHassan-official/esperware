#include <stddef.h>
#include <stdint.h>

// Contrasts loop, Kernighan, SWAR, lookup-table, and recursive popcount lowering.
uint32_t popcount_shift_loop(uint32_t x) {
  uint32_t count = 0;
  while (x != 0u) {
    count += x & 1u;
    x >>= 1;
  }
  return count;
}

uint32_t popcount_fixed_32_loop(uint32_t x) {
  uint32_t count = 0;
  for (unsigned i = 0; i < 32u; ++i)
    count += (x >> i) & 1u;
  return count;
}

uint32_t popcount_kernighan(uint32_t x) {
  uint32_t count = 0;
  while (x != 0u) {
    x &= x - 1u;
    ++count;
  }
  return count;
}

uint32_t popcount_swar_32(uint32_t x) {
  x -= (x >> 1) & 0x55555555u;
  x = (x & 0x33333333u) + ((x >> 2) & 0x33333333u);
  x = (x + (x >> 4)) & 0x0f0f0f0fu;
  return (x * 0x01010101u) >> 24;
}

uint32_t popcount_swar_64(uint64_t x) {
  x -= (x >> 1) & 0x5555555555555555ULL;
  x = (x & 0x3333333333333333ULL) + ((x >> 2) & 0x3333333333333333ULL);
  x = (x + (x >> 4)) & 0x0f0f0f0f0f0f0f0fULL;
  return (uint32_t)((x * 0x0101010101010101ULL) >> 56);
}

uint32_t popcount_nibble_lut(uint32_t x) {
  static const uint8_t lut[16] = {0, 1, 1, 2, 1, 2, 2, 3,
                                  1, 2, 2, 3, 2, 3, 3, 4};
  uint32_t count = 0;
  for (unsigned i = 0; i < 8u; ++i) {
    count += lut[x & 0x0fu];
    x >>= 4;
  }
  return count;
}

uint32_t popcount_packed_nibble_lut(uint32_t x) {
  const uint64_t packed = 0x4332322132212110ULL;
  uint32_t count = 0;
  for (unsigned i = 0; i < 8u; ++i) {
    count += (uint32_t)((packed >> ((x & 0x0fu) * 4u)) & 0x0fu);
    x >>= 4;
  }
  return count;
}

uint32_t popcount_byte_lut(uint32_t x) {
  static const uint8_t lut[256] = {
      0, 1, 1, 2, 1, 2, 2, 3, 1, 2, 2, 3, 2, 3, 3, 4, 1, 2, 2, 3, 2, 3, 3, 4,
      2, 3, 3, 4, 3, 4, 4, 5, 1, 2, 2, 3, 2, 3, 3, 4, 2, 3, 3, 4, 3, 4, 4, 5,
      2, 3, 3, 4, 3, 4, 4, 5, 3, 4, 4, 5, 4, 5, 5, 6, 1, 2, 2, 3, 2, 3, 3, 4,
      2, 3, 3, 4, 3, 4, 4, 5, 2, 3, 3, 4, 3, 4, 4, 5, 3, 4, 4, 5, 4, 5, 5, 6,
      2, 3, 3, 4, 3, 4, 4, 5, 3, 4, 4, 5, 4, 5, 5, 6, 3, 4, 4, 5, 4, 5, 5, 6,
      4, 5, 5, 6, 5, 6, 6, 7, 1, 2, 2, 3, 2, 3, 3, 4, 2, 3, 3, 4, 3, 4, 4, 5,
      2, 3, 3, 4, 3, 4, 4, 5, 3, 4, 4, 5, 4, 5, 5, 6, 2, 3, 3, 4, 3, 4, 4, 5,
      3, 4, 4, 5, 4, 5, 5, 6, 3, 4, 4, 5, 4, 5, 5, 6, 4, 5, 5, 6, 5, 6, 6, 7,
      2, 3, 3, 4, 3, 4, 4, 5, 3, 4, 4, 5, 4, 5, 5, 6, 3, 4, 4, 5, 4, 5, 5, 6,
      4, 5, 5, 6, 5, 6, 6, 7, 3, 4, 4, 5, 4, 5, 5, 6, 4, 5, 5, 6, 5, 6, 6, 7,
      4, 5, 5, 6, 5, 6, 6, 7, 5, 6, 6, 7, 6, 7, 7, 8};
  return (uint32_t)lut[x & 0xffu] + (uint32_t)lut[(x >> 8) & 0xffu] +
         (uint32_t)lut[(x >> 16) & 0xffu] + (uint32_t)lut[(x >> 24) & 0xffu];
}

uint32_t popcount_mod_63_group(uint32_t x) {
  // 3-bit octal groups fold mod 63 since 2^6 == 1 (mod 63).
  uint32_t octal = x - ((x >> 1) & 013333333333u) - ((x >> 2) & 01111111111u);
  return ((octal + (octal >> 3)) & 030707070707u) % 63u;
}

uint32_t popcount_unrolled_4x(uint32_t x) {
  uint32_t count = 0;
  for (unsigned i = 0; i < 8u; ++i) {
    count += (x & 1u) + ((x >> 1) & 1u) + ((x >> 2) & 1u) + ((x >> 3) & 1u);
    x >>= 4;
  }
  return count;
}

uint32_t popcount_recursive_split(uint32_t x, unsigned bits) {
  if (bits <= 1u)
    return x & 1u;
  unsigned half = bits / 2u;
  uint32_t mask = (1u << half) - 1u;
  return popcount_recursive_split(x & mask, half) +
         popcount_recursive_split(x >> half, bits - half);
}

uint32_t popcount_hamming_distance(uint32_t a, uint32_t b) {
  uint32_t diff = a ^ b;
  uint32_t count = 0;
  while (diff != 0u) {
    diff &= diff - 1u;
    ++count;
  }
  return count;
}

uint32_t popcount_array_sum(const uint32_t *values, size_t count) {
  uint32_t total = 0;
  for (size_t i = 0; i < count; ++i)
    total += popcount_swar_32(values[i]);
  return total;
}

int main(int argc, char **argv) {
  uint32_t x = (uint32_t)argc * 0x45d9f3bu + (unsigned char)argv[0][0];
  uint32_t y = x ^ 0xa5a55a5au;
  uint64_t z = ((uint64_t)x << 32) | y;
  uint32_t values[32];
  for (size_t i = 0; i < 32u; ++i)
    values[i] = x ^ (uint32_t)(i * 0x01010101u);

  uint32_t acc = popcount_shift_loop(x) + popcount_fixed_32_loop(x) +
                 popcount_kernighan(y) + popcount_swar_32(x) +
                 popcount_swar_64(z) + popcount_nibble_lut(y) +
                 popcount_packed_nibble_lut(x) + popcount_byte_lut(y) +
                 popcount_mod_63_group(x) + popcount_unrolled_4x(y) +
                 popcount_recursive_split(x, 32u) +
                 popcount_hamming_distance(x, y) +
                 popcount_array_sum(values, 32u);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
