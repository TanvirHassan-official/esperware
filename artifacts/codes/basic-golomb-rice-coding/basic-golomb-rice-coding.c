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

// Contrasts Rice power-of-2 shifts, general Golomb division, and zigzag coding.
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

uint32_t rice_bit_length(uint32_t value, uint32_t k) {
  return (value >> k) + 1u + k;
}

void rice_encode_word(BitWriter *bw, uint32_t value, uint32_t k) {
  uint32_t q = value >> k;
  uint32_t r = value & ((1u << k) - 1u);
  for (uint32_t i = 0; i < q; ++i)
    bw_put(bw, 1u);
  bw_put(bw, 0u);
  for (int i = (int)k - 1; i >= 0; --i)
    bw_put(bw, (r >> (uint32_t)i) & 1u);
}

uint32_t rice_decode_word(BitReader *br, uint32_t k) {
  uint32_t q = 0u;
  while (br->pos < br->total_bits && br_get(br) != 0u)
    ++q;
  uint32_t r = 0u;
  for (uint32_t i = 0; i < k; ++i)
    r = (r << 1u) | br_get(br);
  return (q << k) | r;
}

size_t rice_encode_stream(const uint32_t *in, size_t len, uint32_t k,
                          uint8_t *out, size_t cap_bytes) {
  for (size_t i = 0; i < cap_bytes; ++i)
    out[i] = 0u;
  BitWriter bw = {out, cap_bytes * 8u, 0u};
  for (size_t i = 0; i < len; ++i)
    rice_encode_word(&bw, in[i], k);
  return bw.pos;
}

size_t rice_decode_stream(const uint8_t *in, size_t total_bits, uint32_t k,
                          uint32_t *out, size_t max_len) {
  BitReader br = {in, total_bits, 0u};
  size_t count = 0u;
  while (br.pos < br.total_bits && count < max_len)
    out[count++] = rice_decode_word(&br, k);
  return count;
}

uint32_t rice_choose_k_mean(const uint32_t *in, size_t len) {
  if (len == 0u)
    return 0u;
  uint64_t sum = 0u;
  for (size_t i = 0; i < len; ++i)
    sum += in[i];
  uint64_t mean = sum / len;
  uint32_t k = 0u;
  while (mean > 1u && k < 16u) {
    mean >>= 1u;
    ++k;
  }
  return k;
}

void golomb_encode_truncated(BitWriter *bw, uint32_t value, uint32_t m) {
  uint32_t q = value / m;
  uint32_t r = value % m;
  for (uint32_t i = 0; i < q; ++i)
    bw_put(bw, 1u);
  bw_put(bw, 0u);
  uint32_t b = 0u;
  uint32_t t = m;
  while (t > 1u) {
    t >>= 1u;
    ++b;
  }
  if ((1u << b) < m)
    ++b;
  uint32_t cutoff = (1u << b) - m;
  if (r < cutoff) {
    for (int i = (int)b - 2; i >= 0; --i)
      bw_put(bw, (r >> (uint32_t)i) & 1u);
  } else {
    uint32_t v = r + cutoff;
    for (int i = (int)b - 1; i >= 0; --i)
      bw_put(bw, (v >> (uint32_t)i) & 1u);
  }
}

uint32_t golomb_decode_truncated(BitReader *br, uint32_t m) {
  uint32_t q = 0u;
  while (br->pos < br->total_bits && br_get(br) != 0u)
    ++q;
  uint32_t b = 0u;
  uint32_t t = m;
  while (t > 1u) {
    t >>= 1u;
    ++b;
  }
  if ((1u << b) < m)
    ++b;
  uint32_t cutoff = (1u << b) - m;
  uint32_t r = 0u;
  for (uint32_t i = 0; i + 1u < b; ++i)
    r = (r << 1u) | br_get(br);
  if (r >= cutoff)
    r = ((r << 1u) | br_get(br)) - cutoff;
  return q * m + r;
}

size_t rice_encode_signed_zigzag(const int32_t *in, size_t len, uint32_t k,
                                 uint8_t *out, size_t cap_bytes) {
  for (size_t i = 0; i < cap_bytes; ++i)
    out[i] = 0u;
  BitWriter bw = {out, cap_bytes * 8u, 0u};
  for (size_t i = 0; i < len; ++i) {
    uint32_t u = (uint32_t)in[i];
    uint32_t zz = (u << 1u) ^ (0u - (u >> 31u));
    rice_encode_word(&bw, zz, k);
  }
  return bw.pos;
}

size_t rice_decode_signed_zigzag(const uint8_t *in, size_t total_bits,
                                 uint32_t k, int32_t *out, size_t max_len) {
  BitReader br = {in, total_bits, 0u};
  size_t count = 0u;
  while (br.pos < br.total_bits && count < max_len) {
    uint32_t zz = rice_decode_word(&br, k);
    out[count++] = (int32_t)((zz >> 1u) ^ (0u - (zz & 1u)));
  }
  return count;
}

size_t rice_best_k_sweep(const uint32_t *in, size_t len, uint32_t max_k) {
  size_t best_bits = 0u;
  for (uint32_t k = 0; k <= max_k; ++k) {
    size_t bits = 0u;
    for (size_t i = 0; i < len; ++i)
      bits += rice_bit_length(in[i], k);
    if (k == 0u || bits < best_bits)
      best_bits = bits;
  }
  return best_bits;
}

int main(int argc, char **argv) {
  uint32_t vals[32];
  int32_t svals[32];
  uint32_t dec[32];
  int32_t sdec[32];
  uint8_t buf[128];
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 32u; ++i) {
    vals[i] = (seed + (uint32_t)i * 5u) & 31u;
    svals[i] = (int32_t)vals[i] - 16;
  }
  uint32_t k = rice_choose_k_mean(vals, 32u);
  size_t rbits = rice_encode_stream(vals, 32u, k, buf, 128u);
  size_t rcnt = rice_decode_stream(buf, rbits, k, dec, 32u);
  uint32_t acc = k ^ (uint32_t)rbits ^ (uint32_t)rcnt ^ dec[17];
  for (size_t i = 0; i < 128u; ++i)
    buf[i] = 0u;
  BitWriter gbw = {buf, 1024u, 0u};
  for (size_t i = 0; i < 16u; ++i)
    golomb_encode_truncated(&gbw, vals[i], 5u);
  BitReader gbr = {buf, gbw.pos, 0u};
  for (size_t i = 0; i < 16u; ++i)
    acc ^= golomb_decode_truncated(&gbr, 5u);
  size_t zbits = rice_encode_signed_zigzag(svals, 32u, 2u, buf, 128u);
  size_t zcnt = rice_decode_signed_zigzag(buf, zbits, 2u, sdec, 32u);
  acc ^= (uint32_t)zcnt ^ (uint32_t)sdec[9];
  acc ^= (uint32_t)rice_best_k_sweep(vals, 32u, 6u);
  return (int)((acc ^ (uint32_t)(argv[0][0] == 0)) & 0x7fu);
}
