#include <stddef.h>
#include <stdint.h>

enum ll1_sym {
  LL_NUM = 0,
  LL_ADD = 1,
  LL_SUB = 2,
  LL_MUL = 3,
  LL_DIV = 4,
  LL_LP = 5,
  LL_RP = 6,
  LL_EOF = 7,
  LL_E = 16,
  LL_EP = 17,
  LL_T = 18,
  LL_TP = 19,
  LL_F = 20
};

// Contrast: FIRST/FOLLOW masks, table vs switch vs packed rule lookup, index vs ptr stack, recovery, trace hash.
uint8_t ll1_is_nullable(uint8_t nt) {
  return (nt == 1u || nt == 3u) ? 1u : 0u;
}

uint8_t ll1_first_mask(uint8_t nt) {
  static const uint8_t first[5] = {
      (1u << LL_NUM) | (1u << LL_LP),
      (1u << LL_ADD) | (1u << LL_SUB),
      (1u << LL_NUM) | (1u << LL_LP),
      (1u << LL_MUL) | (1u << LL_DIV),
      (1u << LL_NUM) | (1u << LL_LP)};
  return nt < 5u ? first[nt] : 0u;
}

uint8_t ll1_follow_mask(uint8_t nt) {
  static const uint8_t follow[5] = {
      (1u << LL_RP) | (1u << LL_EOF),
      (1u << LL_RP) | (1u << LL_EOF),
      (1u << LL_ADD) | (1u << LL_SUB) | (1u << LL_RP) | (1u << LL_EOF),
      (1u << LL_ADD) | (1u << LL_SUB) | (1u << LL_RP) | (1u << LL_EOF),
      (1u << LL_ADD) | (1u << LL_SUB) | (1u << LL_MUL) | (1u << LL_DIV) |
          (1u << LL_RP) | (1u << LL_EOF)};
  return nt < 5u ? follow[nt] : 0u;
}

void ll1_build_table(uint8_t *table) {
  for (size_t i = 0; i < 40u; ++i)
    table[i] = 0;
  table[0 * 8 + LL_NUM] = 1;
  table[0 * 8 + LL_LP] = 1;
  table[1 * 8 + LL_ADD] = 2;
  table[1 * 8 + LL_SUB] = 3;
  table[1 * 8 + LL_RP] = 4;
  table[1 * 8 + LL_EOF] = 4;
  table[2 * 8 + LL_NUM] = 5;
  table[2 * 8 + LL_LP] = 5;
  table[3 * 8 + LL_MUL] = 6;
  table[3 * 8 + LL_DIV] = 7;
  table[3 * 8 + LL_ADD] = 8;
  table[3 * 8 + LL_SUB] = 8;
  table[3 * 8 + LL_RP] = 8;
  table[3 * 8 + LL_EOF] = 8;
  table[4 * 8 + LL_LP] = 9;
  table[4 * 8 + LL_NUM] = 10;
}

uint8_t ll1_rule_switch(uint8_t nt, uint8_t tok) {
  switch (nt) {
  case 0:
    return (tok == LL_NUM || tok == LL_LP) ? 1u : 0u;
  case 1:
    if (tok == LL_ADD)
      return 2u;
    if (tok == LL_SUB)
      return 3u;
    return (tok == LL_RP || tok == LL_EOF) ? 4u : 0u;
  case 2:
    return (tok == LL_NUM || tok == LL_LP) ? 5u : 0u;
  case 3:
    if (tok == LL_MUL)
      return 6u;
    if (tok == LL_DIV)
      return 7u;
    return (tok == LL_ADD || tok == LL_SUB || tok == LL_RP || tok == LL_EOF)
               ? 8u
               : 0u;
  case 4:
    if (tok == LL_LP)
      return 9u;
    return tok == LL_NUM ? 10u : 0u;
  default:
    return 0u;
  }
}

uint8_t ll1_rule_table(uint8_t nt, uint8_t tok, const uint8_t *table,
                       size_t n_tok) {
  if (nt >= 5u || tok >= n_tok)
    return 0u;
  return table[(size_t)nt * n_tok + tok];
}

