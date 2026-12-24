#include <stddef.h>
#include <stdint.h>

// Contrasts greedy, table-driven, stream, terminator, and Zeckendorf Fib code.
size_t fib_gen_table(uint32_t *fib, size_t max_terms) {
  if (max_terms == 0u)
    return 0u;
  fib[0] = 1u;
  if (max_terms == 1u)
    return 1u;
  fib[1] = 2u;
  size_t n = 2u;
  while (n < max_terms && fib[n - 1u] <= 0xffffffffu - fib[n - 2u]) {
    fib[n] = fib[n - 1u] + fib[n - 2u];
    ++n;
  }
  return n;
}

uint64_t fib_encode_word_table(uint32_t v, const uint32_t *fib, size_t nfib,
                               uint32_t *out_len) {
  if (v == 0u || nfib == 0u) {
    *out_len = 0u;
    return 0u;
  }
  size_t idx = 0u;
  while (idx + 1u < nfib && fib[idx + 1u] <= v)
    ++idx;
  uint64_t code = 1ull << (idx + 1u);
  for (size_t k = idx + 1u; k > 0u; --k) {
    size_t j = k - 1u;
    if (fib[j] <= v) {
      code |= 1ull << j;
      v -= fib[j];
    }
  }
  *out_len = (uint32_t)(idx + 2u);
  return code;
}

uint64_t fib_encode_word_greedy(uint32_t v, uint32_t *out_len) {
  uint32_t fib[46];
  size_t nfib = fib_gen_table(fib, 46u);
  return fib_encode_word_table(v, fib, nfib, out_len);
}

uint32_t fib_decode_word(uint64_t code, uint32_t bit_len, const uint32_t *fib,
                         size_t nfib) {
  uint32_t sum = 0u;
  uint32_t prev = 0u;
  for (uint32_t i = 0; i < bit_len && i < nfib; ++i) {
    uint32_t bit = (uint32_t)((code >> i) & 1ull);
    if (bit != 0u && prev != 0u)
      break;
    if (bit != 0u)
      sum += fib[i];
    prev = bit;
  }
  return sum;
}

uint32_t fib_bit_length(uint32_t v, const uint32_t *fib, size_t nfib) {
  if (v == 0u)
    return 0u;
  size_t idx = 0u;
  while (idx + 1u < nfib && fib[idx + 1u] <= v)
    ++idx;
  return (uint32_t)(idx + 2u);
}

size_t fib_encode_stream(const uint32_t *in, size_t len, const uint32_t *fib,
                         size_t nfib, uint8_t *out, size_t cap_bytes) {
  for (size_t i = 0; i < cap_bytes; ++i)
    out[i] = 0u;
  size_t bit_pos = 0u;
  size_t cap_bits = cap_bytes * 8u;
  for (size_t i = 0; i < len; ++i) {
    uint32_t clen = 0u;
    uint64_t code = fib_encode_word_table(in[i], fib, nfib, &clen);
    for (uint32_t b = 0; b < clen && bit_pos < cap_bits; ++b) {
      if (((code >> b) & 1ull) != 0u)
        out[bit_pos >> 3u] |= (uint8_t)(1u << (bit_pos & 7u));
      ++bit_pos;
    }
  }
  return bit_pos;
}

size_t fib_decode_stream(const uint8_t *in, size_t total_bits,
                         const uint32_t *fib, size_t nfib, uint32_t *out,
                         size_t max_len) {
  size_t bit_pos = 0u;
  size_t count = 0u;
  while (bit_pos < total_bits && count < max_len) {
    uint32_t sum = 0u;
    uint32_t prev = 0u;
    size_t idx = 0u;
    while (bit_pos < total_bits) {
      uint32_t bit = ((uint32_t)in[bit_pos >> 3u] >> (bit_pos & 7u)) & 1u;
      ++bit_pos;
      if (bit != 0u && prev != 0u)
        break;
      if (bit != 0u && idx < nfib)
        sum += fib[idx];
      prev = bit;
      ++idx;
    }
    out[count++] = sum;
  }
  return count;
}

