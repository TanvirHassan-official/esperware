#include <stddef.h>
#include <stdint.h>

// Contrasts pair, escape-byte, PackBits, and alternating bit-run RLE schemes.
size_t rle_encode_pairs(const uint8_t *in, size_t len, uint8_t *out,
                        size_t cap) {
  size_t i = 0u;
  size_t o = 0u;
  while (i < len && o + 2u <= cap) {
    uint8_t val = in[i];
    size_t run = 1u;
    while (i + run < len && in[i + run] == val && run < 255u)
      ++run;
    out[o++] = (uint8_t)run;
    out[o++] = val;
    i += run;
  }
  return o;
}

size_t rle_decode_pairs(const uint8_t *in, size_t len, uint8_t *out,
                        size_t cap) {
  size_t i = 0u;
  size_t o = 0u;
  while (i + 1u < len) {
    uint32_t run = in[i];
    uint8_t val = in[i + 1u];
    i += 2u;
    for (uint32_t k = 0; k < run && o < cap; ++k)
      out[o++] = val;
  }
  return o;
}

size_t rle_encode_escape(const uint8_t *in, size_t len, uint8_t esc,
                         uint8_t *out, size_t cap) {
  size_t i = 0u;
  size_t o = 0u;
  while (i < len) {
    uint8_t val = in[i];
    size_t run = 1u;
    while (i + run < len && in[i + run] == val && run < 255u)
      ++run;
    if (run >= 3u || val == esc) {
      if (o + 3u > cap)
        break;
      out[o++] = esc;
      out[o++] = (uint8_t)run;
      out[o++] = val;
    } else {
      if (o + run > cap)
        break;
      for (size_t k = 0; k < run; ++k)
        out[o++] = val;
    }
    i += run;
  }
  return o;
}

size_t rle_decode_escape(const uint8_t *in, size_t len, uint8_t esc,
                         uint8_t *out, size_t cap) {
  size_t i = 0u;
  size_t o = 0u;
  while (i < len && o < cap) {
    if (in[i] == esc && i + 2u < len) {
      uint32_t run = in[i + 1u];
      uint8_t val = in[i + 2u];
      i += 3u;
      for (uint32_t k = 0; k < run && o < cap; ++k)
        out[o++] = val;
    } else {
      out[o++] = in[i++];
    }
  }
  return o;
}

size_t rle_encode_packbits(const uint8_t *in, size_t len, uint8_t *out,
                           size_t cap) {
  size_t i = 0u;
  size_t o = 0u;
  while (i < len) {
    size_t run = 1u;
    while (i + run < len && in[i + run] == in[i] && run < 128u)
      ++run;
    if (run >= 2u) {
      if (o + 2u > cap)
        break;
      out[o++] = (uint8_t)(256u - (run - 1u));
      out[o++] = in[i];
      i += run;
    } else {
      size_t lit = 1u;
      while (i + lit < len && lit < 128u &&
             !(i + lit + 1u < len && in[i + lit] == in[i + lit + 1u]))
        ++lit;
      if (o + 1u + lit > cap)
        break;
      out[o++] = (uint8_t)(lit - 1u);
      for (size_t k = 0; k < lit; ++k)
        out[o++] = in[i + k];
      i += lit;
    }
  }
  return o;
}

size_t rle_decode_packbits(const uint8_t *in, size_t len, uint8_t *out,
                           size_t cap) {
  size_t i = 0u;
  size_t o = 0u;
  while (i < len && o < cap) {
    uint8_t hdr = in[i++];
    if (hdr <= 127u) {
      size_t cnt = (size_t)hdr + 1u;
      for (size_t k = 0; k < cnt && i < len && o < cap; ++k)
        out[o++] = in[i++];
    } else if (hdr > 128u && i < len) {
      size_t cnt = (size_t)(257u - hdr);
      uint8_t val = in[i++];
      for (size_t k = 0; k < cnt && o < cap; ++k)
        out[o++] = val;
    }
  }
  return o;
}

