#include <stddef.h>
#include <stdint.h>

typedef struct {
  uint32_t code;
  uint32_t len;
} SfCode;

typedef struct {
  int32_t next[2];
  int32_t sym;
} SfTrieNode;

typedef struct {
  size_t lo;
  size_t hi;
  uint32_t code;
  uint32_t len;
} SfRange;

// Contrasts best-balance vs half-sum splits, recursion vs stack, and trie decode.
void sf_count_freq(const uint8_t *in, size_t len, uint32_t freq[16]) {
  for (size_t i = 0; i < 16u; ++i)
    freq[i] = 0u;
  for (size_t i = 0; i < len; ++i)
    ++freq[in[i] & 0xfu];
}

size_t sf_sort_desc(const uint32_t freq[16], uint8_t order[16]) {
  size_t n = 0u;
  for (size_t s = 0; s < 16u; ++s) {
    if (freq[s] > 0u)
      order[n++] = (uint8_t)s;
  }
  for (size_t i = 1u; i < n; ++i) {
    uint8_t key = order[i];
    size_t j = i;
    while (j > 0u && (freq[order[j - 1u]] < freq[key] ||
                      (freq[order[j - 1u]] == freq[key] &&
                       order[j - 1u] > key))) {
      order[j] = order[j - 1u];
      --j;
    }
    order[j] = key;
  }
  return n;
}

size_t sf_find_split_balance(const uint32_t freq[16], const uint8_t order[16],
                             size_t lo, size_t hi) {
  uint32_t total = 0u;
  for (size_t i = lo; i < hi; ++i)
    total += freq[order[i]];
  uint32_t left = 0u;
  uint32_t best_diff = total;
  size_t split = lo + 1u;
  for (size_t i = lo; i + 1u < hi; ++i) {
    left += freq[order[i]];
    uint32_t right = total - left;
    uint32_t diff = left > right ? left - right : right - left;
    if (diff < best_diff) {
      best_diff = diff;
      split = i + 1u;
    }
  }
  return split;
}

size_t sf_find_split_half(const uint32_t freq[16], const uint8_t order[16],
                          size_t lo, size_t hi) {
  uint32_t total = 0u;
  for (size_t i = lo; i < hi; ++i)
    total += freq[order[i]];
  uint32_t half = total >> 1u;
  uint32_t left = 0u;
  for (size_t i = lo; i + 1u < hi; ++i) {
    left += freq[order[i]];
    if (left >= half)
      return i + 1u;
  }
  return lo + 1u;
}

void sf_assign_rec(const uint32_t freq[16], const uint8_t order[16], size_t lo,
                   size_t hi, uint32_t code, uint32_t len, SfCode out[16]) {
  if (lo >= hi)
    return;
  if (hi - lo == 1u) {
    out[order[lo]].code = code;
    out[order[lo]].len = len == 0u ? 1u : len;
    return;
  }
  size_t mid = sf_find_split_balance(freq, order, lo, hi);
  sf_assign_rec(freq, order, lo, mid, code << 1u, len + 1u, out);
  sf_assign_rec(freq, order, mid, hi, (code << 1u) | 1u, len + 1u, out);
}

void sf_assign_iter(const uint32_t freq[16], const uint8_t order[16], size_t n,
                    SfCode out[16]) {
  SfRange stack[32];
  size_t top = 0u;
  if (n == 0u)
    return;
  stack[top].lo = 0u;
  stack[top].hi = n;
  stack[top].code = 0u;
  stack[top].len = 0u;
  ++top;
  while (top > 0u) {
    SfRange r = stack[--top];
    if (r.hi - r.lo == 1u) {
      out[order[r.lo]].code = r.code;
      out[order[r.lo]].len = r.len == 0u ? 1u : r.len;
      continue;
    }
    size_t mid = sf_find_split_half(freq, order, r.lo, r.hi);
    stack[top].lo = mid;
    stack[top].hi = r.hi;
    stack[top].code = (r.code << 1u) | 1u;
    stack[top].len = r.len + 1u;
    ++top;
    stack[top].lo = r.lo;
    stack[top].hi = mid;
    stack[top].code = r.code << 1u;
    stack[top].len = r.len + 1u;
    ++top;
  }
}

size_t sf_encode_stream(const uint8_t *in, size_t len, const SfCode codes[16],
                        uint8_t *out, size_t cap_bytes) {
  for (size_t i = 0; i < cap_bytes; ++i)
    out[i] = 0u;
  size_t bit_pos = 0u;
  size_t cap_bits = cap_bytes * 8u;
  for (size_t i = 0; i < len; ++i) {
    SfCode sc = codes[in[i] & 0xfu];
    for (int b = (int)sc.len - 1; b >= 0 && bit_pos < cap_bits; --b) {
      if (((sc.code >> (uint32_t)b) & 1u) != 0u)
        out[bit_pos >> 3u] |= (uint8_t)(1u << (7u - (bit_pos & 7u)));
      ++bit_pos;
    }
  }
  return bit_pos;
}

