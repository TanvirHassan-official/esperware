#include <stddef.h>
#include <stdint.h>

typedef struct {
  uint8_t *buf;
  size_t cap_bits;
  size_t pos;
} BitWriter;

typedef struct {
  const uint8_t *buf;
  size_t total_bits;
  size_t pos;
} BitReader;

// Contrasts gamma, zero-based gamma, and nested Elias delta coding.
static void bw_put(BitWriter *bw, uint32_t bit) {
  if (bw->pos < bw->cap_bits) {
    if (bit != 0u)
      bw->buf[bw->pos >> 3u] |= (uint8_t)(1u << (7u - (bw->pos & 7u)));
    ++bw->pos;
  }
}

static uint32_t br_get(BitReader *br) {
  if (br->pos >= br->total_bits)
    return 0u;
  uint32_t bit = ((uint32_t)br->buf[br->pos >> 3u] >> (7u - (br->pos & 7u))) &
                 1u;
  ++br->pos;
  return bit;
}

uint32_t gamma_floor_log2(uint32_t v) {
  uint32_t n = 0u;
  while (v > 1u) {
    v >>= 1u;
    ++n;
  }
  return n;
}

uint32_t gamma_bit_length(uint32_t v) {
  if (v == 0u)
    return 0u;
  return 2u * gamma_floor_log2(v) + 1u;
}

void gamma_encode_word(BitWriter *bw, uint32_t v) {
  if (v == 0u)
    return;
  uint32_t n = gamma_floor_log2(v);
  for (uint32_t i = 0; i < n; ++i)
    bw_put(bw, 0u);
  for (int i = (int)n; i >= 0; --i)
    bw_put(bw, (v >> (uint32_t)i) & 1u);
}

uint32_t gamma_decode_word(BitReader *br) {
  uint32_t zeros = 0u;
  while (br->pos < br->total_bits && br_get(br) == 0u)
    ++zeros;
  uint32_t val = 1u;
  for (uint32_t i = 0; i < zeros; ++i)
    val = (val << 1u) | br_get(br);
  return val;
}

uint64_t gamma_pack_codeword(uint32_t v, uint32_t *out_len) {
  uint32_t n = gamma_floor_log2(v);
  *out_len = 2u * n + 1u;
  return (uint64_t)v;
}

size_t gamma_encode_stream(const uint32_t *in, size_t len, uint8_t *out,
                           size_t cap_bytes) {
  for (size_t i = 0; i < cap_bytes; ++i)
    out[i] = 0u;
  BitWriter bw = {out, cap_bytes * 8u, 0u};
  for (size_t i = 0; i < len; ++i)
    gamma_encode_word(&bw, in[i]);
  return bw.pos;
}

size_t gamma_decode_stream(const uint8_t *in, size_t total_bits, uint32_t *out,
                           size_t max_len) {
  BitReader br = {in, total_bits, 0u};
  size_t count = 0u;
  while (br.pos < br.total_bits && count < max_len)
    out[count++] = gamma_decode_word(&br);
  return count;
}

size_t gamma_encode_zero_based(const uint32_t *in, size_t len, uint8_t *out,
                               size_t cap_bytes) {
  for (size_t i = 0; i < cap_bytes; ++i)
    out[i] = 0u;
  BitWriter bw = {out, cap_bytes * 8u, 0u};
  for (size_t i = 0; i < len; ++i)
    gamma_encode_word(&bw, in[i] + 1u);
  return bw.pos;
}

size_t gamma_decode_zero_based(const uint8_t *in, size_t total_bits,
                               uint32_t *out, size_t max_len) {
  BitReader br = {in, total_bits, 0u};
  size_t count = 0u;
  while (br.pos < br.total_bits && count < max_len) {
    uint32_t v = gamma_decode_word(&br);
    out[count++] = v > 0u ? v - 1u : 0u;
  }
  return count;
}

void elias_delta_encode_word(BitWriter *bw, uint32_t v) {
  if (v == 0u)
    return;
  uint32_t n = gamma_floor_log2(v);
  gamma_encode_word(bw, n + 1u);
  for (int i = (int)n - 1; i >= 0; --i)
    bw_put(bw, (v >> (uint32_t)i) & 1u);
}

uint32_t elias_delta_decode_word(BitReader *br) {
  uint32_t n = gamma_decode_word(br) - 1u;
  uint32_t v = 1u;
  for (uint32_t i = 0; i < n; ++i)
    v = (v << 1u) | br_get(br);
  return v;
}

size_t gamma_stream_bit_count(const uint32_t *in, size_t len) {
  size_t total = 0u;
  for (size_t i = 0; i < len; ++i)
    total += gamma_bit_length(in[i]);
  return total;
}

int main(int argc, char **argv) {
  uint32_t vals[32];
  uint32_t zvals[32];
  uint32_t dec[32];
  uint8_t buf[128];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0] * 3u;
  for (size_t i = 0; i < 32u; ++i) {
    vals[i] = 1u + ((seed + (uint32_t)i * 7u) & 63u);
    zvals[i] = (seed + (uint32_t)i * 11u) & 63u;
  }
  uint32_t clen = 0u;
  uint64_t cw = gamma_pack_codeword(vals[5], &clen);
  size_t bits = gamma_encode_stream(vals, 32u, buf, 128u);
  size_t cnt = gamma_decode_stream(buf, bits, dec, 32u);
  uint32_t acc = (uint32_t)cw ^ clen ^ (uint32_t)bits ^ (uint32_t)cnt ^ dec[19];
  size_t zbits = gamma_encode_zero_based(zvals, 32u, buf, 128u);
  size_t zcnt = gamma_decode_zero_based(buf, zbits, dec, 32u);
  acc ^= (uint32_t)zbits ^ (uint32_t)zcnt ^ dec[11];
  for (size_t i = 0; i < 128u; ++i)
    buf[i] = 0u;
  BitWriter dw = {buf, 1024u, 0u};
  for (size_t i = 0; i < 32u; ++i)
    elias_delta_encode_word(&dw, vals[i]);
  BitReader dr = {buf, dw.pos, 0u};
  for (size_t i = 0; i < 32u; ++i)
    acc ^= elias_delta_decode_word(&dr);
  acc ^= (uint32_t)gamma_stream_bit_count(vals, 32u);
  return (int)((acc ^ (uint32_t)(argv[0][0] == 0)) & 0x7fu);
}
