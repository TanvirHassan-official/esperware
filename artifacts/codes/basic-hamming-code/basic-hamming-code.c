#include <stddef.h>
#include <stdint.h>

// Contrasts branch, matrix, LUT, branchless, SECDED, and (15,11) Hamming codes.
uint8_t hamming74_encode_shift(uint8_t nibble) {
  uint8_t d0 = (uint8_t)((nibble >> 0u) & 1u);
  uint8_t d1 = (uint8_t)((nibble >> 1u) & 1u);
  uint8_t d2 = (uint8_t)((nibble >> 2u) & 1u);
  uint8_t d3 = (uint8_t)((nibble >> 3u) & 1u);
  uint8_t p1 = (uint8_t)(d0 ^ d1 ^ d3);
  uint8_t p2 = (uint8_t)(d0 ^ d2 ^ d3);
  uint8_t p4 = (uint8_t)(d1 ^ d2 ^ d3);
  return (uint8_t)(p1 | (p2 << 1u) | (d0 << 2u) | (p4 << 3u) | (d1 << 4u) |
                   (d2 << 5u) | (d3 << 6u));
}

uint8_t hamming74_encode_matrix(uint8_t nibble) {
  static const uint8_t rows[4] = {0x07u, 0x19u, 0x2au, 0x4bu};
  uint8_t out = 0u;
  for (uint32_t i = 0; i < 4u; ++i) {
    if (((nibble >> i) & 1u) != 0u)
      out ^= rows[i];
  }
  return out;
}

uint8_t hamming74_encode_lut(uint8_t nibble) {
  static const uint8_t lut[16] = {0x00u, 0x07u, 0x19u, 0x1eu, 0x2au, 0x2du,
                                  0x33u, 0x34u, 0x4bu, 0x4cu, 0x52u, 0x55u,
                                  0x61u, 0x66u, 0x78u, 0x7fu};
  return lut[nibble & 0xfu];
}

uint8_t hamming74_syndrome(uint8_t cw) {
  uint8_t s1 = (uint8_t)(((cw >> 0u) ^ (cw >> 2u) ^ (cw >> 4u) ^ (cw >> 6u)) &
                         1u);
  uint8_t s2 = (uint8_t)(((cw >> 1u) ^ (cw >> 2u) ^ (cw >> 5u) ^ (cw >> 6u)) &
                         1u);
  uint8_t s4 = (uint8_t)(((cw >> 3u) ^ (cw >> 4u) ^ (cw >> 5u) ^ (cw >> 6u)) &
                         1u);
  return (uint8_t)(s1 | (s2 << 1u) | (s4 << 2u));
}

uint8_t hamming74_correct_branch(uint8_t cw) {
  uint8_t syn = hamming74_syndrome(cw);
  if (syn != 0u)
    cw ^= (uint8_t)(1u << (syn - 1u));
  return cw & 0x7fu;
}

uint8_t hamming74_correct_branchless(uint8_t cw) {
  uint32_t syn = hamming74_syndrome(cw);
  uint32_t active = (uint32_t)(0u - (uint32_t)(syn != 0u));
  uint32_t shift = (syn - 1u) & 7u;
  return (uint8_t)((cw ^ ((1u << shift) & active)) & 0x7fu);
}

uint8_t hamming74_decode(uint8_t cw) {
  uint8_t fixed = hamming74_correct_branchless(cw);
  uint8_t d0 = (uint8_t)((fixed >> 2u) & 1u);
  uint8_t d1 = (uint8_t)((fixed >> 4u) & 1u);
  uint8_t d2 = (uint8_t)((fixed >> 5u) & 1u);
  uint8_t d3 = (uint8_t)((fixed >> 6u) & 1u);
  return (uint8_t)(d0 | (d1 << 1u) | (d2 << 2u) | (d3 << 3u));
}

