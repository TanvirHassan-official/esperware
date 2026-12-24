#include <stddef.h>
#include <stdint.h>

typedef struct {
  uint32_t freq;
  int32_t left;
  int32_t right;
  int32_t sym;
} HuffNode;

typedef struct {
  uint32_t code;
  uint32_t len;
} HuffCode;

// Contrasts scan vs min-heap build, recursive vs stack walk, and canonical decode.
void huff_count_freq(const uint8_t *in, size_t len, uint32_t freq[16]) {
  for (size_t i = 0; i < 16u; ++i)
    freq[i] = 0u;
  for (size_t i = 0; i < len; ++i)
    ++freq[in[i] & 0xfu];
}

int32_t huff_build_scan(const uint32_t freq[16], HuffNode nodes[32],
                        size_t *out_count) {
  uint8_t active[32];
  size_t n = 0u;
  for (size_t s = 0; s < 16u; ++s) {
    if (freq[s] > 0u) {
      nodes[n].freq = freq[s];
      nodes[n].left = -1;
      nodes[n].right = -1;
      nodes[n].sym = (int32_t)s;
      active[n] = 1u;
      ++n;
    }
  }
  size_t rem = n;
  while (rem > 1u) {
    size_t m1 = n, m2 = n;
    for (size_t i = 0; i < n; ++i) {
      if (active[i] == 0u)
        continue;
      if (m1 == n || nodes[i].freq < nodes[m1].freq) {
        m2 = m1;
        m1 = i;
      } else if (m2 == n || nodes[i].freq < nodes[m2].freq) {
        m2 = i;
      }
    }
    active[m1] = 0u;
    active[m2] = 0u;
    nodes[n].freq = nodes[m1].freq + nodes[m2].freq;
    nodes[n].left = (int32_t)m1;
    nodes[n].right = (int32_t)m2;
    nodes[n].sym = -1;
    active[n] = 1u;
    ++n;
    --rem;
  }
  *out_count = n;
  return n > 0u ? (int32_t)(n - 1u) : -1;
}

static void heap_push(const HuffNode nodes[32], size_t heap[32], size_t *hsize,
                      size_t idx) {
  size_t i = (*hsize)++;
  heap[i] = idx;
  while (i > 0u) {
    size_t p = (i - 1u) >> 1u;
    if (nodes[heap[p]].freq <= nodes[heap[i]].freq)
      break;
    size_t tmp = heap[p];
    heap[p] = heap[i];
    heap[i] = tmp;
    i = p;
  }
}

static size_t heap_pop(const HuffNode nodes[32], size_t heap[32],
                       size_t *hsize) {
  size_t res = heap[0];
  size_t last = heap[--(*hsize)];
  size_t i = 0u;
  while (i * 2u + 1u < *hsize) {
    size_t c = i * 2u + 1u;
    if (c + 1u < *hsize && nodes[heap[c + 1u]].freq < nodes[heap[c]].freq)
      ++c;
    if (nodes[last].freq <= nodes[heap[c]].freq)
      break;
    heap[i] = heap[c];
    i = c;
  }
  if (*hsize > 0u)
    heap[i] = last;
  return res;
}

int32_t huff_build_heap(const uint32_t freq[16], HuffNode nodes[32],
                        size_t *out_count) {
  size_t heap[32];
  size_t hsize = 0u;
  size_t n = 0u;
  for (size_t s = 0; s < 16u; ++s) {
    if (freq[s] > 0u) {
      nodes[n].freq = freq[s];
      nodes[n].left = -1;
      nodes[n].right = -1;
      nodes[n].sym = (int32_t)s;
      heap_push(nodes, heap, &hsize, n);
      ++n;
    }
  }
  while (hsize > 1u) {
    size_t a = heap_pop(nodes, heap, &hsize);
    size_t b = heap_pop(nodes, heap, &hsize);
    nodes[n].freq = nodes[a].freq + nodes[b].freq;
    nodes[n].left = (int32_t)a;
    nodes[n].right = (int32_t)b;
    nodes[n].sym = -1;
    heap_push(nodes, heap, &hsize, n);
    ++n;
  }
  *out_count = n;
  return hsize == 1u ? (int32_t)heap[0] : -1;
}