uint32_t fib_has_valid_terminator(uint64_t code, uint32_t bit_len) {
  if (bit_len < 2u)
    return 0u;
  if (((code >> (bit_len - 1u)) & 1ull) == 0u ||
      ((code >> (bit_len - 2u)) & 1ull) == 0u)
    return 0u;
  for (uint32_t i = 0; i + 2u < bit_len; ++i) {
    if (((code >> i) & 3ull) == 3ull)
      return 0u;
  }
  return 1u;
}

uint32_t fib_count_zeckendorf_terms(uint32_t v, const uint32_t *fib,
                                    size_t nfib) {
  uint32_t terms = 0u;
  for (size_t k = nfib; k > 0u; --k) {
    uint32_t f = fib[k - 1u];
    if (f <= v) {
      v -= f;
      ++terms;
    }
  }
  return terms;
}

size_t fib_encode_zero_based(const uint32_t *in, size_t len,
                             const uint32_t *fib, size_t nfib, uint8_t *out,
                             size_t cap_bytes) {
  for (size_t i = 0; i < cap_bytes; ++i)
    out[i] = 0u;
  size_t bit_pos = 0u;
  size_t cap_bits = cap_bytes * 8u;
  for (size_t i = 0; i < len; ++i) {
    uint32_t clen = 0u;
    uint64_t code = fib_encode_word_table(in[i] + 1u, fib, nfib, &clen);
    for (uint32_t b = 0; b < clen && bit_pos < cap_bits; ++b) {
      if (((code >> b) & 1ull) != 0u)
        out[bit_pos >> 3u] |= (uint8_t)(1u << (bit_pos & 7u));
      ++bit_pos;
    }
  }
  return bit_pos;
}

size_t fib_decode_zero_based(const uint8_t *in, size_t total_bits,
                             const uint32_t *fib, size_t nfib, uint32_t *out,
                             size_t max_len) {
  size_t count = fib_decode_stream(in, total_bits, fib, nfib, out, max_len);
  for (size_t i = 0; i < count; ++i)
    out[i] = out[i] > 0u ? out[i] - 1u : 0u;
  return count;
}

int main(int argc, char **argv) {
  uint32_t fib[46];
  uint32_t vals[32];
  uint32_t zvals[32];
  uint32_t dec[32];
  uint8_t buf[128];
  size_t nfib = fib_gen_table(fib, 46u);
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 32u; ++i) {
    vals[i] = 1u + ((seed + (uint32_t)i * 11u) & 63u);
    zvals[i] = (seed + (uint32_t)i * 9u) & 63u;
  }
  uint32_t glen = 0u;
  uint64_t gc = fib_encode_word_greedy(vals[7], &glen);
  uint32_t acc = fib_decode_word(gc, glen, fib, nfib);
  acc ^= fib_has_valid_terminator(gc, glen);
  acc ^= fib_bit_length(vals[7], fib, nfib);
  acc ^= fib_count_zeckendorf_terms(vals[13], fib, nfib);
  size_t sbits = fib_encode_stream(vals, 32u, fib, nfib, buf, 128u);
  size_t scnt = fib_decode_stream(buf, sbits, fib, nfib, dec, 32u);
  acc ^= (uint32_t)sbits ^ (uint32_t)scnt ^ dec[21];
  size_t zbits = fib_encode_zero_based(zvals, 32u, fib, nfib, buf, 128u);
  size_t zcnt = fib_decode_zero_based(buf, zbits, fib, nfib, dec, 32u);
  acc ^= (uint32_t)zbits ^ (uint32_t)zcnt ^ dec[15];
  return (int)((acc ^ (uint32_t)(argv[0][0] == 0)) & 0x7fu);
}
