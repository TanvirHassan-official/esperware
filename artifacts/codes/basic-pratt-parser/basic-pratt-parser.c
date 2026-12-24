#include <stddef.h>
#include <stdint.h>

enum pr_kind {
  PR_NUM = 0,
  PR_ADD = 1,
  PR_SUB = 2,
  PR_MUL = 3,
  PR_DIV = 4,
  PR_POW = 5,
  PR_LP = 6,
  PR_RP = 7,
  PR_NEG = 8
};

struct pr_tok {
  uint8_t kind;
  uint32_t val;
};

struct pr_node {
  uint8_t kind;
  uint32_t val;
  uint16_t lhs;
  uint16_t rhs;
};

// Contrast: binding power lookup (switch/table/packed), eval vs AST vs RPN, recursive vs explicit-stack Pratt.
uint8_t bp_left_switch(uint8_t kind) {
  switch (kind) {
  case PR_ADD:
  case PR_SUB:
    return 10;
  case PR_MUL:
  case PR_DIV:
    return 20;
  case PR_POW:
    return 30;
  default:
    return 0;
  }
}

uint8_t bp_right_switch(uint8_t kind) {
  switch (kind) {
  case PR_ADD:
  case PR_SUB:
    return 11;
  case PR_MUL:
  case PR_DIV:
    return 21;
  case PR_POW:
    return 30;
  default:
    return 0;
  }
}

void bp_pair_table(uint8_t kind, uint8_t *lbp, uint8_t *rbp) {
  static const uint8_t lt[9] = {0, 10, 10, 20, 20, 30, 0, 0, 0};
  static const uint8_t rt[9] = {0, 11, 11, 21, 21, 30, 0, 0, 0};
  if (kind < 9u) {
    *lbp = lt[kind];
    *rbp = rt[kind];
  } else {
    *lbp = 0;
    *rbp = 0;
  }
}

uint16_t bp_packed_lookup(uint8_t kind) {
  static const uint16_t packed[9] = {
      0,          (10u << 8) | 11u, (10u << 8) | 11u, (20u << 8) | 21u,
      (20u << 8) | 21u, (30u << 8) | 30u, 0, 0, 0};
  return kind < 9u ? packed[kind] : 0u;
}

uint32_t pratt_apply_infix(uint8_t op, uint32_t lhs, uint32_t rhs) {
  switch (op) {
  case PR_ADD:
    return lhs + rhs;
  case PR_SUB:
    return lhs - rhs;
  case PR_MUL:
    return lhs * rhs;
  case PR_DIV:
    return rhs == 0u ? 0u : lhs / rhs;
  case PR_POW: {
    uint32_t e = rhs & 7u;
    uint32_t res = 1u;
    for (uint32_t i = 0; i < e; ++i)
      res *= lhs;
    return res;
  }
  default:
    return lhs;
  }
}

uint32_t pratt_apply_branchless(uint8_t op, uint32_t lhs, uint32_t rhs) {
  if (op == PR_ADD || op == PR_SUB) {
    uint32_t mask = 0u - (uint32_t)(op == PR_SUB);
    return lhs + ((rhs ^ mask) - mask);
  }
  if (op == PR_MUL)
    return lhs * rhs;
  if (op == PR_DIV)
    return rhs == 0u ? 0u : lhs / rhs;
  uint32_t e = rhs & 7u;
  uint32_t res = 1u;
  while (e > 0u) {
    if (e & 1u)
      res *= lhs;
    lhs *= lhs;
    e >>= 1;
  }
  return res;
}

uint32_t pratt_eval_switch(const struct pr_tok *toks, size_t len, size_t *pos,
                           uint8_t min_bp, uint8_t *err) {
  if (*pos >= len) {
    *err = 1;
    return 0;
  }
  struct pr_tok t = toks[(*pos)++];
  uint32_t lhs = 0;
  if (t.kind == PR_NUM)
    lhs = t.val;
  else if (t.kind == PR_SUB)
    lhs = 0u - pratt_eval_switch(toks, len, pos, 25, err);
  else if (t.kind == PR_LP) {
    lhs = pratt_eval_switch(toks, len, pos, 0, err);
    if (*pos < len && toks[*pos].kind == PR_RP)
      ++(*pos);
    else
      *err = 1;
  } else {
    *err = 1;
  }
  while (*pos < len) {
    uint8_t op = toks[*pos].kind;
    uint8_t lbp = bp_left_switch(op);
    if (lbp == 0u || lbp < min_bp)
      break;
    ++(*pos);
    uint32_t rhs = pratt_eval_switch(toks, len, pos, bp_right_switch(op), err);
    lhs = pratt_apply_infix(op, lhs, rhs);
  }
  return lhs;
}

