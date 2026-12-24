#include <stddef.h>
#include <stdint.h>

typedef struct {
  int16_t prefix;
  uint8_t symbol;
  uint8_t used;
} LzwEntry;

typedef struct {
  int16_t first_child;
  int16_t next_sibling;
  uint8_t symbol;
} LzwTrieNode;

// Contrasts dictionary lookup structures, fixed vs variable widths, and KwKwK decode.
void lzw_dict_init(LzwEntry *dict, size_t cap) {
  for (size_t i = 0; i < cap; ++i) {
    dict[i].prefix = -1;
    dict[i].symbol = i < 256u ? (uint8_t)i : 0u;
    dict[i].used = i < 256u ? 1u : 0u;
  }
}

int32_t lzw_lookup_linear(const LzwEntry *dict, size_t count, int16_t prefix,
                          uint8_t sym) {
  for (size_t i = 256u; i < count; ++i) {
    if (dict[i].used && dict[i].prefix == prefix && dict[i].symbol == sym)
      return (int32_t)i;
  }
  return -1;
}

int32_t lzw_lookup_open_hash(const LzwEntry *dict, const int16_t *table,
                             size_t mask, int16_t prefix, uint8_t sym) {
  uint32_t key = ((uint32_t)(uint16_t)prefix << 8u) | (uint32_t)sym;
  size_t slot = (size_t)((key * 2654435761u) >> 24u) & mask;
  for (size_t probe = 0; probe <= mask; ++probe) {
    int16_t idx = table[(slot + probe) & mask];
    if (idx < 0)
      return -1;
    if (dict[idx].prefix == prefix && dict[idx].symbol == sym)
      return (int32_t)idx;
  }
  return -1;
}

int32_t lzw_lookup_trie_child(const LzwTrieNode *nodes, int16_t prefix,
                              uint8_t sym) {
  int16_t cur = nodes[prefix].first_child;
  while (cur >= 0) {
    if (nodes[cur].symbol == sym)
      return (int32_t)cur;
    cur = nodes[cur].next_sibling;
  }
  return -1;
}

size_t lzw_encode_fixed_width(const uint8_t *src, size_t len, uint16_t *out,
                              size_t cap) {
  LzwEntry dict[320];
  lzw_dict_init(dict, 320u);
  size_t next = 256u;
  size_t op = 0;
  if (len == 0u)
    return 0u;
  int16_t cur = (int16_t)src[0];
  for (size_t i = 1u; i < len && op < cap; ++i) {
    int32_t hit = lzw_lookup_linear(dict, next, cur, src[i]);
    if (hit >= 0) {
      cur = (int16_t)hit;
    } else {
      out[op++] = (uint16_t)cur;
      if (next < 320u) {
        dict[next].prefix = cur;
        dict[next].symbol = src[i];
        dict[next].used = 1u;
        next++;
      }
      cur = (int16_t)src[i];
    }
  }
  if (op < cap)
    out[op++] = (uint16_t)cur;
  return op;
}

uint32_t lzw_code_bit_width(size_t next_code, uint32_t width) {
  while (width < 12u && next_code >= ((size_t)1u << width))
    width++;
  return width;
}

uint32_t lzw_encode_clear_reset(const uint8_t *src, size_t len, size_t limit) {
  LzwEntry dict[320];
  lzw_dict_init(dict, limit);
  size_t next = 256u;
  uint32_t resets = 0u;
  uint32_t acc = 0u;
  int16_t cur = len > 0u ? (int16_t)src[0] : 0;
  for (size_t i = 1u; i < len; ++i) {
    int32_t hit = lzw_lookup_linear(dict, next, cur, src[i]);
    if (hit >= 0) {
      cur = (int16_t)hit;
    } else {
      acc = (acc * 33u) ^ (uint32_t)(uint16_t)cur;
      if (next < limit) {
        dict[next++] = (LzwEntry){cur, src[i], 1u};
      } else {
        lzw_dict_init(dict, limit);
        next = 256u;
        resets++;
      }
      cur = (int16_t)src[i];
    }
  }
  return acc ^ (uint32_t)(uint16_t)cur ^ (resets << 4u);
}

size_t lzw_decode_stack_reverse(const LzwEntry *dict, uint16_t code,
                                uint8_t *out, size_t cap) {
  uint8_t stack[64];
  size_t sp = 0;
  int16_t cur = (int16_t)code;
  while (cur >= 0 && sp < 64u) {
    stack[sp++] = dict[cur].symbol;
    cur = dict[cur].prefix;
  }
  size_t written = 0;
  while (sp > 0u && written < cap)
    out[written++] = stack[--sp];
  return written;
}

