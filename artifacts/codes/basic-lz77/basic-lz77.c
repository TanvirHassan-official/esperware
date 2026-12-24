#include <stddef.h>
#include <stdint.h>

typedef struct {
  uint16_t offset;
  uint16_t length;
  uint8_t next;
} Lz77Token;

// Contrasts match-length loops, window search strategies, greedy vs lazy, and overlap copy.
size_t lz77_match_len_byte(const uint8_t *buf, size_t a, size_t b, size_t limit) {
  size_t len = 0;
  while (len < limit && buf[a + len] == buf[b + len])
    len++;
  return len;
}

size_t lz77_match_len_unrolled4(const uint8_t *buf, size_t a, size_t b,
                                size_t limit) {
  size_t len = 0;
  while (len + 4u <= limit) {
    if (buf[a + len] != buf[b + len])
      return len;
    if (buf[a + len + 1u] != buf[b + len + 1u])
      return len + 1u;
    if (buf[a + len + 2u] != buf[b + len + 2u])
      return len + 2u;
    if (buf[a + len + 3u] != buf[b + len + 3u])
      return len + 3u;
    len += 4u;
  }
  while (len < limit && buf[a + len] == buf[b + len])
    len++;
  return len;
}

Lz77Token lz77_find_brute_forward(const uint8_t *buf, size_t len, size_t pos,
                                  size_t win) {
  size_t start = pos > win ? pos - win : 0u;
  size_t best_len = 0;
  size_t best_off = 0;
  size_t max_len = len - pos;
  for (size_t i = start; i < pos; ++i) {
    size_t ml = lz77_match_len_byte(buf, i, pos, max_len);
    if (ml > best_len) {
      best_len = ml;
      best_off = pos - i;
    }
  }
  uint8_t next = (pos + best_len < len) ? buf[pos + best_len] : 0u;
  return (Lz77Token){(uint16_t)best_off, (uint16_t)best_len, next};
}

Lz77Token lz77_find_brute_reverse(const uint8_t *buf, size_t len, size_t pos,
                                  size_t win) {
  size_t start = pos > win ? pos - win : 0u;
  size_t best_len = 0;
  size_t best_off = 0;
  size_t max_len = len - pos;
  for (size_t i = pos; i > start; --i) {
    size_t cand = i - 1u;
    size_t ml = lz77_match_len_unrolled4(buf, cand, pos, max_len);
    if (ml > best_len) {
      best_len = ml;
      best_off = pos - cand;
    }
  }
  uint8_t next = (pos + best_len < len) ? buf[pos + best_len] : 0u;
  return (Lz77Token){(uint16_t)best_off, (uint16_t)best_len, next};
}

static uint32_t lz77_hash3(const uint8_t *buf, size_t pos) {
  uint32_t v = ((uint32_t)buf[pos] << 16u) | ((uint32_t)buf[pos + 1u] << 8u) |
               (uint32_t)buf[pos + 2u];
  return (v * 2654435761u) >> 26u;
}

Lz77Token lz77_find_hash_single(const uint8_t *buf, size_t len, size_t pos,
                                int16_t *head) {
  size_t best_len = 0;
  size_t best_off = 0;
  if (pos + 3u <= len) {
    uint32_t h = lz77_hash3(buf, pos);
    int16_t cand = head[h];
    head[h] = (int16_t)pos;
    if (cand >= 0) {
      best_len = lz77_match_len_byte(buf, (size_t)cand, pos, len - pos);
      best_off = pos - (size_t)cand;
    }
  }
  uint8_t next = (pos + best_len < len) ? buf[pos + best_len] : 0u;
  return (Lz77Token){(uint16_t)best_off, (uint16_t)best_len, next};
}

Lz77Token lz77_find_hash_chain(const uint8_t *buf, size_t len, size_t pos,
                               int16_t *head, int16_t *prev, size_t max_steps) {
  size_t best_len = 0;
  size_t best_off = 0;
  if (pos + 3u <= len) {
    uint32_t h = lz77_hash3(buf, pos);
    int16_t cand = head[h];
    prev[pos] = cand;
    head[h] = (int16_t)pos;
    for (size_t s = 0; s < max_steps && cand >= 0; ++s) {
      size_t ml = lz77_match_len_byte(buf, (size_t)cand, pos, len - pos);
      if (ml > best_len) {
        best_len = ml;
        best_off = pos - (size_t)cand;
      }
      cand = prev[(size_t)cand];
    }
  }
  uint8_t next = (pos + best_len < len) ? buf[pos + best_len] : 0u;
  return (Lz77Token){(uint16_t)best_off, (uint16_t)best_len, next};
}