uint32_t pratt_eval_table(const struct pr_tok *toks, size_t len, size_t *pos,
                          uint8_t min_bp, uint8_t *err) {
  if (*pos >= len) {
    *err = 1;
    return 0;
  }
  struct pr_tok t = toks[(*pos)++];
  uint32_t lhs = 0;
  if (t.kind == PR_NUM)
    lhs = t.val;
  else if (t.kind == PR_SUB)
    lhs = 0u - pratt_eval_table(toks, len, pos, 25, err);
  else if (t.kind == PR_LP) {
    lhs = pratt_eval_table(toks, len, pos, 0, err);
    if (*pos < len && toks[*pos].kind == PR_RP)
      ++(*pos);
    else
      *err = 1;
  } else {
    *err = 1;
  }
  while (*pos < len) {
    uint8_t op = toks[*pos].kind;
    uint8_t lbp = 0, rbp = 0;
    bp_pair_table(op, &lbp, &rbp);
    if (lbp == 0u || lbp < min_bp)
      break;
    ++(*pos);
    uint32_t rhs = pratt_eval_table(toks, len, pos, rbp, err);
    lhs = pratt_apply_branchless(op, lhs, rhs);
  }
  return lhs;
}

uint32_t pratt_eval_packed(const struct pr_tok *toks, size_t len, size_t *pos,
                           uint8_t min_bp, uint8_t *err) {
  if (*pos >= len) {
    *err = 1;
    return 0;
  }
  struct pr_tok t = toks[(*pos)++];
  uint32_t lhs = 0;
  if (t.kind == PR_NUM)
    lhs = t.val;
  else if (t.kind == PR_SUB)
    lhs = 0u - pratt_eval_packed(toks, len, pos, 25, err);
  else if (t.kind == PR_LP) {
    lhs = pratt_eval_packed(toks, len, pos, 0, err);
    if (*pos < len && toks[*pos].kind == PR_RP)
      ++(*pos);
    else
      *err = 1;
  } else {
    *err = 1;
  }
  while (*pos < len) {
    uint8_t op = toks[*pos].kind;
    uint16_t p = bp_packed_lookup(op);
    uint8_t lbp = (uint8_t)(p >> 8);
    uint8_t rbp = (uint8_t)(p & 0xffu);
    if (lbp == 0u || lbp < min_bp)
      break;
    ++(*pos);
    uint32_t rhs = pratt_eval_packed(toks, len, pos, rbp, err);
    lhs = pratt_apply_infix(op, lhs, rhs);
  }
  return lhs;
}

uint32_t pratt_eval_iterative(const struct pr_tok *toks, size_t len,
                              uint8_t *err) {
  uint32_t vals[64];
  uint8_t ops[64];
  size_t vsp = 0, osp = 0;
  uint8_t expect = 1;
  for (size_t i = 0; i < len; ++i) {
    struct pr_tok t = toks[i];
    if (expect) {
      if (t.kind == PR_NUM && vsp < 64u) {
        vals[vsp++] = t.val;
        expect = 0;
      } else if (t.kind == PR_SUB && osp < 64u) {
        ops[osp++] = PR_NEG;
      } else if (t.kind == PR_LP && osp < 64u) {
        ops[osp++] = PR_LP;
      } else {
        *err = 1;
      }
      continue;
    }
    uint8_t lbp = t.kind == PR_RP ? 1u : bp_left_switch(t.kind);
    while (osp > 0 && ops[osp - 1u] != PR_LP) {
      uint8_t top = ops[osp - 1u];
      uint8_t tbp = top == PR_NEG ? 25u : bp_right_switch(top);
      if (tbp <= lbp)
        break;
      --osp;
      if (top == PR_NEG && vsp > 0)
        vals[vsp - 1u] = 0u - vals[vsp - 1u];
      else if (vsp >= 2u) {
        uint32_t b = vals[--vsp];
        vals[vsp - 1u] = pratt_apply_infix(top, vals[vsp - 1u], b);
      }
    }
    if (t.kind == PR_RP) {
      if (osp > 0)
        --osp;
    } else if (osp < 64u) {
      ops[osp++] = t.kind;
      expect = 1;
    }
  }
  while (osp > 0) {
    uint8_t top = ops[--osp];
    if (top == PR_NEG && vsp > 0)
      vals[vsp - 1u] = 0u - vals[vsp - 1u];
    else if (top != PR_LP && vsp >= 2u) {
      uint32_t b = vals[--vsp];
      vals[vsp - 1u] = pratt_apply_infix(top, vals[vsp - 1u], b);
    }
  }
  return vsp > 0 ? vals[vsp - 1u] : 0u;
}