size_t lzw_decode_kwkwk(const uint16_t *codes, size_t n, uint8_t *out,
                        size_t cap) {
  LzwEntry dict[320];
  lzw_dict_init(dict, 320u);
  if (n == 0u)
    return 0u;
  size_t next = 256u;
  uint16_t prev = codes[0];
  size_t op = lzw_decode_stack_reverse(dict, prev, out, cap);
  uint8_t first = out[0];
  for (size_t i = 1u; i < n && op < cap; ++i) {
    uint16_t code = codes[i];
    uint8_t buf[64];
    size_t len = 0;
    if (code < next) {
      len = lzw_decode_stack_reverse(dict, code, buf, 64u);
    } else {
      len = lzw_decode_stack_reverse(dict, prev, buf, 63u);
      buf[len++] = first;
    }
    first = buf[0];
    for (size_t j = 0; j < len && op < cap; ++j)
      out[op++] = buf[j];
    if (next < 320u)
      dict[next++] = (LzwEntry){(int16_t)prev, first, 1u};
    prev = code;
  }
  return op;
}

void lzw_pack_12bit_pair(uint16_t c0, uint16_t c1, uint8_t out[3]) {
  out[0] = (uint8_t)(c0 >> 4u);
  out[1] = (uint8_t)(((c0 & 0x0fu) << 4u) | ((c1 >> 8u) & 0x0fu));
  out[2] = (uint8_t)(c1 & 0xffu);
}

uint32_t lzw_unpack_12bit_pair(const uint8_t in[3], uint16_t *c0,
                               uint16_t *c1) {
  *c0 = (uint16_t)(((uint16_t)in[0] << 4u) | ((uint16_t)in[1] >> 4u));
  *c1 = (uint16_t)((((uint16_t)in[1] & 0x0fu) << 8u) | (uint16_t)in[2]);
  return (uint32_t)(*c0) ^ (uint32_t)(*c1);
}

int main(int argc, char **argv) {
  uint8_t src[48];
  uint16_t codes[48];
  uint8_t dec[64];
  LzwEntry dict[320];
  int16_t htab[64];
  LzwTrieNode nodes[260];
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 48; ++i)
    src[i] = (uint8_t)((seed + (uint32_t)(i % 4u)) & 3u);
  for (size_t i = 0; i < 64; ++i)
    htab[i] = -1;
  lzw_dict_init(dict, 320u);
  dict[256] = (LzwEntry){(int16_t)src[0], src[1], 1u};
  uint32_t key = ((uint32_t)src[0] << 8u) | (uint32_t)src[1];
  htab[(size_t)((key * 2654435761u) >> 24u) & 63u] = 256;
  for (size_t i = 0; i < 260; ++i)
    nodes[i] = (LzwTrieNode){-1, -1, 0u};
  nodes[src[0]].first_child = 256;
  nodes[256] = (LzwTrieNode){-1, -1, src[1]};
  int32_t h1 = lzw_lookup_linear(dict, 257u, (int16_t)src[0], src[1]);
  int32_t h2 = lzw_lookup_open_hash(dict, htab, 63u, (int16_t)src[0], src[1]);
  int32_t h3 = lzw_lookup_trie_child(nodes, (int16_t)src[0], src[1]);
  size_t nc = lzw_encode_fixed_width(src, 48u, codes, 48u);
  uint32_t bw = lzw_code_bit_width(256u + nc, 9u);
  uint32_t cr = lzw_encode_clear_reset(src, 48u, 270u);
  size_t dl = lzw_decode_stack_reverse(dict, 256u, dec, 64u);
  size_t dk = lzw_decode_kwkwk(codes, nc, dec, 64u);
  uint8_t packed[3];
  lzw_pack_12bit_pair(codes[0], nc > 1u ? codes[1] : 0u, packed);
  uint16_t u0 = 0, u1 = 0;
  uint32_t up = lzw_unpack_12bit_pair(packed, &u0, &u1);
  uint32_t sum = (uint32_t)(h1 ^ h2 ^ h3) ^ (uint32_t)(nc ^ dl ^ dk) ^ bw ^ cr ^
                 up ^ dec[0] ^ (uint32_t)(argv[0][0] == 0);
  return (int)(sum & 0x7fu);
}