void huff_extract_codes_rec(const HuffNode nodes[32], int32_t idx,
                            uint32_t code, uint32_t len, HuffCode out[16]) {
  if (idx < 0)
    return;
  if (nodes[idx].sym >= 0) {
    out[nodes[idx].sym].code = code;
    out[nodes[idx].sym].len = len == 0u ? 1u : len;
    return;
  }
  huff_extract_codes_rec(nodes, nodes[idx].left, code << 1u, len + 1u, out);
  huff_extract_codes_rec(nodes, nodes[idx].right, (code << 1u) | 1u, len + 1u,
                         out);
}

void huff_extract_codes_stack(const HuffNode nodes[32], int32_t root,
                              HuffCode out[16]) {
  int32_t st_idx[32];
  uint32_t st_code[32];
  uint32_t st_len[32];
  size_t top = 0u;
  if (root < 0)
    return;
  st_idx[top] = root;
  st_code[top] = 0u;
  st_len[top] = 0u;
  ++top;
  while (top > 0u) {
    --top;
    int32_t idx = st_idx[top];
    uint32_t code = st_code[top];
    uint32_t len = st_len[top];
    if (nodes[idx].sym >= 0) {
      out[nodes[idx].sym].code = code;
      out[nodes[idx].sym].len = len == 0u ? 1u : len;
    } else {
      st_idx[top] = nodes[idx].right;
      st_code[top] = (code << 1u) | 1u;
      st_len[top] = len + 1u;
      ++top;
      st_idx[top] = nodes[idx].left;
      st_code[top] = code << 1u;
      st_len[top] = len + 1u;
      ++top;
    }
  }
}

void huff_build_canonical(const HuffCode src[16], HuffCode canon[16],
                          uint32_t first_code[17], uint32_t len_count[17],
                          uint8_t ordered_syms[16], size_t *out_syms) {
  for (size_t i = 0; i < 17u; ++i) {
    len_count[i] = 0u;
    first_code[i] = 0u;
  }
  size_t ns = 0u;
  for (size_t s = 0; s < 16u; ++s) {
    canon[s].code = 0u;
    canon[s].len = src[s].len;
    if (src[s].len > 0u && src[s].len <= 16u) {
      ++len_count[src[s].len];
      ordered_syms[ns++] = (uint8_t)s;
    }
  }
  for (size_t i = 1u; i < ns; ++i) {
    uint8_t key = ordered_syms[i];
    size_t j = i;
    while (j > 0u && (src[ordered_syms[j - 1u]].len > src[key].len ||
                      (src[ordered_syms[j - 1u]].len == src[key].len &&
                       ordered_syms[j - 1u] > key))) {
      ordered_syms[j] = ordered_syms[j - 1u];
      --j;
    }
    ordered_syms[j] = key;
  }
  uint32_t code = 0u;
  for (uint32_t l = 1u; l <= 16u; ++l) {
    first_code[l] = code;
    code = (code + len_count[l]) << 1u;
  }
  uint32_t next_code[17];
  for (size_t i = 0; i < 17u; ++i)
    next_code[i] = first_code[i];
  for (size_t i = 0; i < ns; ++i) {
    uint8_t s = ordered_syms[i];
    canon[s].code = next_code[canon[s].len]++;
  }
  *out_syms = ns;
}

size_t huff_encode_stream(const uint8_t *in, size_t len,
                          const HuffCode codes[16], uint8_t *out,
                          size_t cap_bytes) {
  for (size_t i = 0; i < cap_bytes; ++i)
    out[i] = 0u;
  size_t bit_pos = 0u;
  size_t cap_bits = cap_bytes * 8u;
  for (size_t i = 0; i < len; ++i) {
    HuffCode hc = codes[in[i] & 0xfu];
    for (int b = (int)hc.len - 1; b >= 0 && bit_pos < cap_bits; --b) {
      if (((hc.code >> (uint32_t)b) & 1u) != 0u)
        out[bit_pos >> 3u] |= (uint8_t)(1u << (7u - (bit_pos & 7u)));
      ++bit_pos;
    }
  }
  return bit_pos;
}

size_t huff_decode_tree(const uint8_t *in, size_t total_bits,
                        const HuffNode nodes[32], int32_t root, uint8_t *out,
                        size_t max_len) {
  size_t bit_pos = 0u;
  size_t count = 0u;
  while (bit_pos < total_bits && count < max_len && root >= 0) {
    int32_t cur = root;
    while (nodes[cur].sym < 0 && bit_pos < total_bits) {
      uint32_t bit = ((uint32_t)in[bit_pos >> 3u] >> (7u - (bit_pos & 7u))) &
                     1u;
      ++bit_pos;
      cur = bit == 0u ? nodes[cur].left : nodes[cur].right;
    }
    if (nodes[cur].sym >= 0)
      out[count++] = (uint8_t)nodes[cur].sym;
  }
  return count;
}

