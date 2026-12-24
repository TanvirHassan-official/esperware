#include <stddef.h>
#include <stdint.h>

// Contrasts XOR, additive, word-packed, unrolled, and 2D LRC lowering.
uint8_t lrc_xor_index(const uint8_t *data, size_t len) {
  uint8_t lrc = 0u;
  for (size_t i = 0; i < len; ++i)
    lrc ^= data[i];
  return lrc;
}

uint8_t lrc_xor_ptr_walk(const uint8_t *data, size_t len) {
  uint8_t lrc = 0u;
  const uint8_t *end = data + len;
  for (const uint8_t *p = data; p != end; ++p)
    lrc ^= *p;
  return lrc;
}

uint8_t lrc_xor_unrolled4(const uint8_t *data, size_t len) {
  uint8_t a0 = 0u, a1 = 0u, a2 = 0u, a3 = 0u;
  size_t i = 0;
  for (; i + 4u <= len; i += 4u) {
    a0 ^= data[i];
    a1 ^= data[i + 1u];
    a2 ^= data[i + 2u];
    a3 ^= data[i + 3u];
  }
  uint8_t lrc = (uint8_t)(a0 ^ a1 ^ a2 ^ a3);
  for (; i < len; ++i)
    lrc ^= data[i];
  return lrc;
}

uint8_t lrc_xor_word32(const uint8_t *data, size_t len) {
  uint32_t acc = 0u;
  size_t i = 0;
  for (; i + 4u <= len; i += 4u) {
    uint32_t w = (uint32_t)data[i] | ((uint32_t)data[i + 1u] << 8u) |
                 ((uint32_t)data[i + 2u] << 16u) |
                 ((uint32_t)data[i + 3u] << 24u);
    acc ^= w;
  }
  uint8_t lrc = (uint8_t)((acc) ^ (acc >> 8u) ^ (acc >> 16u) ^ (acc >> 24u));
  for (; i < len; ++i)
    lrc ^= data[i];
  return lrc;
}

uint8_t lrc_twos_comp_index(const uint8_t *data, size_t len) {
  uint32_t sum = 0u;
  for (size_t i = 0; i < len; ++i)
    sum += data[i];
  return (uint8_t)((0u - sum) & 0xffu);
}

uint8_t lrc_twos_comp_unrolled4(const uint8_t *data, size_t len) {
  uint32_t s0 = 0u, s1 = 0u, s2 = 0u, s3 = 0u;
  size_t i = 0;
  for (; i + 4u <= len; i += 4u) {
    s0 += data[i];
    s1 += data[i + 1u];
    s2 += data[i + 2u];
    s3 += data[i + 3u];
  }
  uint32_t sum = s0 + s1 + s2 + s3;
  for (; i < len; ++i)
    sum += data[i];
  return (uint8_t)((0u - sum) & 0xffu);
}

uint8_t lrc_ones_comp(const uint8_t *data, size_t len) {
  uint32_t sum = 0u;
  for (size_t i = 0; i < len; ++i)
    sum += data[i];
  return (uint8_t)((~sum) & 0xffu);
}

uint32_t lrc_verify_xor(const uint8_t *frame, size_t len) {
  return (uint32_t)(lrc_xor_index(frame, len) == 0u);
}

uint32_t lrc_verify_twos_comp(const uint8_t *frame, size_t len) {
  uint32_t sum = 0u;
  for (size_t i = 0; i < len; ++i)
    sum += frame[i];
  return (uint32_t)((sum & 0xffu) == 0u);
}

void lrc_2d_row_xor(const uint8_t *grid, size_t rows, size_t cols,
                    uint8_t *out) {
  for (size_t r = 0; r < rows; ++r) {
    uint8_t acc = 0u;
    for (size_t c = 0; c < cols; ++c)
      acc ^= grid[r * cols + c];
    out[r] = acc;
  }
}

void lrc_2d_col_xor(const uint8_t *grid, size_t rows, size_t cols,
                    uint8_t *out) {
  for (size_t c = 0; c < cols; ++c)
    out[c] = 0u;
  for (size_t r = 0; r < rows; ++r) {
    for (size_t c = 0; c < cols; ++c)
      out[c] ^= grid[r * cols + c];
  }
}

int main(int argc, char **argv) {
  uint8_t data[65];
  uint8_t rows_out[8];
  uint8_t cols_out[8];
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 64u; ++i)
    data[i] = (uint8_t)((seed + (uint32_t)i * 29u) & 0xffu);
  uint8_t x1 = lrc_xor_index(data, 64u);
  uint8_t x2 = lrc_xor_ptr_walk(data, 64u);
  uint8_t x3 = lrc_xor_unrolled4(data, 64u);
  uint8_t x4 = lrc_xor_word32(data, 64u);
  uint8_t t1 = lrc_twos_comp_index(data, 64u);
  uint8_t t2 = lrc_twos_comp_unrolled4(data, 64u);
  uint8_t o1 = lrc_ones_comp(data, 64u);
  data[64] = x1;
  uint32_t vx = lrc_verify_xor(data, 65u);
  data[64] = t1;
  uint32_t vt = lrc_verify_twos_comp(data, 65u);
  lrc_2d_row_xor(data, 8u, 8u, rows_out);
  lrc_2d_col_xor(data, 8u, 8u, cols_out);
  uint32_t acc = (uint32_t)(x1 ^ x2 ^ x3 ^ x4 ^ t1 ^ t2 ^ o1) ^ vx ^ vt;
  for (size_t i = 0; i < 8u; ++i)
    acc ^= (uint32_t)(rows_out[i] ^ cols_out[i]);
  return (int)((acc ^ (uint32_t)(argv[0][0] == 0)) & 0x7fu);
}
