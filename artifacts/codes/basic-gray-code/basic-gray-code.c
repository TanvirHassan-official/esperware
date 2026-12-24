#include <stddef.h>
#include <stdint.h>

// Gray code variants contrasting loop vs log-depth decode, incremental generation, and ternary.
uint32_t gray_encode_u32(uint32_t n) {
  return n ^ (n >> 1u);
}

uint32_t gray_decode_loop_u32(uint32_t g) {
  uint32_t n = g;
  for (uint32_t mask = g >> 1u; mask != 0u; mask >>= 1u)
    n ^= mask;
  return n;
}

uint32_t gray_decode_log_u32(uint32_t g) {
  g ^= g >> 16u;
  g ^= g >> 8u;
  g ^= g >> 4u;
  g ^= g >> 2u;
  g ^= g >> 1u;
  return g;
}

uint64_t gray_decode_u64(uint64_t g) {
  g ^= g >> 32u;
  g ^= g >> 16u;
  g ^= g >> 8u;
  g ^= g >> 4u;
  g ^= g >> 2u;
  g ^= g >> 1u;
  return g;
}

static uint32_t ctz_u32(uint32_t x) {
  uint32_t count = 0;
  if (x == 0u)
    return 32u;
  while ((x & 1u) == 0u) {
    x >>= 1u;
    ++count;
  }
  return count;
}

uint32_t gray_next_bit(uint32_t index) {
  return ctz_u32(index + 1u);
}

uint32_t gray_encode_range_xor(uint32_t count) {
  uint32_t acc = 0;
  uint32_t prev = 0;
  for (uint32_t i = 0; i < count; ++i) {
    uint32_t g = i ^ (i >> 1u);
    acc += g ^ prev;
    prev = g;
  }
  return acc;
}

uint32_t gray_encode_incremental(uint32_t bits) {
  if (bits > 10u)
    return 0u;
  uint32_t limit = 1u << bits;
  uint32_t g = 0u;
  uint32_t acc = 0u;
  for (uint32_t i = 1u; i < limit; ++i) {
    g ^= 1u << ctz_u32(i);
    acc = acc * 31u + g;
  }
  return acc;
}

uint32_t gray_encode_lut4(uint32_t value) {
  const uint8_t lut[16] = {
      0, 1, 3, 2, 6, 7, 5, 4, 12, 13, 15, 14, 10, 11, 9, 8};
  uint32_t out = 0u;
  uint32_t prev_msb = 0u;
  for (uint32_t shift = 28u;; shift -= 4u) {
    uint32_t nib = (value >> shift) & 0xfu;
    uint32_t enc = (uint32_t)lut[nib] ^ (prev_msb ? 8u : 0u);
    out |= enc << shift;
    prev_msb = (value >> shift) & 1u;
    if (shift == 0u)
      break;
  }
  return out;
}

uint32_t gray_is_adjacent(uint32_t a, uint32_t b) {
  uint32_t diff = a ^ b;
  return (uint32_t)(diff != 0u && (diff & (diff - 1u)) == 0u);
}

uint32_t gray_reflective_build(uint32_t bits) {
  uint32_t seq[64] = {0};
  if (bits > 6u)
    return 0u;
  size_t len = 1;
  for (uint32_t b = 0; b < bits; ++b) {
    uint32_t msb = 1u << b;
    for (size_t i = 0; i < len; ++i)
      seq[len + i] = seq[len - 1 - i] | msb;
    len <<= 1u;
  }
  uint32_t acc = 0;
  for (size_t i = 0; i < len; ++i)
    acc = acc * 17u + seq[i];
  return acc;
}

uint32_t gray_decode_msb_scan(uint32_t g) {
  uint32_t out = 0u;
  uint32_t bit = 0u;
  for (uint32_t i = 31u;; --i) {
    bit ^= (g >> i) & 1u;
    out |= bit << i;
    if (i == 0u)
      break;
  }
  return out;
}

static uint32_t parity_u32(uint32_t x) {
  x ^= x >> 16u;
  x ^= x >> 8u;
  x ^= x >> 4u;
  x ^= x >> 2u;
  x ^= x >> 1u;
  return x & 1u;
}

uint32_t gray_next_parity_step(uint32_t g, uint32_t steps) {
  for (uint32_t i = 0; i < steps; ++i) {
    if (parity_u32(g) == 0u) {
      g ^= 1u;
    } else {
      uint32_t lsb = g & (0u - g);
      g ^= lsb << 1u;
    }
  }
  return g;
}

uint32_t gray_ternary_encode(uint32_t n) {
  uint32_t d[6] = {0};
  uint32_t g[6] = {0};
  for (size_t i = 0; i < 6; ++i) {
    d[i] = n % 3u;
    n /= 3u;
  }
  uint32_t shift = 0u;
  for (size_t i = 6; i > 0; --i) {
    size_t idx = i - 1;
    g[idx] = (d[idx] + shift) % 3u;
    shift = (shift + 3u - g[idx]) % 3u;
  }
  uint32_t out = 0u;
  for (size_t i = 6; i > 0; --i)
    out = out * 3u + g[i - 1];
  return out;
}

int main(int argc, char **argv) {
  uint32_t x = (uint32_t)(unsigned)argc * 2654435761u + 0x12345u;
  uint32_t bits = 4u + ((uint32_t)(unsigned)argc & 1u);
  uint32_t g = gray_encode_u32(x);
  uint32_t acc = 0;
  acc ^= g;
  acc += gray_decode_loop_u32(g);
  acc ^= gray_decode_log_u32(g);
  acc += (uint32_t)(gray_decode_u64(((uint64_t)x << 17u) ^ x) & 0xffffffffu);
  acc ^= gray_next_bit((uint32_t)(unsigned)argc * 3u);
  acc += gray_encode_range_xor(32u + ((uint32_t)(unsigned)argc & 15u));
  acc ^= gray_encode_incremental(bits + 2u);
  acc += gray_encode_lut4(x);
  acc ^= gray_is_adjacent(g, gray_encode_u32(x + 1u)) * 11u;
  acc += gray_reflective_build(bits);
  acc ^= gray_decode_msb_scan(g);
  acc += gray_next_parity_step(g & 0xffu, 7u + ((uint32_t)(unsigned)argc & 3u));
  acc ^= gray_ternary_encode((uint32_t)(unsigned)argc * 19u + 7u);
  return (int)((acc + (uint32_t)(unsigned char)argv[0][0]) & 0x7fu);
}