size_t huff_decode_canonical(const uint8_t *in, size_t total_bits,
                             const uint32_t first_code[17],
                             const uint32_t len_count[17],
                             const uint8_t ordered_syms[16], uint8_t *out,
                             size_t max_len) {
  size_t bit_pos = 0u;
  size_t count = 0u;
  while (bit_pos < total_bits && count < max_len) {
    uint32_t code = 0u;
    size_t offset = 0u;
    for (uint32_t l = 1u; l <= 16u && bit_pos < total_bits; ++l) {
      uint32_t bit = ((uint32_t)in[bit_pos >> 3u] >> (7u - (bit_pos & 7u))) &
                     1u;
      ++bit_pos;
      code = (code << 1u) | bit;
      if (len_count[l] > 0u && code >= first_code[l] &&
          code - first_code[l] < len_count[l]) {
        out[count++] = ordered_syms[offset + (code - first_code[l])];
        break;
      }
      offset += len_count[l];
    }
  }
  return count;
}

size_t huff_total_bits(const uint32_t freq[16], const HuffCode codes[16]) {
  size_t total = 0u;
  for (size_t s = 0; s < 16u; ++s)
    total += (size_t)freq[s] * codes[s].len;
  return total;
}

uint32_t huff_max_length(const HuffCode codes[16]) {
  uint32_t mx = 0u;
  for (size_t s = 0; s < 16u; ++s) {
    if (codes[s].len > mx)
      mx = codes[s].len;
  }
  return mx;
}

uint32_t huff_kraft_check(const HuffCode codes[16]) {
  uint32_t mx = huff_max_length(codes);
  if (mx == 0u || mx > 16u)
    return 0u;
  uint32_t cap = 1u << mx;
  uint32_t sum = 0u;
  for (size_t s = 0; s < 16u; ++s) {
    if (codes[s].len > 0u)
      sum += 1u << (mx - codes[s].len);
  }
  return (uint32_t)(sum <= cap);
}

int main(int argc, char **argv) {
  uint8_t src[64];
  uint32_t freq[16];
  HuffNode nscan[32];
  HuffNode nheap[32];
  HuffCode crec[16];
  HuffCode cstk[16];
  HuffCode ccan[16];
  uint32_t first_code[17];
  uint32_t len_count[17];
  uint8_t ordered[16];
  uint8_t enc[64];
  uint8_t dec[64];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0] * 3u;
  for (size_t i = 0; i < 64u; ++i)
    src[i] = (uint8_t)(((seed + (uint32_t)i * (uint32_t)i) >> 1u) & 0x0fu);
  for (size_t s = 0; s < 16u; ++s) {
    crec[s].code = 0u;
    crec[s].len = 0u;
    cstk[s].code = 0u;
    cstk[s].len = 0u;
  }
  huff_count_freq(src, 64u, freq);
  size_t c1 = 0u, c2 = 0u, ns = 0u;
  int32_t r1 = huff_build_scan(freq, nscan, &c1);
  int32_t r2 = huff_build_heap(freq, nheap, &c2);
  huff_extract_codes_rec(nscan, r1, 0u, 0u, crec);
  huff_extract_codes_stack(nheap, r2, cstk);
  huff_build_canonical(cstk, ccan, first_code, len_count, ordered, &ns);
  size_t bits = huff_encode_stream(src, 64u, ccan, enc, 64u);
  size_t d1 = huff_decode_canonical(enc, bits, first_code, len_count, ordered,
                                    dec, 64u);
  size_t bits2 = huff_encode_stream(src, 64u, crec, enc, 64u);
  size_t d2 = huff_decode_tree(enc, bits2, nscan, r1, dec, 64u);
  uint32_t acc = (uint32_t)(bits ^ bits2 ^ d1 ^ d2 ^ ns) ^ dec[19];
  acc ^= (uint32_t)huff_total_bits(freq, ccan);
  acc ^= huff_max_length(crec) ^ huff_kraft_check(ccan);
  return (int)((acc ^ (uint32_t)(argv[0][0] == 0)) & 0x7fu);
}
