#include <stddef.h>
#include <stdint.h>

typedef struct {
  uint32_t low;
  uint32_t high;
  uint32_t underflow;
} ArithState;

typedef struct {
  uint32_t code;
  uint32_t bits;
} ArithOut;

// Contrasts division vs shift interval narrowing, E1/E2/E3 renorm, and CDF search.
uint32_t arith_build_cdf(const uint32_t *freq, uint32_t *cdf, size_t n) {
  uint32_t total = 0;
  cdf[0] = 0;
  for (size_t i = 0; i < n; ++i) {
    total += freq[i];
    cdf[i + 1] = total;
  }
  return total;
}

ArithState arith_narrow_mul_div(ArithState s, uint32_t lo_cum, uint32_t hi_cum,
                                uint32_t total) {
  uint64_t range = (uint64_t)(s.high - s.low) + 1u;
  s.high = s.low + (uint32_t)((range * hi_cum) / total) - 1u;
  s.low = s.low + (uint32_t)((range * lo_cum) / total);
  return s;
}

ArithState arith_narrow_pow2_shift(ArithState s, uint32_t lo_cum,
                                   uint32_t hi_cum, uint32_t shift) {
  uint64_t range = (uint64_t)(s.high - s.low) + 1u;
  s.high = s.low + (uint32_t)((range * hi_cum) >> shift) - 1u;
  s.low = s.low + (uint32_t)((range * lo_cum) >> shift);
  return s;
}

ArithOut arith_emit_msb_loop(ArithState *s, uint32_t half, uint32_t mask) {
  ArithOut out = {0, 0};
  while (((s->low ^ s->high) & half) == 0u) {
    uint32_t bit = (s->low & half) != 0u ? 1u : 0u;
    out.code = (out.code << 1u) | bit;
    out.bits++;
    while (s->underflow > 0u) {
      out.code = (out.code << 1u) | (bit ^ 1u);
      out.bits++;
      s->underflow--;
    }
    s->low = (s->low << 1u) & mask;
    s->high = ((s->high << 1u) | 1u) & mask;
  }
  return out;
}

uint32_t arith_emit_underflow_e3(ArithState *s, uint32_t qtr, uint32_t mask) {
  uint32_t qtr3 = qtr * 3u;
  uint32_t count = 0;
  while (s->low >= qtr && s->high < qtr3) {
    s->underflow++;
    s->low = ((s->low - qtr) << 1u) & mask;
    s->high = (((s->high - qtr) << 1u) | 1u) & mask;
    count++;
  }
  return count;
}

uint32_t arith_find_symbol_linear(const uint32_t *cdf, size_t n,
                                  uint32_t scaled) {
  for (size_t i = 0; i < n; ++i) {
    if (scaled < cdf[i + 1])
      return (uint32_t)i;
  }
  return (uint32_t)(n - 1u);
}

uint32_t arith_find_symbol_binary(const uint32_t *cdf, size_t n,
                                  uint32_t scaled) {
  size_t lo = 0;
  size_t hi = n;
  while (lo + 1u < hi) {
    size_t mid = lo + ((hi - lo) >> 1u);
    if (cdf[mid] <= scaled)
      lo = mid;
    else
      hi = mid;
  }
  return (uint32_t)lo;
}

uint32_t arith_find_symbol_branchless(const uint32_t *cdf, size_t n,
                                      uint32_t scaled) {
  uint32_t sym = 0;
  for (size_t i = 1; i < n; ++i)
    sym += (uint32_t)(cdf[i] <= scaled);
  return sym;
}

uint32_t arith_encode_static(const uint8_t *src, size_t len,
                             const uint32_t *cdf, uint32_t total,
                             uint32_t *bits_out) {
  const uint32_t mask = 0xffffu;
  ArithState s = {0u, mask, 0u};
  uint32_t acc = 0;
  uint32_t bits = 0;
  for (size_t i = 0; i < len; ++i) {
    uint32_t sym = src[i];
    s = arith_narrow_mul_div(s, cdf[sym], cdf[sym + 1u], total);
    ArithOut out = arith_emit_msb_loop(&s, 0x8000u, mask);
    acc = (acc * 131u) ^ (out.code + out.bits);
    bits += out.bits;
    bits += arith_emit_underflow_e3(&s, 0x4000u, mask);
  }
  *bits_out = bits;
  return acc ^ s.low ^ s.high;
}