size_t lz77_encode_greedy(const uint8_t *buf, size_t len, size_t win,
                          Lz77Token *out, size_t cap) {
  size_t pos = 0;
  size_t count = 0;
  while (pos < len && count < cap) {
    Lz77Token t = lz77_find_brute_forward(buf, len, pos, win);
    out[count++] = t;
    pos += (size_t)t.length + 1u;
  }
  return count;
}

size_t lz77_encode_lazy(const uint8_t *buf, size_t len, size_t win,
                        Lz77Token *out, size_t cap) {
  size_t pos = 0;
  size_t count = 0;
  while (pos < len && count < cap) {
    Lz77Token cur = lz77_find_brute_reverse(buf, len, pos, win);
    if (cur.length >= 2u && pos + 1u < len) {
      Lz77Token nxt = lz77_find_brute_reverse(buf, len, pos + 1u, win);
      if (nxt.length > cur.length + 1u)
        cur = (Lz77Token){0u, 0u, buf[pos]};
    }
    out[count++] = cur;
    pos += (size_t)cur.length + 1u;
  }
  return count;
}

size_t lz77_decode_byte_copy(const Lz77Token *toks, size_t n, uint8_t *dst,
                             size_t cap) {
  size_t pos = 0;
  for (size_t i = 0; i < n && pos < cap; ++i) {
    size_t len = toks[i].length;
    size_t off = toks[i].offset;
    for (size_t j = 0; j < len && pos < cap; ++j) {
      dst[pos] = (off > 0u && off <= pos) ? dst[pos - off] : 0u;
      pos++;
    }
    if (pos < cap)
      dst[pos++] = toks[i].next;
  }
  return pos;
}

size_t lz77_decode_overlap_rle(const Lz77Token *toks, size_t n, uint8_t *dst,
                               size_t cap) {
  size_t pos = 0;
  for (size_t i = 0; i < n && pos < cap; ++i) {
    size_t len = toks[i].length;
    size_t off = toks[i].offset;
    if (off == 1u && pos > 0u) {
      uint8_t fill = dst[pos - 1u];
      for (size_t j = 0; j < len && pos < cap; ++j)
        dst[pos++] = fill;
    } else {
      for (size_t j = 0; j < len && pos < cap; ++j) {
        dst[pos] = (off > 0u && off <= pos) ? dst[pos - off] : 0u;
        pos++;
      }
    }
    if (pos < cap)
      dst[pos++] = toks[i].next;
  }
  return pos;
}

uint32_t lz77_token_checksum(const Lz77Token *toks, size_t n) {
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < n; ++i) {
    h = (h ^ toks[i].offset) * 16777619u;
    h = (h ^ toks[i].length) * 16777619u;
    h = (h ^ toks[i].next) * 16777619u;
  }
  return h;
}

int main(int argc, char **argv) {
  uint8_t src[48];
  uint8_t dst1[64];
  uint8_t dst2[64];
  Lz77Token tok1[48];
  Lz77Token tok2[48];
  int16_t head[64];
  int16_t prev[48];
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 48; ++i) {
    src[i] = (uint8_t)((seed + (uint32_t)(i % 7u)) & 0x0fu);
    prev[i] = -1;
  }
  for (size_t i = 0; i < 64; ++i)
    head[i] = -1;
  size_t m1 = lz77_match_len_byte(src, 0u, 7u, 16u);
  size_t m2 = lz77_match_len_unrolled4(src, 0u, 7u, 16u);
  Lz77Token tf = lz77_find_brute_forward(src, 48u, 14u, 16u);
  Lz77Token tr = lz77_find_brute_reverse(src, 48u, 14u, 16u);
  Lz77Token th = lz77_find_hash_single(src, 48u, 7u, head);
  Lz77Token tc = lz77_find_hash_chain(src, 48u, 14u, head, prev, 8u);
  size_t n1 = lz77_encode_greedy(src, 48u, 16u, tok1, 48u);
  size_t n2 = lz77_encode_lazy(src, 48u, 16u, tok2, 48u);
  size_t d1 = lz77_decode_byte_copy(tok1, n1, dst1, 64u);
  size_t d2 = lz77_decode_overlap_rle(tok2, n2, dst2, 64u);
  uint32_t c1 = lz77_token_checksum(tok1, n1);
  uint32_t c2 = lz77_token_checksum(tok2, n2);
  uint32_t sum = (uint32_t)(m1 ^ m2 ^ d1 ^ d2) ^ tf.offset ^ tr.length ^
                 th.next ^ tc.offset ^ c1 ^ c2 ^ dst1[0] ^ dst2[0] ^
                 (uint32_t)(argv[0][0] == 0);
  return (int)(sum & 0x7fu);
}
