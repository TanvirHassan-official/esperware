#include <stddef.h>
#include <stdint.h>

// Nonterminals: 0=E 1=T 2=P 3=M 4=O 5=C 6=A 7=X 8=K 9=F. Terminals: 0=a 1=+ 2=* 3=( 4=).
struct cnf_rule {
  uint8_t lhs;
  uint8_t left;
  uint8_t right;
};

// Contrast: rule apply (scan/branchless/pair-matrix/inverse), chart (square/tri), loop order, count, split hash.
uint16_t cyk_term_mask(uint8_t tok) {
  switch (tok) {
  case 0:
    return (1u << 0) | (1u << 1) | (1u << 9);
  case 1:
    return 1u << 6;
  case 2:
    return 1u << 7;
  case 3:
    return 1u << 4;
  case 4:
    return 1u << 5;
  default:
    return 0u;
  }
}

uint16_t cyk_apply_rules_array(uint16_t left, uint16_t right,
                               const struct cnf_rule *rules, size_t n_rules) {
  uint16_t out = 0;
  for (size_t i = 0; i < n_rules; ++i) {
    if ((left & (1u << rules[i].left)) && (right & (1u << rules[i].right)))
      out = (uint16_t)(out | (1u << rules[i].lhs));
  }
  return out;
}

uint16_t cyk_apply_rules_branchless(uint16_t left, uint16_t right,
                                    const struct cnf_rule *rules,
                                    size_t n_rules) {
  uint32_t out = 0;
  for (size_t i = 0; i < n_rules; ++i) {
    uint32_t lb = (uint32_t)((left >> rules[i].left) & 1u);
    uint32_t rb = (uint32_t)((right >> rules[i].right) & 1u);
    out |= ((lb & rb) << rules[i].lhs);
  }
  return (uint16_t)out;
}

uint16_t cyk_apply_rules_matrix(uint16_t left, uint16_t right,
                                const uint16_t *pair_table, size_t n_nt) {
  uint16_t out = 0;
  for (size_t b = 0; b < n_nt; ++b) {
    if (!(left & (1u << b)))
      continue;
    for (size_t c = 0; c < n_nt; ++c) {
      if (right & (1u << c))
        out = (uint16_t)(out | pair_table[b * n_nt + c]);
    }
  }
  return out;
}

uint16_t cyk_apply_rules_inverse(uint16_t left, uint16_t right,
                                 const uint16_t *left_req,
                                 const uint16_t *right_req, size_t n_nt) {
  uint16_t out = 0;
  for (size_t a = 0; a < n_nt; ++a) {
    if ((left & left_req[a]) && (right & right_req[a]))
      out = (uint16_t)(out | (1u << a));
  }
  return out;
}

void cyk_build_pair_table(const struct cnf_rule *rules, size_t n_rules,
                          uint16_t *pair_table, size_t n_nt) {
  for (size_t i = 0; i < n_nt * n_nt; ++i)
    pair_table[i] = 0;
  for (size_t i = 0; i < n_rules; ++i) {
    size_t idx = (size_t)rules[i].left * n_nt + rules[i].right;
    pair_table[idx] = (uint16_t)(pair_table[idx] | (1u << rules[i].lhs));
  }
}

uint8_t cyk_fill_square_array(const uint8_t *toks, size_t n,
                              const struct cnf_rule *rules, size_t n_rules,
                              uint16_t *dp) {
  for (size_t i = 0; i < n * n; ++i)
    dp[i] = 0;
  for (size_t i = 0; i < n; ++i)
    dp[i * n + i] = cyk_term_mask(toks[i]);
  for (size_t len = 2; len <= n; ++len) {
    for (size_t i = 0; i + len <= n; ++i) {
      size_t j = i + len - 1u;
      uint16_t mask = 0;
      for (size_t k = i; k < j; ++k)
        mask = (uint16_t)(mask | cyk_apply_rules_array(dp[i * n + k],
                                                       dp[(k + 1u) * n + j],
                                                       rules, n_rules));
      dp[i * n + j] = mask;
    }
  }
  return n > 0 ? (uint8_t)(dp[n - 1u] & 1u) : 0u;
}