size_t sf_decode_linear(const uint8_t *in, size_t total_bits,
                        const SfCode codes[16], uint8_t *out, size_t max_len) {
  size_t bit_pos = 0u;
  size_t count = 0u;
  while (bit_pos < total_bits && count < max_len) {
    uint32_t acc = 0u;
    uint32_t len = 0u;
    int32_t found = -1;
    while (bit_pos < total_bits && len < 16u && found < 0) {
      uint32_t bit = ((uint32_t)in[bit_pos >> 3u] >> (7u - (bit_pos & 7u))) &
                     1u;
      ++bit_pos;
      acc = (acc << 1u) | bit;
      ++len;
      for (size_t s = 0; s < 16u; ++s) {
        if (codes[s].len == len && codes[s].code == acc) {
          found = (int32_t)s;
          break;
        }
      }
    }
    if (found >= 0)
      out[count++] = (uint8_t)found;
  }
  return count;
}

size_t sf_build_trie(const SfCode codes[16], SfTrieNode trie[64]) {
  size_t used = 1u;
  trie[0].next[0] = -1;
  trie[0].next[1] = -1;
  trie[0].sym = -1;
  for (size_t s = 0; s < 16u; ++s) {
    if (codes[s].len == 0u)
      continue;
    int32_t cur = 0;
    for (int b = (int)codes[s].len - 1; b >= 0; --b) {
      uint32_t bit = (codes[s].code >> (uint32_t)b) & 1u;
      if (trie[cur].next[bit] < 0) {
        trie[used].next[0] = -1;
        trie[used].next[1] = -1;
        trie[used].sym = -1;
        trie[cur].next[bit] = (int32_t)used;
        ++used;
      }
      cur = trie[cur].next[bit];
    }
    trie[cur].sym = (int32_t)s;
  }
  return used;
}

size_t sf_decode_trie(const uint8_t *in, size_t total_bits,
                      const SfTrieNode trie[64], uint8_t *out, size_t max_len) {
  size_t bit_pos = 0u;
  size_t count = 0u;
  while (bit_pos < total_bits && count < max_len) {
    int32_t cur = 0;
    while (cur >= 0 && trie[cur].sym < 0 && bit_pos < total_bits) {
      uint32_t bit = ((uint32_t)in[bit_pos >> 3u] >> (7u - (bit_pos & 7u))) &
                     1u;
      ++bit_pos;
      cur = trie[cur].next[bit];
    }
    if (cur >= 0 && trie[cur].sym >= 0)
      out[count++] = (uint8_t)trie[cur].sym;
    else
      break;
  }
  return count;
}

size_t sf_weighted_length(const uint32_t freq[16], const SfCode codes[16]) {
  size_t total = 0u;
  for (size_t s = 0; s < 16u; ++s)
    total += (size_t)freq[s] * codes[s].len;
  return total;
}

int main(int argc, char **argv) {
  uint8_t src[64];
  uint32_t freq[16];
  uint8_t order[16];
  SfCode crec[16];
  SfCode citer[16];
  SfTrieNode trie[64];
  uint8_t enc[64];
  uint8_t dec[64];
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 64u; ++i)
    src[i] = (uint8_t)(((seed + (uint32_t)i * 5u) % 13u) & 0x0fu);
  for (size_t s = 0; s < 16u; ++s) {
    crec[s].code = 0u;
    crec[s].len = 0u;
    citer[s].code = 0u;
    citer[s].len = 0u;
  }
  sf_count_freq(src, 64u, freq);
  size_t n = sf_sort_desc(freq, order);
  sf_assign_rec(freq, order, 0u, n, 0u, 0u, crec);
  sf_assign_iter(freq, order, n, citer);
  size_t bits1 = sf_encode_stream(src, 64u, crec, enc, 64u);
  size_t d1 = sf_decode_linear(enc, bits1, crec, dec, 64u);
  size_t bits2 = sf_encode_stream(src, 64u, citer, enc, 64u);
  size_t tnodes = sf_build_trie(citer, trie);
  size_t d2 = sf_decode_trie(enc, bits2, trie, dec, 64u);
  uint32_t acc = (uint32_t)(n ^ bits1 ^ bits2 ^ d1 ^ d2 ^ tnodes) ^ dec[13];
  acc ^= (uint32_t)sf_weighted_length(freq, crec);
  acc ^= (uint32_t)sf_weighted_length(freq, citer);
  return (int)((acc ^ (uint32_t)(argv[0][0] == 0)) & 0x7fu);
}
