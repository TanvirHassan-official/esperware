#include <stddef.h>
#include <stdint.h>

typedef struct {
  uint16_t left;
  uint16_t right;
  uint16_t merged;
} BpeRule;

typedef struct {
  uint32_t key;
  uint16_t count;
  uint8_t used;
} BpeHashSlot;

// Contrasts pair-counting layouts, in-place vs out-of-place merges, and rule expansion.
uint32_t bpe_count_pair_naive(const uint16_t *toks, size_t n, uint16_t *best_a,
                              uint16_t *best_b) {
  uint32_t best_cnt = 0u;
  for (size_t i = 0; i + 1u < n; ++i) {
    uint16_t a = toks[i];
    uint16_t b = toks[i + 1u];
    uint32_t cnt = 0u;
    for (size_t j = 0; j + 1u < n; ++j) {
      if (toks[j] == a && toks[j + 1u] == b)
        cnt++;
    }
    if (cnt > best_cnt) {
      best_cnt = cnt;
      *best_a = a;
      *best_b = b;
    }
  }
  return best_cnt;
}

uint32_t bpe_count_pair_matrix(const uint16_t *toks, size_t n, size_t alpha,
                               uint16_t *counts, uint16_t *best_a,
                               uint16_t *best_b) {
  for (size_t i = 0; i < alpha * alpha; ++i)
    counts[i] = 0u;
  uint32_t best_cnt = 0u;
  for (size_t i = 0; i + 1u < n; ++i) {
    size_t idx = (size_t)toks[i] * alpha + (size_t)toks[i + 1u];
    uint32_t c = (uint32_t)(++counts[idx]);
    if (c > best_cnt) {
      best_cnt = c;
      *best_a = toks[i];
      *best_b = toks[i + 1u];
    }
  }
  return best_cnt;
}

uint32_t bpe_count_pair_open_hash(const uint16_t *toks, size_t n,
                                  BpeHashSlot *table, size_t cap,
                                  uint16_t *best_a, uint16_t *best_b) {
  for (size_t i = 0; i < cap; ++i)
    table[i] = (BpeHashSlot){0u, 0u, 0u};
  size_t mask = cap - 1u;
  uint32_t best_cnt = 0u;
  for (size_t i = 0; i + 1u < n; ++i) {
    uint32_t key = ((uint32_t)toks[i] << 16u) | (uint32_t)toks[i + 1u];
    size_t slot = (size_t)((key * 2654435761u) >> 24u) & mask;
    for (size_t p = 0; p < cap; ++p) {
      size_t idx = (slot + p) & mask;
      if (!table[idx].used) {
        table[idx] = (BpeHashSlot){key, 1u, 1u};
      } else if (table[idx].key == key) {
        table[idx].count++;
      } else {
        continue;
      }
      if (table[idx].count > best_cnt) {
        best_cnt = table[idx].count;
        *best_a = toks[i];
        *best_b = toks[i + 1u];
      }
      break;
    }
  }
  return best_cnt;
}

size_t bpe_merge_out_of_place(const uint16_t *src, size_t n, uint16_t a,
                              uint16_t b, uint16_t merged, uint16_t *dst) {
  size_t op = 0;
  for (size_t i = 0; i < n; ++i) {
    if (i + 1u < n && src[i] == a && src[i + 1u] == b) {
      dst[op++] = merged;
      i++;
    } else {
      dst[op++] = src[i];
    }
  }
  return op;
}

size_t bpe_merge_in_place(uint16_t *buf, size_t n, uint16_t a, uint16_t b,
                          uint16_t merged) {
  size_t rd = 0;
  size_t wr = 0;
  while (rd < n) {
    if (rd + 1u < n && buf[rd] == a && buf[rd + 1u] == b) {
      buf[wr++] = merged;
      rd += 2u;
    } else {
      buf[wr++] = buf[rd++];
    }
  }
  return wr;
}

size_t bpe_train_rules(uint16_t *buf, size_t n, uint16_t next_id,
                       size_t num_merges, BpeRule *rules, size_t *out_len) {
  size_t done = 0;
  for (size_t m = 0; m < num_merges && n >= 2u; ++m) {
    uint16_t a = 0, b = 0;
    uint32_t cnt = bpe_count_pair_naive(buf, n, &a, &b);
    if (cnt < 2u)
      break;
    rules[done] = (BpeRule){a, b, next_id};
    n = bpe_merge_in_place(buf, n, a, b, next_id);
    next_id++;
    done++;
  }
  *out_len = n;
  return done;
}

size_t bpe_apply_rules_seq(uint16_t *buf, size_t n, const BpeRule *rules,
                           size_t rule_count) {
  for (size_t r = 0; r < rule_count; ++r)
    n = bpe_merge_in_place(buf, n, rules[r].left, rules[r].right,
                           rules[r].merged);
  return n;
}