uint8_t cyk_fill_square_matrix(const uint8_t *toks, size_t n,
                               const uint16_t *pair_table, size_t n_nt,
                               uint16_t *dp) {
  for (size_t i = 0; i < n * n; ++i)
    dp[i] = 0;
  for (size_t i = 0; i < n; ++i)
    dp[i * n + i] = cyk_term_mask(toks[i]);
  for (size_t len = 2; len <= n; ++len) {
    for (size_t i = 0; i + len <= n; ++i) {
      size_t j = i + len - 1u;
      uint16_t mask = 0;
      for (size_t k = i; k < j; ++k)
        mask = (uint16_t)(mask | cyk_apply_rules_matrix(dp[i * n + k],
                                                        dp[(k + 1u) * n + j],
                                                        pair_table, n_nt));
      dp[i * n + j] = mask;
    }
  }
  return n > 0 ? (uint8_t)(dp[n - 1u] & 1u) : 0u;
}

uint8_t cyk_fill_square_inverse(const uint8_t *toks, size_t n,
                                const uint16_t *left_req,
                                const uint16_t *right_req, size_t n_nt,
                                uint16_t *dp) {
  for (size_t i = 0; i < n * n; ++i)
    dp[i] = 0;
  for (size_t i = 0; i < n; ++i)
    dp[i * n + i] = cyk_term_mask(toks[i]);
  for (size_t len = 2; len <= n; ++len) {
    for (size_t i = 0; i + len <= n; ++i) {
      size_t j = i + len - 1u;
      uint16_t mask = 0;
      for (size_t k = i; k < j; ++k)
        mask = (uint16_t)(mask | cyk_apply_rules_inverse(dp[i * n + k],
                                                         dp[(k + 1u) * n + j],
                                                         left_req, right_req,
                                                         n_nt));
      dp[i * n + j] = mask;
    }
  }
  return n > 0 ? (uint8_t)(dp[n - 1u] & 1u) : 0u;
}

uint8_t cyk_fill_triangular(const uint8_t *toks, size_t n,
                            const struct cnf_rule *rules, size_t n_rules,
                            uint16_t *tri) {
  size_t total = (n * (n + 1u)) / 2u;
  for (size_t i = 0; i < total; ++i)
    tri[i] = 0;
  for (size_t i = 0; i < n; ++i)
    tri[i] = cyk_term_mask(toks[i]);
  for (size_t len = 2; len <= n; ++len) {
    size_t r = len - 1u;
    size_t row_off = (r * (2u * n + 1u - r)) / 2u;
    for (size_t i = 0; i + len <= n; ++i) {
      uint16_t mask = 0;
      for (size_t l1 = 1; l1 < len; ++l1) {
        size_t l2 = len - l1;
        size_t r1 = l1 - 1u, r2 = l2 - 1u;
        size_t idx1 = (r1 * (2u * n + 1u - r1)) / 2u + i;
        size_t idx2 = (r2 * (2u * n + 1u - r2)) / 2u + (i + l1);
        mask = (uint16_t)(mask |
                          cyk_apply_rules_branchless(tri[idx1], tri[idx2],
                                                     rules, n_rules));
      }
      tri[row_off + i] = mask;
    }
  }
  return n > 0 ? (uint8_t)(tri[total - 1u] & 1u) : 0u;
}

uint8_t cyk_fill_early_exit(const uint8_t *toks, size_t n,
                            const struct cnf_rule *rules, size_t n_rules,
                            uint16_t *dp) {
  for (size_t i = 0; i < n * n; ++i)
    dp[i] = 0;
  for (size_t i = 0; i < n; ++i)
    dp[i * n + i] = cyk_term_mask(toks[i]);
  for (size_t len = 2; len <= n; ++len) {
    for (size_t i = 0; i + len <= n; ++i) {
      size_t j = i + len - 1u;
      uint16_t mask = 0;
      for (size_t k = i; k < j; ++k) {
        uint16_t l = dp[i * n + k];
        uint16_t r = dp[(k + 1u) * n + j];
        if (l == 0u || r == 0u)
          continue;
        mask = (uint16_t)(mask | cyk_apply_rules_array(l, r, rules, n_rules));
      }
      dp[i * n + j] = mask;
    }
  }
  return n > 0 ? (uint8_t)(dp[n - 1u] & 1u) : 0u;
}

uint8_t cyk_fill_col_major(const uint8_t *toks, size_t n,
                           const struct cnf_rule *rules, size_t n_rules,
                           uint16_t *dp) {
  for (size_t i = 0; i < n * n; ++i)
    dp[i] = 0;
  for (size_t j = 0; j < n; ++j) {
    dp[j * n + j] = cyk_term_mask(toks[j]);
    for (size_t i = j; i > 0; --i) {
      size_t row = i - 1u;
      uint16_t mask = 0;
      for (size_t k = row; k < j; ++k) {
        uint16_t l = dp[row * n + k];
        uint16_t r = dp[(k + 1u) * n + j];
        if (l && r)
          mask = (uint16_t)(mask |
                            cyk_apply_rules_branchless(l, r, rules, n_rules));
      }
      dp[row * n + j] = mask;
    }
  }
  return n > 0 ? (uint8_t)(dp[n - 1u] & 1u) : 0u;
}