uint8_t ll1_rule_compressed(uint8_t nt, uint8_t tok) {
  // 4 bits per terminal (0..7) packed into one uint32_t per nonterminal row.
  static const uint32_t rows[5] = {
      0x00100001u, 0x44000320u, 0x00500005u, 0x88076880u, 0x0090000au};
  if (nt >= 5u || tok >= 8u)
    return 0u;
  return (uint8_t)((rows[nt] >> ((uint32_t)tok * 4u)) & 0xfu);
}

static size_t ll1_push_rhs(uint8_t rule, uint8_t *st, size_t sp, size_t cap) {
  if (sp + 3u > cap)
    return sp;
  switch (rule) {
  case 1: st[sp++] = LL_EP; st[sp++] = LL_T; break;
  case 2: st[sp++] = LL_EP; st[sp++] = LL_T; st[sp++] = LL_ADD; break;
  case 3: st[sp++] = LL_EP; st[sp++] = LL_T; st[sp++] = LL_SUB; break;
  case 5: st[sp++] = LL_TP; st[sp++] = LL_F; break;
  case 6: st[sp++] = LL_TP; st[sp++] = LL_F; st[sp++] = LL_MUL; break;
  case 7: st[sp++] = LL_TP; st[sp++] = LL_F; st[sp++] = LL_DIV; break;
  case 9: st[sp++] = LL_RP; st[sp++] = LL_E; st[sp++] = LL_LP; break;
  case 10: st[sp++] = LL_NUM; break;
  default: break;
  }
  return sp;
}

uint8_t ll1_parse_table_stack(const uint8_t *toks, size_t len,
                              const uint8_t *table) {
  uint8_t st[64];
  size_t sp = 0, pos = 0;
  st[sp++] = LL_EOF;
  st[sp++] = LL_E;
  while (sp > 0) {
    uint8_t top = st[--sp];
    uint8_t cur = pos < len ? toks[pos] : LL_EOF;
    if (top < 16u) {
      if (top != cur)
        return 0;
      if (pos < len)
        ++pos;
    } else {
      uint8_t rule = ll1_rule_table((uint8_t)(top - 16u), cur, table, 8u);
      if (rule == 0u)
        return 0;
      sp = ll1_push_rhs(rule, st, sp, 64u);
    }
  }
  return pos == len ? 1u : 0u;
}

uint8_t ll1_parse_switch_stack(const uint8_t *toks, size_t len) {
  uint8_t st[64];
  size_t sp = 0, pos = 0;
  st[sp++] = LL_EOF;
  st[sp++] = LL_E;
  while (sp > 0) {
    uint8_t top = st[--sp];
    uint8_t cur = pos < len ? toks[pos] : LL_EOF;
    if (top < 16u) {
      if (top != cur)
        return 0;
      if (pos < len)
        ++pos;
    } else {
      uint8_t rule = ll1_rule_switch((uint8_t)(top - 16u), cur);
      if (rule == 0u)
        return 0;
      sp = ll1_push_rhs(rule, st, sp, 64u);
    }
  }
  return pos == len ? 1u : 0u;
}

uint8_t ll1_parse_packed_stack(const uint8_t *toks, size_t len) {
  uint8_t st[64];
  size_t sp = 0, pos = 0;
  st[sp++] = LL_EOF;
  st[sp++] = LL_E;
  while (sp > 0) {
    uint8_t top = st[--sp];
    uint8_t cur = pos < len ? toks[pos] : LL_EOF;
    if (top < 16u) {
      if (top != cur)
        return 0;
      if (pos < len)
        ++pos;
    } else {
      uint8_t rule = ll1_rule_compressed((uint8_t)(top - 16u), cur);
      if (rule == 0u)
        return 0;
      sp = ll1_push_rhs(rule, st, sp, 64u);
    }
  }
  return pos == len ? 1u : 0u;
}

