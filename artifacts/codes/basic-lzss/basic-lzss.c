#include <stddef.h>
#include <stdint.h>

// Contrasts flag-bit order, ring vs linear windows, and packed match bitfields.
uint32_t lzss_is_match_profitable(size_t match_len, size_t min_match) {
  return (uint32_t)(match_len >= min_match);
}

uint16_t lzss_pack_token_u16(uint16_t offset, uint16_t length,
                             uint16_t min_match) {
  uint16_t len_field = (uint16_t)((length - min_match) & 0x0fu);
  return (uint16_t)(((offset & 0x0fffu) << 4u) | len_field);
}

uint16_t lzss_unpack_offset(uint16_t packed) {
  return (uint16_t)(packed >> 4u);
}

uint16_t lzss_unpack_length(uint16_t packed, uint16_t min_match) {
  return (uint16_t)((packed & 0x0fu) + min_match);
}

size_t lzss_find_linear_window(const uint8_t *buf, size_t len, size_t pos,
                               size_t win, uint16_t *out_off) {
  size_t start = pos > win ? pos - win : 0u;
  size_t best_len = 0;
  size_t best_off = 0;
  size_t max_len = len - pos;
  if (max_len > 18u)
    max_len = 18u;
  for (size_t i = start; i < pos; ++i) {
    size_t ml = 0;
    while (ml < max_len && buf[i + ml] == buf[pos + ml])
      ml++;
    if (ml > best_len) {
      best_len = ml;
      best_off = pos - i;
    }
  }
  *out_off = (uint16_t)best_off;
  return best_len;
}

size_t lzss_find_ring_window(const uint8_t *ring, size_t win_mask,
                             size_t pos_idx, const uint8_t *src, size_t remain,
                             uint16_t *out_off) {
  size_t best_len = 0;
  size_t best_off = 0;
  size_t limit = remain > 18u ? 18u : remain;
  for (size_t d = 1u; d <= win_mask; ++d) {
    size_t base = (pos_idx - d) & win_mask;
    size_t ml = 0;
    while (ml < limit && ring[(base + ml) & win_mask] == src[ml])
      ml++;
    if (ml > best_len) {
      best_len = ml;
      best_off = d;
    }
  }
  *out_off = (uint16_t)best_off;
  return best_len;
}

size_t lzss_encode_flag_lsb(const uint8_t *src, size_t len, uint8_t *out,
                            size_t cap) {
  size_t pos = 0;
  size_t op = 0;
  while (pos < len && op + 1u < cap) {
    size_t flag_pos = op++;
    uint8_t flags = 0u;
    for (uint32_t bit = 0u; bit < 8u && pos < len; ++bit) {
      uint16_t off = 0u;
      size_t ml = lzss_find_linear_window(src, len, pos, 32u, &off);
      if (lzss_is_match_profitable(ml, 3u) && op + 2u <= cap) {
        uint16_t pk = lzss_pack_token_u16(off, (uint16_t)ml, 3u);
        out[op++] = (uint8_t)(pk >> 8u);
        out[op++] = (uint8_t)(pk & 0xffu);
        pos += ml;
      } else if (op < cap) {
        flags = (uint8_t)(flags | (uint8_t)(1u << bit));
        out[op++] = src[pos++];
      }
    }
    out[flag_pos] = flags;
  }
  return op;
}

size_t lzss_encode_flag_msb(const uint8_t *src, size_t len, uint8_t *out,
                            size_t cap) {
  size_t pos = 0;
  size_t op = 0;
  while (pos < len && op + 1u < cap) {
    size_t flag_pos = op++;
    uint8_t flags = 0u;
    for (uint32_t bit = 0u; bit < 8u && pos < len; ++bit) {
      uint16_t off = 0u;
      size_t ml = lzss_find_linear_window(src, len, pos, 32u, &off);
      if (lzss_is_match_profitable(ml, 3u) && op + 2u <= cap) {
        uint16_t pk = lzss_pack_token_u16(off, (uint16_t)ml, 3u);
        out[op++] = (uint8_t)(pk >> 8u);
        out[op++] = (uint8_t)(pk & 0xffu);
        pos += ml;
      } else if (op < cap) {
        flags = (uint8_t)(flags | (uint8_t)(0x80u >> bit));
        out[op++] = src[pos++];
      }
    }
    out[flag_pos] = flags;
  }
  return op;
}