uint32_t cyk_count_parses_mod(const uint8_t *toks, size_t n,
                              const struct cnf_rule *rules, size_t n_rules,
                              uint32_t *ways) {
  const size_t nt = 10u;
  for (size_t i = 0; i < n * n * nt; ++i)
    ways[i] = 0;
  for (size_t i = 0; i < n; ++i) {
    uint16_t m = cyk_term_mask(toks[i]);
    for (size_t a = 0; a < nt; ++a)
      ways[(i * n + i) * nt + a] = (uint32_t)((m >> a) & 1u);
  }
  for (size_t len = 2; len <= n; ++len) {
    for (size_t i = 0; i + len <= n; ++i) {
      size_t j = i + len - 1u;
      for (size_t k = i; k < j; ++k) {
        for (size_t r = 0; r < n_rules; ++r) {
          uint32_t wl = ways[(i * n + k) * nt + rules[r].left];
          uint32_t wr = ways[((k + 1u) * n + j) * nt + rules[r].right];
          size_t dst = (i * n + j) * nt + rules[r].lhs;
          ways[dst] = (ways[dst] + wl * wr) & 0xffffu;
        }
      }
    }
  }
  return n > 0 ? ways[(n - 1u) * nt] : 0u;
}

uint32_t cyk_extract_split_hash(const uint8_t *toks, size_t n,
                                const struct cnf_rule *rules, size_t n_rules,
                                uint16_t *dp, uint8_t *split) {
  for (size_t i = 0; i < n * n; ++i) {
    dp[i] = 0;
    split[i] = 0;
  }
  for (size_t i = 0; i < n; ++i)
    dp[i * n + i] = cyk_term_mask(toks[i]);
  uint32_t hash = 2166136261u;
  for (size_t len = 2; len <= n; ++len) {
    for (size_t i = 0; i + len <= n; ++i) {
      size_t j = i + len - 1u;
      uint16_t mask = 0;
      for (size_t k = i; k < j; ++k) {
        uint16_t add = cyk_apply_rules_array(dp[i * n + k],
                                             dp[(k + 1u) * n + j], rules,
                                             n_rules);
        if (add && split[i * n + j] == 0u)
          split[i * n + j] = (uint8_t)(k + 1u);
        mask = (uint16_t)(mask | add);
      }
      dp[i * n + j] = mask;
      hash = (hash ^ split[i * n + j]) * 16777619u;
    }
  }
  return hash;
}

int main(int argc, char **argv) {
  const struct cnf_rule rules[11] = {
      {0, 0, 2}, {0, 9, 3}, {0, 4, 8}, {1, 9, 3}, {1, 4, 8}, {9, 4, 8},
      {2, 6, 1}, {3, 7, 9}, {8, 0, 5}, {0, 1, 3}, {1, 1, 3}};
  uint16_t pair_table[100];
  cyk_build_pair_table(rules, 11, pair_table, 10);
  uint16_t left_req[10] = {0};
  uint16_t right_req[10] = {0};
  for (size_t i = 0; i < 11; ++i) {
    left_req[rules[i].lhs] =
        (uint16_t)(left_req[rules[i].lhs] | (1u << rules[i].left));
    right_req[rules[i].lhs] =
        (uint16_t)(right_req[rules[i].lhs] | (1u << rules[i].right));
  }
  uint8_t toks[11] = {3, 0, 1, 0, 4, 2, 0, 1, 0, 2, 0};
  if ((argc & 1) == 0)
    toks[7] = 2;
  uint16_t dp[121], tri[66];
  uint8_t split[121];
  uint32_t ways[121 * 10];
  uint32_t acc = cyk_fill_square_array(toks, 11, rules, 11, dp);
  acc += cyk_fill_square_matrix(toks, 11, pair_table, 10, dp);
  acc += cyk_fill_square_inverse(toks, 11, left_req, right_req, 10, dp);
  acc += cyk_fill_triangular(toks, 11, rules, 11, tri);
  acc += cyk_fill_early_exit(toks, 11, rules, 11, dp);
  acc += cyk_fill_col_major(toks, 11, rules, 11, dp);
  acc += cyk_count_parses_mod(toks, 11, rules, 11, ways);
  acc += cyk_extract_split_hash(toks, 11, rules, 11, dp, split);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