uint16_t pratt_build_ast(const struct pr_tok *toks, size_t len, size_t *pos,
                         uint8_t min_bp, struct pr_node *pool, uint16_t *count,
                         uint16_t cap) {
  if (*pos >= len || *count >= cap)
    return 0xffffu;
  struct pr_tok t = toks[(*pos)++];
  uint16_t lhs = 0xffffu;
  if (t.kind == PR_NUM) {
    lhs = (*count)++;
    pool[lhs] = (struct pr_node){PR_NUM, t.val, 0xffffu, 0xffffu};
  } else if (t.kind == PR_SUB) {
    uint16_t sub = pratt_build_ast(toks, len, pos, 25, pool, count, cap);
    if (*count < cap) {
      lhs = (*count)++;
      pool[lhs] = (struct pr_node){PR_NEG, 0, sub, 0xffffu};
    }
  } else if (t.kind == PR_LP) {
    lhs = pratt_build_ast(toks, len, pos, 0, pool, count, cap);
    if (*pos < len && toks[*pos].kind == PR_RP)
      ++(*pos);
  }
  while (*pos < len && *count < cap) {
    uint8_t op = toks[*pos].kind;
    uint16_t p = bp_packed_lookup(op);
    uint8_t lbp = (uint8_t)(p >> 8);
    if (lbp == 0u || lbp < min_bp)
      break;
    ++(*pos);
    uint16_t rhs = pratt_build_ast(toks, len, pos, (uint8_t)(p & 0xffu), pool,
                                   count, cap);
    uint16_t id = (*count)++;
    pool[id] = (struct pr_node){op, 0, lhs, rhs};
    lhs = id;
  }
  return lhs;
}

void pratt_emit_rpn(const struct pr_tok *toks, size_t len, size_t *pos,
                    uint8_t min_bp, struct pr_tok *out, size_t *out_len,
                    size_t cap) {
  if (*pos >= len)
    return;
  struct pr_tok t = toks[(*pos)++];
  if (t.kind == PR_NUM) {
    if (*out_len < cap)
      out[(*out_len)++] = t;
  } else if (t.kind == PR_SUB) {
    pratt_emit_rpn(toks, len, pos, 25, out, out_len, cap);
    if (*out_len < cap)
      out[(*out_len)++] = (struct pr_tok){PR_NEG, 0};
  } else if (t.kind == PR_LP) {
    pratt_emit_rpn(toks, len, pos, 0, out, out_len, cap);
    if (*pos < len && toks[*pos].kind == PR_RP)
      ++(*pos);
  }
  while (*pos < len) {
    uint8_t op = toks[*pos].kind;
    uint8_t lbp = 0, rbp = 0;
    bp_pair_table(op, &lbp, &rbp);
    if (lbp == 0u || lbp < min_bp)
      break;
    ++(*pos);
    pratt_emit_rpn(toks, len, pos, rbp, out, out_len, cap);
    if (*out_len < cap)
      out[(*out_len)++] = (struct pr_tok){op, 0};
  }
}

int main(int argc, char **argv) {
  uint32_t x = (uint32_t)argc;
  struct pr_tok toks[15] = {
      {PR_SUB, 0},     {PR_LP, 0},  {PR_NUM, x + 2u}, {PR_ADD, 0},
      {PR_NUM, x + 4u}, {PR_RP, 0}, {PR_MUL, 0},      {PR_NUM, 3u},
      {PR_SUB, 0},     {PR_NUM, 2u}, {PR_POW, 0},     {PR_NUM, 2u},
      {PR_POW, 0},     {PR_NUM, (x & 1u) + 1u}, {PR_ADD, 0}};
  size_t p1 = 0, p2 = 0, p3 = 0, p4 = 0, p5 = 0, rlen = 0;
  uint8_t err = 0;
  uint32_t acc = pratt_eval_switch(toks, 14, &p1, 0, &err);
  acc += pratt_eval_table(toks, 14, &p2, 0, &err);
  acc += pratt_eval_packed(toks, 14, &p3, 0, &err);
  acc += pratt_eval_iterative(toks, 14, &err);
  struct pr_node pool[64];
  uint16_t count = 0;
  uint16_t root = pratt_build_ast(toks, 14, &p4, 0, pool, &count, 64);
  for (uint16_t i = 0; i < count; ++i)
    acc += pool[i].kind + pool[i].val;
  acc += root;
  struct pr_tok rpn[32];
  pratt_emit_rpn(toks, 14, &p5, 0, rpn, &rlen, 32);
  for (size_t i = 0; i < rlen; ++i)
    acc += rpn[i].kind + rpn[i].val;
  return (int)((acc + err) & 0x7fu) + (argv[0][0] == 0);
}