size_t lzss_decode_flag_lsb(const uint8_t *in, size_t in_len, uint8_t *dst,
                            size_t cap) {
  size_t ip = 0;
  size_t op = 0;
  while (ip < in_len && op < cap) {
    uint8_t flags = in[ip++];
    for (uint32_t bit = 0u; bit < 8u && ip < in_len && op < cap; ++bit) {
      if ((flags & (1u << bit)) != 0u) {
        dst[op++] = in[ip++];
      } else if (ip + 1u < in_len) {
        uint16_t pk =
            (uint16_t)(((uint16_t)in[ip] << 8u) | (uint16_t)in[ip + 1u]);
        ip += 2u;
        uint16_t off = lzss_unpack_offset(pk);
        uint16_t ml = lzss_unpack_length(pk, 3u);
        for (uint16_t j = 0; j < ml && op < cap; ++j) {
          dst[op] = (off > 0u && off <= op) ? dst[op - off] : 0u;
          op++;
        }
      }
    }
  }
  return op;
}

size_t lzss_decode_flag_msb(const uint8_t *in, size_t in_len, uint8_t *dst,
                            size_t cap) {
  size_t ip = 0;
  size_t op = 0;
  while (ip < in_len && op < cap) {
    uint8_t flags = in[ip++];
    for (uint32_t bit = 0u; bit < 8u && ip < in_len && op < cap; ++bit) {
      if ((flags & (0x80u >> bit)) != 0u) {
        dst[op++] = in[ip++];
      } else if (ip + 1u < in_len) {
        uint16_t pk =
            (uint16_t)(((uint16_t)in[ip] << 8u) | (uint16_t)in[ip + 1u]);
        ip += 2u;
        uint16_t off = lzss_unpack_offset(pk);
        uint16_t ml = lzss_unpack_length(pk, 3u);
        for (uint16_t j = 0; j < ml && op < cap; ++j) {
          dst[op] = (off > 0u && off <= op) ? dst[op - off] : 0u;
          op++;
        }
      }
    }
  }
  return op;
}

uint32_t lzss_estimate_ratio_q8(size_t raw_len, size_t coded_len) {
  if (raw_len == 0u)
    return 0u;
  return (uint32_t)(((uint64_t)coded_len << 8u) / raw_len);
}

int main(int argc, char **argv) {
  uint8_t src[48];
  uint8_t ring[32];
  uint8_t enc1[96];
  uint8_t enc2[96];
  uint8_t dec1[64];
  uint8_t dec2[64];
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 48; ++i)
    src[i] = (uint8_t)((seed + (uint32_t)(i % 6u)) & 0x1fu);
  for (size_t i = 0; i < 32; ++i)
    ring[i] = src[i];
  uint16_t off1 = 0, off2 = 0;
  size_t l1 = lzss_find_linear_window(src, 48u, 18u, 32u, &off1);
  size_t l2 = lzss_find_ring_window(ring, 31u, 18u, src + 18u, 30u, &off2);
  uint16_t pk = lzss_pack_token_u16(off1, (uint16_t)(l1 >= 3u ? l1 : 3u), 3u);
  uint16_t uoff = lzss_unpack_offset(pk);
  uint16_t ulen = lzss_unpack_length(pk, 3u);
  uint32_t prof = lzss_is_match_profitable(l1, 3u);
  size_t n1 = lzss_encode_flag_lsb(src, 48u, enc1, 96u);
  size_t n2 = lzss_encode_flag_msb(src, 48u, enc2, 96u);
  size_t d1 = lzss_decode_flag_lsb(enc1, n1, dec1, 64u);
  size_t d2 = lzss_decode_flag_msb(enc2, n2, dec2, 64u);
  uint32_t r1 = lzss_estimate_ratio_q8(48u, n1);
  uint32_t sum = (uint32_t)(l1 ^ l2 ^ n1 ^ n2 ^ d1 ^ d2) ^ off2 ^ uoff ^ ulen ^
                 prof ^ r1 ^ dec1[0] ^ dec2[0] ^ (uint32_t)(argv[0][0] == 0);
  return (int)(sum & 0x7fu);
}