uint8_t ll1_parse_pointer_stack(const uint8_t *toks, size_t len,
                                const uint8_t *table) {
  uint8_t st[64];
  uint8_t *sp = st;
  const uint8_t *p = toks;
  const uint8_t *end = toks + len;
  *sp++ = LL_EOF;
  *sp++ = LL_E;
  while (sp > st) {
    uint8_t top = *--sp;
    uint8_t cur = p < end ? *p : LL_EOF;
    if (top < 16u) {
      if (top != cur)
        return 0;
      if (p < end)
        ++p;
    } else {
      uint8_t rule = ll1_rule_table((uint8_t)(top - 16u), cur, table, 8u);
      if (rule == 0u)
        return 0;
      sp = st + ll1_push_rhs(rule, st, (size_t)(sp - st), 64u);
    }
  }
  return p == end ? 1u : 0u;
}

size_t ll1_parse_sync_recovery(const uint8_t *toks, size_t len,
                               const uint8_t *table, size_t *errors) {
  uint8_t st[64];
  size_t sp = 0, pos = 0, errs = 0;
  st[sp++] = LL_EOF;
  st[sp++] = LL_E;
  while (sp > 0) {
    uint8_t top = st[--sp];
    uint8_t cur = pos < len ? toks[pos] : LL_EOF;
    if (top < 16u) {
      if (top == cur) {
        if (pos < len)
          ++pos;
      } else {
        ++errs;
      }
      continue;
    }
    uint8_t nt = (uint8_t)(top - 16u);
    uint8_t rule = ll1_rule_table(nt, cur, table, 8u);
    if (rule != 0u) {
      sp = ll1_push_rhs(rule, st, sp, 64u);
    } else {
      ++errs;
      if (!(ll1_follow_mask(nt) & (1u << (cur & 7u))) && pos < len) {
        ++pos;
        if (sp < 64u)
          st[sp++] = top;
      }
    }
  }
  *errors = errs;
  return pos;
}

uint32_t ll1_parse_derivation_hash(const uint8_t *toks, size_t len,
                                   const uint8_t *table) {
  uint8_t st[64];
  size_t sp = 0, pos = 0;
  uint32_t hash = 2166136261u;
  st[sp++] = LL_EOF;
  st[sp++] = LL_E;
  while (sp > 0) {
    uint8_t top = st[--sp];
    uint8_t cur = pos < len ? toks[pos] : LL_EOF;
    if (top < 16u) {
      if (top != cur)
        return hash ^ 0xffu;
      if (pos < len)
        ++pos;
    } else {
      uint8_t rule = ll1_rule_table((uint8_t)(top - 16u), cur, table, 8u);
      if (rule == 0u)
        return hash ^ 0xfeu;
      hash = (hash ^ rule) * 16777619u;
      sp = ll1_push_rhs(rule, st, sp, 64u);
    }
  }
  return hash;
}

int main(int argc, char **argv) {
  uint8_t table[40];
  ll1_build_table(table);
  uint8_t good[11] = {LL_LP, LL_NUM, LL_ADD, LL_NUM, LL_RP, LL_MUL,
                      LL_NUM, LL_SUB, LL_NUM, LL_DIV, LL_NUM};
  uint8_t bad[7] = {LL_NUM, LL_ADD, LL_MUL, LL_NUM, LL_ADD, LL_NUM, LL_RP};
  if ((argc & 1) == 0)
    good[2] = LL_SUB;
  uint32_t acc = 0;
  for (uint8_t nt = 0; nt < 5u; ++nt)
    acc += (uint32_t)ll1_is_nullable(nt) + (uint32_t)ll1_first_mask(nt) +
           (uint32_t)ll1_follow_mask(nt);
  acc += ll1_parse_table_stack(good, 11, table);
  acc += ll1_parse_switch_stack(good, 11);
  acc += ll1_parse_packed_stack(good, 11);
  acc += ll1_parse_pointer_stack(good, 11, table);
  size_t errs = 0;
  acc += (uint32_t)ll1_parse_sync_recovery(bad, 7, table, &errs) + (uint32_t)errs;
  acc += ll1_parse_derivation_hash(good, 11, table);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