uint8_t hamming84_encode_secded(uint8_t nibble) {
  uint8_t cw = hamming74_encode_shift(nibble);
  uint8_t v = (uint8_t)(cw ^ (cw >> 4u));
  v = (uint8_t)(v ^ (v >> 2u));
  v = (uint8_t)(v ^ (v >> 1u));
  return (uint8_t)(cw | ((v & 1u) << 7u));
}

uint32_t hamming84_check_secded(uint8_t cw, uint8_t *out_fixed) {
  uint8_t syn = hamming74_syndrome(cw);
  uint8_t p = (uint8_t)(cw ^ (cw >> 4u));
  p = (uint8_t)(p ^ (p >> 2u));
  p = (uint8_t)((p ^ (p >> 1u)) & 1u);
  if (syn == 0u && p == 0u) {
    *out_fixed = cw;
    return 0u;
  }
  if (p == 1u) {
    uint8_t pos = syn == 0u ? 7u : (uint8_t)(syn - 1u);
    *out_fixed = (uint8_t)(cw ^ (1u << pos));
    return 1u;
  }
  *out_fixed = cw;
  return 2u;
}

uint16_t hamming1511_encode(uint16_t data11) {
  uint16_t cw = 0u;
  uint32_t di = 0u;
  for (uint32_t pos = 1u; pos <= 15u; ++pos) {
    if ((pos & (pos - 1u)) != 0u) {
      uint16_t bit = (uint16_t)((data11 >> di) & 1u);
      cw |= (uint16_t)(bit << (pos - 1u));
      ++di;
    }
  }
  for (uint32_t p = 1u; p <= 8u; p <<= 1u) {
    uint16_t par = 0u;
    for (uint32_t pos = 1u; pos <= 15u; ++pos) {
      if ((pos & p) != 0u)
        par ^= (uint16_t)((cw >> (pos - 1u)) & 1u);
    }
    cw |= (uint16_t)(par << (p - 1u));
  }
  return cw;
}

uint16_t hamming1511_correct(uint16_t cw) {
  uint32_t syn = 0u;
  for (uint32_t p = 1u; p <= 8u; p <<= 1u) {
    uint32_t par = 0u;
    for (uint32_t pos = 1u; pos <= 15u; ++pos) {
      if ((pos & p) != 0u)
        par ^= (uint32_t)((cw >> (pos - 1u)) & 1u);
    }
    if (par != 0u)
      syn |= p;
  }
  if (syn != 0u && syn <= 15u)
    cw ^= (uint16_t)(1u << (syn - 1u));
  return cw & 0x7fffu;
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];
  uint32_t acc = 0u;
  for (uint32_t i = 0; i < 16u; ++i) {
    uint8_t nib = (uint8_t)((seed + i) & 0xfu);
    uint8_t cw1 = hamming74_encode_shift(nib);
    uint8_t cw2 = hamming74_encode_matrix(nib);
    uint8_t cw3 = hamming74_encode_lut(nib);
    uint8_t noisy = (uint8_t)(cw1 ^ (1u << (i % 7u)));
    uint8_t s = hamming74_syndrome(noisy);
    uint8_t f1 = hamming74_correct_branch(noisy);
    uint8_t f2 = hamming74_correct_branchless(noisy);
    uint8_t d = hamming74_decode(noisy);
    uint8_t ext = hamming84_encode_secded(nib);
    uint8_t ext_fixed = 0u;
    uint32_t status = hamming84_check_secded(
        (uint8_t)(ext ^ ((i & 1u) << (i % 8u))), &ext_fixed);
    uint16_t d11 = (uint16_t)((seed * 37u + i * 131u) & 0x7ffu);
    uint16_t cw15 = hamming1511_encode(d11);
    uint16_t f15 = hamming1511_correct((uint16_t)(cw15 ^ (1u << (i % 15u))));
    acc ^= (uint32_t)(cw1 ^ cw2 ^ cw3 ^ s ^ f1 ^ f2 ^ d ^ ext_fixed);
    acc ^= status ^ (uint32_t)f15;
  }
  return (int)((acc ^ (uint32_t)(argv[0][0] == 0)) & 0x7fu);
}