uint32_t arith_encode_adaptive(const uint8_t *src, size_t len, size_t alpha) {
  uint32_t freq[16] = {0u};
  uint32_t cdf[17] = {0u};
  for (size_t i = 0; i < alpha; ++i)
    freq[i] = 1u;
  ArithState s = {0u, 0xffffu, 0u};
  uint32_t acc = 0;
  for (size_t i = 0; i < len; ++i) {
    uint32_t total = arith_build_cdf(freq, cdf, alpha);
    uint32_t sym = (uint32_t)(src[i] % alpha);
    s = arith_narrow_mul_div(s, cdf[sym], cdf[sym + 1u], total);
    ArithOut out = arith_emit_msb_loop(&s, 0x8000u, 0xffffu);
    (void)arith_emit_underflow_e3(&s, 0x4000u, 0xffffu);
    acc = (acc << 3u) ^ (acc >> 5u) ^ out.code ^ sym;
    freq[sym]++;
  }
  return acc ^ s.low;
}

uint32_t arith_decode_step_scaled(ArithState *s, const uint32_t *cdf, size_t n,
                                  uint32_t total, uint32_t code) {
  uint64_t range = (uint64_t)(s->high - s->low) + 1u;
  uint64_t num = ((uint64_t)(code - s->low) + 1u) * total - 1u;
  uint32_t scaled = (uint32_t)(num / range);
  uint32_t sym = arith_find_symbol_binary(cdf, n, scaled);
  *s = arith_narrow_mul_div(*s, cdf[sym], cdf[sym + 1u], total);
  return sym;
}

uint32_t arith_roundtrip_digest(const uint8_t *src, size_t len) {
  uint32_t freq[4] = {4u, 2u, 1u, 1u};
  uint32_t cdf[5];
  uint32_t total = arith_build_cdf(freq, cdf, 4u);
  ArithState enc = {0u, 0xffffu, 0u};
  for (size_t i = 0; i < len; ++i)
    enc = arith_narrow_pow2_shift(enc, cdf[src[i] & 3u], cdf[(src[i] & 3u) + 1u],
                                  3u);
  uint32_t code = enc.low + ((enc.high - enc.low) >> 1u);
  ArithState dec = {0u, 0xffffu, 0u};
  uint32_t acc = 0;
  for (size_t i = 0; i < len; ++i) {
    uint32_t sym = arith_decode_step_scaled(&dec, cdf, 4u, total, code);
    acc = (acc * 5u) + sym;
  }
  return acc ^ code;
}

int main(int argc, char **argv) {
  uint8_t data[48];
  uint32_t freq[4] = {0u, 0u, 0u, 0u};
  uint32_t cdf[5];
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 48; ++i) {
    data[i] = (uint8_t)((seed + (uint32_t)i * 7u) & 3u);
    freq[data[i]]++;
  }
  uint32_t total = arith_build_cdf(freq, cdf, 4u);
  uint32_t bits = 0;
  ArithState s0 = {0u, 0xffffu, 0u};
  ArithState s1 = arith_narrow_mul_div(s0, cdf[1], cdf[2], total);
  ArithState s2 = arith_narrow_pow2_shift(s0, 1u, 3u, 3u);
  ArithOut o1 = arith_emit_msb_loop(&s1, 0x8000u, 0xffffu);
  uint32_t e3 = arith_emit_underflow_e3(&s2, 0x4000u, 0xffffu);
  uint32_t f_lin = arith_find_symbol_linear(cdf, 4u, total >> 1u);
  uint32_t f_bin = arith_find_symbol_binary(cdf, 4u, total >> 1u);
  uint32_t f_bl = arith_find_symbol_branchless(cdf, 4u, total >> 1u);
  uint32_t enc_st = arith_encode_static(data, 16u, cdf, total, &bits);
  uint32_t enc_ad = arith_encode_adaptive(data, 16u, 4u);
  uint32_t rt = arith_roundtrip_digest(data, 4u);
  ArithState sd = {0u, 0xffffu, 0u};
  uint32_t ds = arith_decode_step_scaled(&sd, cdf, 4u, total, 0x7000u + seed);
  uint32_t sum = total ^ bits ^ o1.code ^ e3 ^ f_lin ^ f_bin ^ f_bl ^ enc_st ^
                 enc_ad ^ rt ^ ds ^ (uint32_t)(argv[0][0] == 0);
  return (int)(sum & 0x7fu);
}
