#include <stddef.h>
#include <stdint.h>

// Contrasts ones-terminated, zeros-terminated, branchless, MSB, and LSB unary.
size_t unary_encode_ones_zero(uint32_t n, uint8_t *out, size_t bit_pos,
                              size_t cap_bits) {
  for (uint32_t i = 0; i < n && bit_pos < cap_bits; ++i) {
    out[bit_pos >> 3u] |= (uint8_t)(1u << (7u - (bit_pos & 7u)));
    ++bit_pos;
  }
  if (bit_pos < cap_bits)
    ++bit_pos;
  return bit_pos;
}

uint32_t unary_decode_ones_zero(const uint8_t *in, size_t *bit_pos,
                                size_t total_bits) {
  uint32_t count = 0u;
  while (*bit_pos < total_bits) {
    uint32_t bit = ((uint32_t)in[*bit_pos >> 3u] >> (7u - (*bit_pos & 7u))) &
                   1u;
    ++(*bit_pos);
    if (bit == 0u)
      break;
    ++count;
  }
  return count;
}

size_t unary_encode_zeros_one(uint32_t n, uint8_t *out, size_t bit_pos,
                              size_t cap_bits) {
  bit_pos += n;
  if (bit_pos < cap_bits) {
    out[bit_pos >> 3u] |= (uint8_t)(1u << (7u - (bit_pos & 7u)));
    ++bit_pos;
  }
  return bit_pos;
}

uint32_t unary_decode_zeros_one(const uint8_t *in, size_t *bit_pos,
                                size_t total_bits) {
  uint32_t count = 0u;
  while (*bit_pos < total_bits) {
    uint32_t bit = ((uint32_t)in[*bit_pos >> 3u] >> (7u - (*bit_pos & 7u))) &
                   1u;
    ++(*bit_pos);
    if (bit != 0u)
      break;
    ++count;
  }
  return count;
}

uint32_t unary_encode_word_branchless(uint32_t n) {
  uint32_t k = n > 30u ? 30u : n;
  uint32_t ones = (1u << k) - 1u;
  return ones << 1u;
}

size_t unary_bit_length_sum(const uint32_t *values, size_t len) {
  size_t total = 0u;
  for (size_t i = 0; i < len; ++i)
    total += (size_t)values[i] + 1u;
  return total;
}

size_t unary_encode_array_msb(const uint32_t *values, size_t len, uint8_t *out,
                              size_t cap_bytes) {
  for (size_t i = 0; i < cap_bytes; ++i)
    out[i] = 0u;
  size_t bit_pos = 0u;
  size_t cap_bits = cap_bytes * 8u;
  for (size_t i = 0; i < len; ++i)
    bit_pos = unary_encode_ones_zero(values[i], out, bit_pos, cap_bits);
  return bit_pos;
}

size_t unary_decode_array_msb(const uint8_t *in, size_t total_bits,
                              uint32_t *out, size_t max_vals) {
  size_t bit_pos = 0u;
  size_t count = 0u;
  while (bit_pos < total_bits && count < max_vals)
    out[count++] = unary_decode_ones_zero(in, &bit_pos, total_bits);
  return count;
}

size_t unary_encode_array_lsb(const uint32_t *values, size_t len, uint8_t *out,
                              size_t cap_bytes) {
  for (size_t i = 0; i < cap_bytes; ++i)
    out[i] = 0u;
  size_t bit_pos = 0u;
  size_t cap_bits = cap_bytes * 8u;
  for (size_t i = 0; i < len; ++i) {
    for (uint32_t k = 0; k < values[i] && bit_pos < cap_bits; ++k) {
      out[bit_pos >> 3u] |= (uint8_t)(1u << (bit_pos & 7u));
      ++bit_pos;
    }
    if (bit_pos < cap_bits)
      ++bit_pos;
  }
  return bit_pos;
}

size_t unary_decode_array_lsb(const uint8_t *in, size_t total_bits,
                              uint32_t *out, size_t max_vals) {
  size_t bit_pos = 0u;
  size_t count = 0u;
  while (bit_pos < total_bits && count < max_vals) {
    uint32_t run = 0u;
    while (bit_pos < total_bits) {
      uint32_t bit = ((uint32_t)in[bit_pos >> 3u] >> (bit_pos & 7u)) & 1u;
      ++bit_pos;
      if (bit == 0u)
        break;
      ++run;
    }
    out[count++] = run;
  }
  return count;
}

int main(int argc, char **argv) {
  uint32_t vals[32];
  uint32_t dec[32];
  uint8_t buf[64];
  uint8_t zbuf[64];
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 32u; ++i)
    vals[i] = (seed + (uint32_t)i * 3u) & 7u;
  for (size_t i = 0; i < 64u; ++i)
    zbuf[i] = 0u;
  size_t zbits = 0u;
  for (size_t i = 0; i < 32u; ++i)
    zbits = unary_encode_zeros_one(vals[i], zbuf, zbits, 512u);
  size_t zpos = 0u;
  uint32_t zsum = 0u;
  for (size_t i = 0; i < 32u; ++i)
    zsum += unary_decode_zeros_one(zbuf, &zpos, zbits);
  size_t mbits = unary_encode_array_msb(vals, 32u, buf, 64u);
  size_t mcnt = unary_decode_array_msb(buf, mbits, dec, 32u);
  uint32_t acc = zsum ^ (uint32_t)mcnt ^ dec[15];
  size_t lbits = unary_encode_array_lsb(vals, 32u, buf, 64u);
  size_t lcnt = unary_decode_array_lsb(buf, lbits, dec, 32u);
  acc ^= (uint32_t)lcnt ^ dec[23];
  acc ^= (uint32_t)unary_bit_length_sum(vals, 32u);
  acc ^= unary_encode_word_branchless(vals[3]);
  return (int)((acc ^ (uint32_t)(argv[0][0] == 0)) & 0x7fu);
}
