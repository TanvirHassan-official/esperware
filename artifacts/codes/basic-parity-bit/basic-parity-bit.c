#include <stddef.h>
#include <stdint.h>

// Contrasts loop, bit-hack, XOR-fold, lookup, and 2D parity calculations.
uint32_t parity_loop_shift(uint32_t value) {
  uint32_t p = 0u;
  while (value != 0u) {
    p ^= value & 1u;
    value >>= 1u;
  }
  return p;
}

uint32_t parity_brian_kernighan(uint32_t value) {
  uint32_t p = 0u;
  while (value != 0u) {
    p ^= 1u;
    value &= value - 1u;
  }
  return p;
}

uint32_t parity_xor_fold_32(uint32_t value) {
  value ^= value >> 16u;
  value ^= value >> 8u;
  value ^= value >> 4u;
  value ^= value >> 2u;
  value ^= value >> 1u;
  return value & 1u;
}

uint32_t parity_xor_fold_64(uint64_t value) {
  value ^= value >> 32u;
  value ^= value >> 16u;
  value ^= value >> 8u;
  value ^= value >> 4u;
  value ^= value >> 2u;
  value ^= value >> 1u;
  return (uint32_t)(value & 1u);
}

uint32_t parity_lookup_nibble(uint32_t value) {
  value ^= value >> 16u;
  value ^= value >> 8u;
  value ^= value >> 4u;
  return (0x6996u >> (value & 0xfu)) & 1u;
}

uint32_t parity_lookup_byte(uint32_t value) {
  static const uint8_t lut[256] = {
      0, 1, 1, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0, 1, 1, 0, 1, 0, 0, 1, 0, 1, 1, 0,
      0, 1, 1, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1, 0, 0, 1,
      0, 1, 1, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0, 1, 1, 0, 1, 0, 0, 1, 0, 1, 1, 0,
      0, 1, 1, 0, 1, 0, 0, 1, 0, 1, 1, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0, 1, 1, 0,
      0, 1, 1, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0, 1, 1, 0, 1, 0, 0, 1, 0, 1, 1, 0,
      0, 1, 1, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1, 0, 0, 1,
      0, 1, 1, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1, 0, 0, 1,
      1, 0, 0, 1, 0, 1, 1, 0, 1, 0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1, 0, 0, 1,
      0, 1, 1, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0, 1, 1, 0, 1, 0, 0, 1, 0, 1, 1, 0,
      0, 1, 1, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1, 0, 0, 1,
      0, 1, 1, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0, 1, 1, 0};
  uint32_t folded = value ^ (value >> 16u);
  folded ^= folded >> 8u;
  return lut[folded & 0xffu];
}

uint32_t parity_mul_trick_32(uint32_t value) {
  value ^= value >> 1u;
  value ^= value >> 2u;
  value = (value & 0x11111111u) * 0x11111111u;
  return (value >> 28u) & 1u;
}

uint8_t parity_byte_even_encode(uint8_t data7) {
  uint32_t v = (uint32_t)(data7 & 0x7fu);
  uint32_t p = parity_lookup_nibble(v);
  return (uint8_t)((v << 1u) | p);
}

uint8_t parity_byte_odd_encode(uint8_t data7) {
  uint32_t v = (uint32_t)(data7 & 0x7fu);
  uint32_t p = parity_lookup_nibble(v) ^ 1u;
  return (uint8_t)((v << 1u) | p);
}

uint32_t parity_stream_even(const uint8_t *data, size_t len) {
  uint8_t acc = 0u;
  for (size_t i = 0; i < len; ++i)
    acc ^= data[i];
  return parity_lookup_nibble((uint32_t)acc);
}

uint32_t parity_2d_check(const uint8_t *grid, size_t rows, size_t cols) {
  uint32_t row_bad = 0u;
  uint32_t col_bad = 0u;
  for (size_t r = 0; r < rows; ++r) {
    uint32_t rp = 0u;
    for (size_t c = 0; c < cols; ++c)
      rp ^= grid[r * cols + c] & 1u;
    row_bad |= rp << (r & 15u);
  }
  for (size_t c = 0; c < cols; ++c) {
    uint32_t cp = 0u;
    for (size_t r = 0; r < rows; ++r)
      cp ^= grid[r * cols + c] & 1u;
    col_bad |= cp << (c & 15u);
  }
  return row_bad ^ (col_bad << 16u);
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0] * 17u;
  uint64_t wide = ((uint64_t)seed << 32u) ^ (uint64_t)(seed * 2654435761u);
  uint8_t buf[64];
  for (size_t i = 0; i < 64u; ++i)
    buf[i] = (uint8_t)((seed + (uint32_t)i * 13u) & 0xffu);
  uint32_t acc = 0u;
  acc ^= parity_loop_shift(seed);
  acc ^= parity_brian_kernighan(seed + 1u) << 1u;
  acc ^= parity_xor_fold_32(seed + 2u) << 2u;
  acc ^= parity_xor_fold_64(wide) << 3u;
  acc ^= parity_lookup_nibble(seed + 3u) << 4u;
  acc ^= parity_lookup_byte(seed + 4u) << 5u;
  acc ^= parity_mul_trick_32(seed + 5u) << 6u;
  acc ^= parity_byte_even_encode((uint8_t)seed);
  acc ^= parity_byte_odd_encode((uint8_t)(seed + 7u));
  acc ^= parity_stream_even(buf, 64u);
  acc ^= parity_2d_check(buf, 8u, 8u);
  return (int)((acc ^ (uint32_t)(argv[0][0] == 0)) & 0x7fu);
}
