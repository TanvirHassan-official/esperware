#include <stddef.h>
#include <stdint.h>

typedef struct {
  uint32_t low;
  uint32_t range;
  uint32_t cache;
  uint32_t ff_count;
} RangeEnc;

typedef struct {
  uint32_t code;
  uint32_t range;
} RangeDec;

// Contrasts division vs shift splits, carry propagation strategies, and CDF scans.
uint32_t range_update_divide(RangeEnc *e, uint32_t cum, uint32_t freq,
                             uint32_t total) {
  uint32_t r = e->range / total;
  e->low += r * cum;
  e->range = r * freq;
  return r;
}

uint32_t range_update_pow2_shift(RangeEnc *e, uint32_t cum, uint32_t freq,
                                 uint32_t log2_total) {
  uint32_t r = e->range >> log2_total;
  e->low += r * cum;
  e->range = r * freq;
  return r;
}

uint32_t range_update_last_symbol(RangeEnc *e, uint32_t cum, uint32_t total,
                                  uint32_t is_last) {
  uint32_t r = e->range / total;
  uint32_t start = r * cum;
  e->low += start;
  e->range = is_last ? (e->range - start) : (r * (total - cum));
  return e->range;
}

uint32_t range_norm_shift_loop(RangeEnc *e, uint8_t *out, size_t *pos,
                               size_t cap) {
  uint32_t emitted = 0;
  while (e->range < 0x01000000u && *pos < cap) {
    out[(*pos)++] = (uint8_t)(e->low >> 24u);
    e->low <<= 8u;
    e->range <<= 8u;
    emitted++;
  }
  return emitted;
}

uint32_t range_norm_branch_once(RangeEnc *e, uint8_t *out, size_t *pos,
                                size_t cap) {
  if (e->range < 0x01000000u && *pos < cap) {
    out[(*pos)++] = (uint8_t)(e->low >> 24u);
    e->low <<= 8u;
    e->range <<= 8u;
    return 1u;
  }
  return 0u;
}

uint32_t range_carry_scan_back(uint8_t *buf, size_t pos) {
  uint32_t propagated = 0;
  while (pos > 0u) {
    pos--;
    buf[pos] = (uint8_t)(buf[pos] + 1u);
    propagated++;
    if (buf[pos] != 0u)
      break;
  }
  return propagated;
}

uint32_t range_carry_delayed_emit(RangeEnc *e, uint8_t *out, size_t *pos,
                                  size_t cap) {
  uint32_t emitted = 0;
  uint32_t carry = (e->low < 0xff000000u) ? 0u : 1u;
  uint8_t top = (uint8_t)(e->low >> 24u);
  if ((e->low & 0xff000000u) != 0xff000000u) {
    if (*pos < cap) {
      out[(*pos)++] = (uint8_t)(e->cache + carry);
      emitted++;
    }
    while (e->ff_count > 0u && *pos < cap) {
      out[(*pos)++] = (uint8_t)(carry ? 0x00u : 0xffu);
      e->ff_count--;
      emitted++;
    }
    e->cache = top;
  } else {
    e->ff_count++;
  }
  e->low <<= 8u;
  e->range <<= 8u;
  return emitted;
}

uint32_t range_find_cdf_branchy(const uint32_t *cdf, size_t n, uint32_t target) {
  for (size_t i = 0; i < n; ++i) {
    if (target < cdf[i + 1u])
      return (uint32_t)i;
  }
  return (uint32_t)(n - 1u);
}

uint32_t range_find_cdf_branchless(const uint32_t *cdf, size_t n,
                                   uint32_t target) {
  uint32_t sym = 0;
  for (size_t i = 1; i < n; ++i)
    sym += (uint32_t)(cdf[i] <= target);
  return sym;
}

uint32_t range_decode_value_step(RangeDec *d, const uint32_t *cdf, size_t n,
                                 uint32_t total) {
  uint32_t r = d->range / total;
  uint32_t target = d->code / (r ? r : 1u);
  if (target >= total)
    target = total - 1u;
  uint32_t sym = range_find_cdf_branchy(cdf, n, target);
  uint32_t freq = cdf[sym + 1u] - cdf[sym];
  d->code -= r * cdf[sym];
  d->range = r * freq;
  return sym;
}