size_t bpe_expand_recursive(uint16_t tok, const BpeRule *rules,
                            size_t rule_count, uint16_t base_id, uint16_t *out,
                            size_t cap, uint32_t depth) {
  if (cap == 0u)
    return 0u;
  if (tok < base_id || depth > 16u) {
    out[0] = tok;
    return 1u;
  }
  size_t idx = (size_t)(tok - base_id);
  if (idx >= rule_count) {
    out[0] = tok;
    return 1u;
  }
  size_t n1 = bpe_expand_recursive(rules[idx].left, rules, rule_count, base_id,
                                   out, cap, depth + 1u);
  size_t n2 = bpe_expand_recursive(rules[idx].right, rules, rule_count, base_id,
                                   out + n1, cap - n1, depth + 1u);
  return n1 + n2;
}

size_t bpe_expand_stack(const uint16_t *toks, size_t n, const BpeRule *rules,
                        size_t rule_count, uint16_t base_id, uint16_t *out,
                        size_t cap) {
  uint16_t stack[64];
  size_t op = 0;
  for (size_t i = 0; i < n && op < cap; ++i) {
    size_t sp = 0;
    stack[sp++] = toks[i];
    while (sp > 0u && op < cap) {
      uint16_t t = stack[--sp];
      if (t >= base_id && (size_t)(t - base_id) < rule_count && sp + 2u <= 64u) {
        size_t idx = (size_t)(t - base_id);
        stack[sp++] = rules[idx].right;
        stack[sp++] = rules[idx].left;
      } else {
        out[op++] = t;
      }
    }
  }
  return op;
}

uint32_t bpe_count_distinct_pairs(const uint16_t *toks, size_t n) {
  uint32_t distinct = 0u;
  for (size_t i = 0; i + 1u < n; ++i) {
    uint32_t seen = 0u;
    for (size_t j = 0; j < i; ++j) {
      if (toks[j] == toks[i] && toks[j + 1u] == toks[i + 1u]) {
        seen = 1u;
        break;
      }
    }
    distinct += (seen == 0u) ? 1u : 0u;
  }
  return distinct;
}

uint32_t bpe_vocab_digest(const BpeRule *rules, size_t rule_count,
                          size_t coded_len) {
  uint32_t h = 2166136261u ^ (uint32_t)coded_len;
  for (size_t i = 0; i < rule_count; ++i) {
    h = (h ^ rules[i].left) * 16777619u;
    h = (h ^ rules[i].right) * 16777619u;
    h = (h ^ rules[i].merged) * 16777619u;
  }
  return h;
}

int main(int argc, char **argv) {
  uint16_t src[48];
  uint16_t buf1[48];
  uint16_t buf2[48];
  uint16_t out1[64];
  uint16_t out2[64];
  uint16_t counts[256];
  BpeHashSlot htab[64];
  BpeRule rules[8];
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 48u; ++i) {
    src[i] = (uint16_t)((seed + (uint32_t)(i % 5u)) & 7u);
    buf1[i] = src[i];
    buf2[i] = src[i];
  }
  uint16_t a1 = 0, b1 = 0, a2 = 0, b2 = 0, a3 = 0, b3 = 0;
  uint32_t c1 = bpe_count_pair_naive(src, 48u, &a1, &b1);
  uint32_t c2 = bpe_count_pair_matrix(src, 48u, 16u, counts, &a2, &b2);
  uint32_t c3 = bpe_count_pair_open_hash(src, 48u, htab, 64u, &a3, &b3);
  size_t m1 = bpe_merge_out_of_place(src, 48u, a1, b1, 16u, out1);
  size_t coded_len = 0;
  size_t nr = bpe_train_rules(buf1, 48u, 16u, 6u, rules, &coded_len);
  size_t m2 = bpe_apply_rules_seq(buf2, 48u, rules, nr);
  size_t e1 = nr > 0u ? bpe_expand_recursive(rules[nr - 1u].merged, rules, nr,
                                             16u, out1, 64u, 0u)
                      : 0u;
  size_t e2 = bpe_expand_stack(buf2, m2, rules, nr, 16u, out2, 64u);
  uint32_t dp = bpe_count_distinct_pairs(src, 48u);
  uint32_t dg = bpe_vocab_digest(rules, nr, coded_len);
  uint32_t sum = c1 ^ c2 ^ c3 ^ (uint32_t)(m1 ^ m2 ^ e1 ^ e2 ^ nr) ^ dp ^ dg ^
                 out2[0] ^ (uint32_t)(argv[0][0] == 0);
  return (int)(sum & 0x7fu);
}
