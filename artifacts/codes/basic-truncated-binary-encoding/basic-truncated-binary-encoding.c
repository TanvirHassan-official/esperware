#include <stddef.h>
#include <stdint.h>

typedef struct {
  uint32_t k;
  uint32_t u;
} TruncParams;

// Contrasts parameter calc, branch/branchless encode, MSB, and LSB streams.
uint32_t tb_floor_log2(uint32_t n) {
  uint32_t k = 0u;
  while (n > 1u) {
    n >>= 1u;
    ++k;
  }
  return k;
}

TruncParams tb_compute_params(uint32_t alphabet) {
  TruncParams p = {0u, 0u};
  if (alphabet <= 1u)
    return p;
  p.k = tb_floor_log2(alphabet);
  p.u = (1u << (p.k + 1u)) - alphabet;
  return p;
}

uint32_t tb_code_length(uint32_t sym, TruncParams p) {
  return sym < p.u ? p.k : p.k + 1u;
}

uint32_t tb_encode_word_branch(uint32_t sym, TruncParams p, uint32_t *out_len) {
  if (sym < p.u) {
    *out_len = p.k;
    return sym;
  }
  *out_len = p.k + 1u;
  return sym + p.u;
}

uint32_t tb_encode_word_branchless(uint32_t sym, TruncParams p,
                                   uint32_t *out_len) {
  uint32_t long_code = (uint32_t)(sym >= p.u);
  *out_len = p.k + long_code;
  return sym + (p.u & (0u - long_code));
}

size_t tb_encode_stream_msb(const uint32_t *in, size_t len, uint32_t alphabet,
                            uint8_t *out, size_t cap_bytes) {
  for (size_t i = 0; i < cap_bytes; ++i)
    out[i] = 0u;
  TruncParams p = tb_compute_params(alphabet);
  size_t bit_pos = 0u;
  size_t cap_bits = cap_bytes * 8u;
  for (size_t i = 0; i < len; ++i) {
    uint32_t clen = 0u;
    uint32_t cw = tb_encode_word_branch(in[i] % alphabet, p, &clen);
    for (int b = (int)clen - 1; b >= 0 && bit_pos < cap_bits; --b) {
      if (((cw >> (uint32_t)b) & 1u) != 0u)
        out[bit_pos >> 3u] |= (uint8_t)(1u << (7u - (bit_pos & 7u)));
      ++bit_pos;
    }
  }
  return bit_pos;
}

size_t tb_decode_stream_msb(const uint8_t *in, size_t total_bits,
                            uint32_t alphabet, uint32_t *out, size_t max_len) {
  TruncParams p = tb_compute_params(alphabet);
  size_t bit_pos = 0u;
  size_t count = 0u;
  while (bit_pos + p.k <= total_bits && count < max_len) {
    uint32_t val = 0u;
    for (uint32_t i = 0; i < p.k; ++i) {
      uint32_t bit = ((uint32_t)in[bit_pos >> 3u] >> (7u - (bit_pos & 7u))) &
                     1u;
      val = (val << 1u) | bit;
      ++bit_pos;
    }
    if (val >= p.u && bit_pos < total_bits) {
      uint32_t bit = ((uint32_t)in[bit_pos >> 3u] >> (7u - (bit_pos & 7u))) &
                     1u;
      val = ((val << 1u) | bit) - p.u;
      ++bit_pos;
    }
    out[count++] = val;
  }
  return count;
}

size_t tb_encode_stream_lsb(const uint32_t *in, size_t len, uint32_t alphabet,
                            uint8_t *out, size_t cap_bytes) {
  for (size_t i = 0; i < cap_bytes; ++i)
    out[i] = 0u;
  TruncParams p = tb_compute_params(alphabet);
  size_t bit_pos = 0u;
  size_t cap_bits = cap_bytes * 8u;
  for (size_t i = 0; i < len; ++i) {
    uint32_t clen = 0u;
    uint32_t cw = tb_encode_word_branchless(in[i] % alphabet, p, &clen);
    for (int b = (int)clen - 1; b >= 0 && bit_pos < cap_bits; --b) {
      if (((cw >> (uint32_t)b) & 1u) != 0u)
        out[bit_pos >> 3u] |= (uint8_t)(1u << (bit_pos & 7u));
      ++bit_pos;
    }
  }
  return bit_pos;
}

size_t tb_decode_stream_lsb(const uint8_t *in, size_t total_bits,
                            uint32_t alphabet, uint32_t *out, size_t max_len) {
  TruncParams p = tb_compute_params(alphabet);
  size_t bit_pos = 0u;
  size_t count = 0u;
  while (bit_pos + p.k <= total_bits && count < max_len) {
    uint32_t val = 0u;
    for (uint32_t i = 0; i < p.k; ++i) {
      uint32_t bit = ((uint32_t)in[bit_pos >> 3u] >> (bit_pos & 7u)) & 1u;
      val = (val << 1u) | bit;
      ++bit_pos;
    }
    if (val >= p.u && bit_pos < total_bits) {
      uint32_t bit = ((uint32_t)in[bit_pos >> 3u] >> (bit_pos & 7u)) & 1u;
      val = ((val << 1u) | bit) - p.u;
      ++bit_pos;
    }
    out[count++] = val;
  }
  return count;
}

size_t tb_total_bits(const uint32_t *in, size_t len, uint32_t alphabet) {
  TruncParams p = tb_compute_params(alphabet);
  size_t total = 0u;
  for (size_t i = 0; i < len; ++i)
    total += tb_code_length(in[i] % alphabet, p);
  return total;
}

size_t tb_savings_vs_fixed(const uint32_t *in, size_t len, uint32_t alphabet) {
  TruncParams p = tb_compute_params(alphabet);
  size_t fixed_bits = len * ((1u << p.k) < alphabet ? p.k + 1u : p.k);
  size_t trunc_bits = tb_total_bits(in, len, alphabet);
  return fixed_bits >= trunc_bits ? fixed_bits - trunc_bits : 0u;
}

int main(int argc, char **argv) {
  uint32_t syms[48];
  uint32_t dec[48];
  uint8_t buf[64];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0] * 13u;
  uint32_t alpha = 5u + (seed & 7u);
  for (size_t i = 0; i < 48u; ++i)
    syms[i] = (seed + (uint32_t)i * 3u) % alpha;
  size_t mbits = tb_encode_stream_msb(syms, 48u, alpha, buf, 64u);
  size_t mcnt = tb_decode_stream_msb(buf, mbits, alpha, dec, 48u);
  uint32_t acc = (uint32_t)mbits ^ (uint32_t)mcnt ^ dec[17];
  size_t lbits = tb_encode_stream_lsb(syms, 48u, alpha, buf, 64u);
  size_t lcnt = tb_decode_stream_lsb(buf, lbits, alpha, dec, 48u);
  acc ^= (uint32_t)lbits ^ (uint32_t)lcnt ^ dec[29];
  acc ^= (uint32_t)tb_savings_vs_fixed(syms, 48u, alpha);
  return (int)((acc ^ (uint32_t)(argv[0][0] == 0)) & 0x7fu);
}