uint32_t range_encode_binary_model(const uint8_t *bits, size_t len,
                                   uint32_t prob_q12) {
  uint32_t low = 0u;
  uint32_t range = 0xffffffffu;
  uint32_t acc = 0u;
  for (size_t i = 0; i < len; ++i) {
    uint32_t bound = (range >> 12u) * prob_q12;
    if (bits[i] == 0u) {
      range = bound;
    } else {
      low += bound;
      range -= bound;
    }
    if (range < 0x01000000u) {
      acc = (acc << 8u) ^ (low >> 24u);
      low <<= 8u;
      range <<= 8u;
    }
  }
  return acc ^ low ^ range;
}

uint32_t range_roundtrip_digest(const uint8_t *src, size_t len) {
  const uint32_t cdf[5] = {0u, 3u, 5u, 7u, 8u};
  RangeEnc e = {0u, 0xffffffffu, 0u, 0u};
  uint8_t buf[32];
  size_t pos = 0;
  for (size_t i = 0; i < len; ++i) {
    uint32_t sym = src[i] & 3u;
    (void)range_update_pow2_shift(&e, cdf[sym], cdf[sym + 1u] - cdf[sym], 3u);
    (void)range_norm_shift_loop(&e, buf, &pos, 32u);
  }
  for (size_t i = 0; i < 4u && pos < 32u; ++i) {
    buf[pos++] = (uint8_t)(e.low >> 24u);
    e.low <<= 8u;
  }
  uint32_t code = ((uint32_t)buf[0] << 24u) | ((uint32_t)buf[1] << 16u) |
                  ((uint32_t)buf[2] << 8u) | (uint32_t)buf[3];
  RangeDec d = {code, 0xffffffffu};
  uint32_t acc = 0;
  size_t rp = 4u;
  for (size_t i = 0; i < len; ++i) {
    acc = (acc * 7u) + range_decode_value_step(&d, cdf, 4u, 8u);
    while (d.range < 0x01000000u && rp < pos) {
      d.code = (d.code << 8u) | buf[rp++];
      d.range <<= 8u;
    }
  }
  return acc;
}

int main(int argc, char **argv) {
  uint8_t data[48];
  uint8_t out[64];
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 48; ++i)
    data[i] = (uint8_t)((seed + (uint32_t)i * 5u) & 3u);
  for (size_t i = 0; i < 64; ++i)
    out[i] = 0xffu;
  out[0] = (uint8_t)(seed & 0x7fu);
  const uint32_t cdf[5] = {0u, 3u, 5u, 7u, 8u};
  RangeEnc e = {0x12345678u + seed, 0x00ffffffu, 0u, 0u};
  size_t pos = 0;
  uint32_t r1 = range_update_divide(&e, 3u, 2u, 8u);
  uint32_t r2 = range_update_pow2_shift(&e, 1u, 3u, 3u);
  uint32_t r3 = range_update_last_symbol(&e, 5u, 8u, seed & 1u);
  uint32_t n1 = range_norm_shift_loop(&e, out, &pos, 64u);
  uint32_t n2 = range_norm_branch_once(&e, out, &pos, 64u);
  uint32_t c1 = range_carry_scan_back(out, 4u);
  uint32_t c2 = range_carry_delayed_emit(&e, out, &pos, 64u);
  uint32_t f1 = range_find_cdf_branchy(cdf, 4u, seed & 7u);
  uint32_t f2 = range_find_cdf_branchless(cdf, 4u, seed & 7u);
  uint32_t b1 = range_encode_binary_model(data, 24u, 2048u + (seed & 255u));
  uint32_t rt = range_roundtrip_digest(data, 12u);
  RangeDec d = {0x50000000u + (seed << 8u), 0xffffffffu};
  uint32_t ds = range_decode_value_step(&d, cdf, 4u, 8u);
  uint32_t sum = r1 ^ r2 ^ r3 ^ n1 ^ n2 ^ c1 ^ c2 ^ f1 ^ f2 ^ b1 ^ rt ^ ds ^
                 (uint32_t)(argv[0][0] == 0);
  return (int)(sum & 0x7fu);
}
