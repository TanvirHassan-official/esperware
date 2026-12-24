#include <stddef.h>
#include <stdint.h>

// Contrasts branch, loop, bit-scan, and LUT segment selection for G.711 companding.
uint32_t mulaw_clip_magnitude(int32_t pcm, uint32_t *sign_out) {
  uint32_t u = (uint32_t)pcm;
  uint32_t sign = (u >> 31u) & 1u;
  uint32_t mag = sign ? (0u - u) : u;
  if (mag > 32635u)
    mag = 32635u;
  *sign_out = sign;
  return mag;
}

uint32_t mulaw_segment_branch_chain(uint32_t biased) {
  if (biased >= 0x4000u)
    return 7u;
  if (biased >= 0x2000u)
    return 6u;
  if (biased >= 0x1000u)
    return 5u;
  if (biased >= 0x0800u)
    return 4u;
  if (biased >= 0x0400u)
    return 3u;
  if (biased >= 0x0200u)
    return 2u;
  if (biased >= 0x0100u)
    return 1u;
  return 0u;
}

uint32_t mulaw_segment_shift_loop(uint32_t biased) {
  uint32_t seg = 0u;
  uint32_t mask = 0x4000u;
  while (seg < 7u && (biased & mask) == 0u) {
    mask >>= 1u;
    seg++;
  }
  return 7u - seg;
}

uint32_t mulaw_segment_bsearch(uint32_t biased) {
  uint32_t hi = biased >> 8u;
  uint32_t seg = 0u;
  if (hi >= 16u) {
    seg += 4u;
    hi >>= 4u;
  }
  if (hi >= 4u) {
    seg += 2u;
    hi >>= 2u;
  }
  if (hi >= 2u)
    seg += 1u;
  return seg > 7u ? 7u : seg;
}

uint8_t mulaw_encode_branch(int32_t pcm) {
  uint32_t sign = 0u;
  uint32_t mag = mulaw_clip_magnitude(pcm, &sign) + 0x84u;
  uint32_t seg = mulaw_segment_branch_chain(mag);
  uint32_t mant = (mag >> (seg + 3u)) & 0x0fu;
  uint32_t code = (sign << 7u) | (seg << 4u) | mant;
  return (uint8_t)(code ^ 0xffu);
}

uint8_t mulaw_encode_loop(int32_t pcm) {
  uint32_t sign = 0u;
  uint32_t mag = mulaw_clip_magnitude(pcm, &sign) + 0x84u;
  uint32_t seg = mulaw_segment_shift_loop(mag);
  uint32_t mant = (mag >> (seg + 3u)) & 0x0fu;
  uint32_t code = (sign << 7u) | (seg << 4u) | mant;
  return (uint8_t)(code ^ 0xffu);
}

uint8_t mulaw_encode_bsearch(int32_t pcm) {
  uint32_t sign = 0u;
  uint32_t mag = mulaw_clip_magnitude(pcm, &sign) + 0x84u;
  uint32_t seg = mulaw_segment_bsearch(mag);
  uint32_t mant = (mag >> (seg + 3u)) & 0x0fu;
  uint32_t code = (sign << 7u) | (seg << 4u) | mant;
  return (uint8_t)(code ^ 0xffu);
}

int32_t mulaw_decode_shift_bias(uint8_t code) {
  uint32_t c = (uint32_t)(code ^ 0xffu);
  uint32_t sign = (c >> 7u) & 1u;
  uint32_t seg = (c >> 4u) & 7u;
  uint32_t mant = c & 0x0fu;
  uint32_t mag = (((mant << 3u) + 0x84u) << seg) - 0x84u;
  return sign ? -(int32_t)mag : (int32_t)mag;
}

uint32_t mulaw_decode_branchless_sign(uint8_t code) {
  uint32_t c = (uint32_t)(code ^ 0xffu);
  uint32_t neg_mask = 0u - ((c >> 7u) & 1u);
  uint32_t seg = (c >> 4u) & 7u;
  uint32_t mant = c & 0x0fu;
  uint32_t mag = (((mant << 3u) + 0x84u) << seg) - 0x84u;
  return (mag ^ neg_mask) + (neg_mask & 1u);
}

void mulaw_build_decode_lut(int32_t lut[256]) {
  for (uint32_t i = 0; i < 256u; ++i)
    lut[i] = mulaw_decode_shift_bias((uint8_t)i);
}

uint8_t alaw_encode_sample(int32_t pcm) {
  uint32_t u = (uint32_t)pcm;
  uint32_t sign = (u >> 31u) & 1u;
  uint32_t mag = sign ? (0u - u) : u;
  if (mag > 32767u)
    mag = 32767u;
  uint32_t seg = mulaw_segment_bsearch(mag);
  uint32_t mant = seg == 0u ? ((mag >> 4u) & 0x0fu) : ((mag >> (seg + 3u)) & 0x0fu);
  uint32_t code = (sign ? 0x00u : 0x80u) | (seg << 4u) | mant;
  return (uint8_t)(code ^ 0x55u);
}

uint64_t mulaw_quant_error_mse(const int32_t *pcm, size_t n) {
  uint64_t acc = 0u;
  for (size_t i = 0; i < n; ++i) {
    uint8_t c = mulaw_encode_bsearch(pcm[i]);
    int32_t rec = mulaw_decode_shift_bias(c);
    int64_t diff = (int64_t)pcm[i] - (int64_t)rec;
    uint64_t adiff = diff < 0 ? (uint64_t)(0 - diff) : (uint64_t)diff;
    acc += adiff * adiff;
  }
  return acc;
}

int main(int argc, char **argv) {
  int32_t samples[48];
  int32_t lut[256];
  int32_t seed = (int32_t)((uint32_t)argc + (uint32_t)(unsigned char)argv[0][0]);
  for (size_t i = 0; i < 48u; ++i) {
    int32_t base = (int32_t)((uint32_t)i * 1300u) - 30000;
    samples[i] = base + seed * 17;
  }
  mulaw_build_decode_lut(lut);
  uint32_t sum = 0u;
  for (size_t i = 0; i < 48u; ++i) {
    uint8_t e1 = mulaw_encode_branch(samples[i]);
    uint8_t e2 = mulaw_encode_loop(samples[i]);
    uint8_t e3 = mulaw_encode_bsearch(samples[i]);
    uint8_t ea = alaw_encode_sample(samples[i]);
    int32_t d1 = mulaw_decode_shift_bias(e1);
    uint32_t d2 = mulaw_decode_branchless_sign(e2);
    int32_t d3 = lut[e3];
    sum ^= (uint32_t)(e1 ^ e2 ^ e3 ^ ea) ^ ((uint32_t)d1 + d2 + (uint32_t)d3);
  }
  uint64_t mse = mulaw_quant_error_mse(samples, 48u);
  sum ^= (uint32_t)(mse ^ (mse >> 32u)) ^ (uint32_t)(argv[0][0] == 0);
  return (int)(sum & 0x7fu);
}