size_t rle_encode_binary_bits(const uint8_t *in, size_t nbytes, uint8_t *out,
                              size_t cap) {
  uint32_t cur = 0u;
  uint32_t run = 0u;
  size_t o = 0u;
  for (size_t i = 0; i < nbytes; ++i) {
    for (int b = 7; b >= 0; --b) {
      uint32_t bit = ((uint32_t)in[i] >> (uint32_t)b) & 1u;
      if (bit == cur && run < 255u) {
        ++run;
      } else {
        if (o >= cap)
          return o;
        out[o++] = (uint8_t)run;
        if (bit == cur) {
          if (o >= cap)
            return o;
          out[o++] = 0u;
          run = 1u;
        } else {
          cur = bit;
          run = 1u;
        }
      }
    }
  }
  if (o < cap)
    out[o++] = (uint8_t)run;
  return o;
}

size_t rle_decode_binary_bits(const uint8_t *runs, size_t nruns, uint8_t *out,
                              size_t cap_bytes) {
  for (size_t i = 0; i < cap_bytes; ++i)
    out[i] = 0u;
  uint32_t cur = 0u;
  size_t bit_pos = 0u;
  size_t max_bits = cap_bytes * 8u;
  for (size_t i = 0; i < nruns; ++i) {
    for (uint32_t k = 0; k < runs[i] && bit_pos < max_bits; ++k) {
      if (cur != 0u)
        out[bit_pos >> 3u] |= (uint8_t)(1u << (7u - (bit_pos & 7u)));
      ++bit_pos;
    }
    cur ^= 1u;
  }
  return (bit_pos + 7u) >> 3u;
}

size_t rle_encoded_size_pairs(const uint8_t *in, size_t len) {
  size_t i = 0u;
  size_t bytes = 0u;
  while (i < len) {
    size_t run = 1u;
    while (i + run < len && in[i + run] == in[i] && run < 255u)
      ++run;
    bytes += 2u;
    i += run;
  }
  return bytes;
}

size_t rle_count_runs(const uint8_t *in, size_t len) {
  if (len == 0u)
    return 0u;
  size_t runs = 1u;
  for (size_t i = 1u; i < len; ++i) {
    if (in[i] != in[i - 1u])
      ++runs;
  }
  return runs;
}

size_t rle_max_run_len(const uint8_t *in, size_t len) {
  if (len == 0u)
    return 0u;
  const uint8_t *end = in + len;
  size_t best = 1u;
  size_t cur = 1u;
  for (const uint8_t *p = in + 1; p != end; ++p) {
    cur = (*p == *(p - 1)) ? cur + 1u : 1u;
    if (cur > best)
      best = cur;
  }
  return best;
}

int main(int argc, char **argv) {
  uint8_t src[64];
  uint8_t enc[160];
  uint8_t dec[64];
  uint8_t bits_enc[520];
  uint8_t bits_dec[64];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 64u; ++i)
    src[i] = (uint8_t)((seed + (uint32_t)(i / 3u)) & 0x0fu);
  uint32_t acc = 0u;
  size_t np = rle_encode_pairs(src, 64u, enc, 160u);
  acc ^= (uint32_t)rle_decode_pairs(enc, np, dec, 64u) ^ dec[17];
  size_t ne = rle_encode_escape(src, 64u, 0xffu, enc, 160u);
  acc ^= (uint32_t)rle_decode_escape(enc, ne, 0xffu, dec, 64u) ^ dec[31];
  size_t nb = rle_encode_packbits(src, 64u, enc, 160u);
  acc ^= (uint32_t)rle_decode_packbits(enc, nb, dec, 64u) ^ dec[47];
  size_t br = rle_encode_binary_bits(src, 16u, bits_enc, 520u);
  acc ^= (uint32_t)rle_decode_binary_bits(bits_enc, br, bits_dec, 16u) ^
         bits_dec[5];
  acc ^= (uint32_t)rle_encoded_size_pairs(src, 64u);
  acc ^= (uint32_t)rle_count_runs(src, 64u);
  acc ^= (uint32_t)rle_max_run_len(src, 64u);
  return (int)((acc ^ (uint32_t)(argv[0][0] == 0)) & 0x7fu);
}
