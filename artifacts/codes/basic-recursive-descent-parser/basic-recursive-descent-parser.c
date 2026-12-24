#include <stddef.h>
#include <stdint.h>

enum rd_kind {
  RD_NUM = 0,
  RD_ADD = 1,
  RD_SUB = 2,
  RD_MUL = 3,
  RD_DIV = 4,
  RD_POW = 5,
  RD_LP = 6,
  RD_RP = 7
};

struct rd_tok {
  uint8_t kind;
  uint32_t val;
};

struct rd_cursor {
  const struct rd_tok *toks;
  size_t len;
  size_t pos;
  uint8_t err;
};

struct rd_node {
  uint8_t kind;
  uint32_t val;
  uint16_t left;
  uint16_t right;
};

uint32_t rd_parse_add_left(struct rd_cursor *c);
uint16_t rd_build_ast_expr(struct rd_cursor *c, struct rd_node *pool,
                           uint16_t *count, uint16_t cap);

// Contrast: recursive vs loop unary/tail-add, struct vs pointer cursor, level fns vs prec loop, eval vs AST.
uint32_t rd_parse_primary(struct rd_cursor *c) {
  if (c->pos >= c->len) {
    c->err = 1;
    return 0;
  }
  struct rd_tok t = c->toks[c->pos++];
  if (t.kind == RD_NUM)
    return t.val;
  if (t.kind == RD_LP) {
    uint32_t v = rd_parse_add_left(c);
    if (c->pos < c->len && c->toks[c->pos].kind == RD_RP)
      ++c->pos;
    else
      c->err = 1;
    return v;
  }
  c->err = 1;
  return 0;
}

uint32_t rd_parse_unary_rec(struct rd_cursor *c) {
  if (c->pos < c->len && c->toks[c->pos].kind == RD_SUB) {
    ++c->pos;
    return 0u - rd_parse_unary_rec(c);
  }
  return rd_parse_primary(c);
}

uint32_t rd_parse_unary_loop(struct rd_cursor *c) {
  uint32_t neg = 0;
  while (c->pos < c->len && c->toks[c->pos].kind == RD_SUB) {
    ++c->pos;
    neg ^= 1u;
  }
  uint32_t v = rd_parse_primary(c);
  uint32_t mask = 0u - neg;
  return (v ^ mask) - mask;
}

uint32_t rd_parse_pow_right(struct rd_cursor *c) {
  uint32_t base = rd_parse_unary_rec(c);
  if (c->pos < c->len && c->toks[c->pos].kind == RD_POW) {
    ++c->pos;
    uint32_t exp = rd_parse_pow_right(c) & 7u;
    uint32_t res = 1u;
    for (uint32_t i = 0; i < exp; ++i)
      res *= base;
    return res;
  }
  return base;
}

uint32_t rd_parse_mul_left(struct rd_cursor *c) {
  uint32_t lhs = rd_parse_pow_right(c);
  while (c->pos < c->len) {
    uint8_t k = c->toks[c->pos].kind;
    if (k != RD_MUL && k != RD_DIV)
      break;
    ++c->pos;
    uint32_t rhs = rd_parse_pow_right(c);
    lhs = (k == RD_MUL) ? (lhs * rhs) : (rhs == 0u ? 0u : lhs / rhs);
  }
  return lhs;
}

uint32_t rd_parse_add_left(struct rd_cursor *c) {
  uint32_t lhs = rd_parse_mul_left(c);
  while (c->pos < c->len) {
    uint8_t k = c->toks[c->pos].kind;
    if (k != RD_ADD && k != RD_SUB)
      break;
    ++c->pos;
    uint32_t rhs = rd_parse_mul_left(c);
    lhs = (k == RD_ADD) ? (lhs + rhs) : (lhs - rhs);
  }
  return lhs;
}

uint32_t rd_parse_expr_rec(const struct rd_tok *toks, size_t len,
                           uint8_t *err) {
  struct rd_cursor c = {toks, len, 0, 0};
  uint32_t v = rd_parse_add_left(&c);
  if (c.pos != len)
    c.err = 1;
  *err = c.err;
  return v;
}

uint32_t rd_parse_add_tail(struct rd_cursor *c, uint32_t lhs) {
  if (c->pos >= c->len)
    return lhs;
  uint8_t k = c->toks[c->pos].kind;
  if (k != RD_ADD && k != RD_SUB)
    return lhs;
  ++c->pos;
  uint32_t rhs = rd_parse_mul_left(c);
  uint32_t next = (k == RD_ADD) ? (lhs + rhs) : (lhs - rhs);
  return rd_parse_add_tail(c, next);
}

uint32_t rd_parse_expr_ptr(const struct rd_tok **p, const struct rd_tok *end,
                           uint8_t *err);

uint32_t rd_parse_factor_ptr(const struct rd_tok **p, const struct rd_tok *end,
                             uint8_t *err) {
  if (*p >= end) {
    *err = 1;
    return 0;
  }
  struct rd_tok t = *(*p)++;
  if (t.kind == RD_NUM)
    return t.val;
  if (t.kind == RD_SUB)
    return 0u - rd_parse_factor_ptr(p, end, err);
  if (t.kind == RD_LP) {
    uint32_t v = rd_parse_expr_ptr(p, end, err);
    if (*p < end && (*p)->kind == RD_RP)
      ++(*p);
    else
      *err = 1;
    return v;
  }
  *err = 1;
  return 0;
}

uint32_t rd_parse_expr_ptr(const struct rd_tok **p, const struct rd_tok *end,
                           uint8_t *err) {
  uint32_t lhs = rd_parse_factor_ptr(p, end, err);
  while (*p < end) {
    uint8_t k = (*p)->kind;
    if (k != RD_ADD && k != RD_SUB && k != RD_MUL && k != RD_DIV)
      break;
    ++(*p);
    uint32_t rhs = rd_parse_factor_ptr(p, end, err);
    if (k == RD_ADD)
      lhs += rhs;
    else if (k == RD_SUB)
      lhs -= rhs;
    else if (k == RD_MUL)
      lhs *= rhs;
    else
      lhs = rhs == 0u ? 0u : lhs / rhs;
  }
  return lhs;
}

uint32_t rd_parse_expr_prec_loop(struct rd_cursor *c, uint8_t level) {
  if (level >= 3u)
    return rd_parse_unary_loop(c);
  uint32_t lhs = rd_parse_expr_prec_loop(c, (uint8_t)(level + 1u));
  while (c->pos < c->len) {
    uint8_t k = c->toks[c->pos].kind;
    uint8_t match = (level == 0u && (k == RD_ADD || k == RD_SUB)) ||
                    (level == 1u && (k == RD_MUL || k == RD_DIV)) ||
                    (level == 2u && k == RD_POW);
    if (!match)
      break;
    ++c->pos;
    uint32_t rhs = rd_parse_expr_prec_loop(
        c, level == 2u ? 2u : (uint8_t)(level + 1u));
    if (k == RD_ADD)
      lhs += rhs;
    else if (k == RD_SUB)
      lhs -= rhs;
    else if (k == RD_MUL)
      lhs *= rhs;
    else if (k == RD_DIV)
      lhs = rhs == 0u ? 0u : lhs / rhs;
    else {
      uint32_t e = rhs & 7u, r = 1u;
      for (uint32_t i = 0; i < e; ++i)
        r *= lhs;
      lhs = r;
    }
  }
  return lhs;
}

uint16_t rd_build_ast_primary(struct rd_cursor *c, struct rd_node *pool,
                              uint16_t *count, uint16_t cap) {
  if (c->pos >= c->len || *count >= cap) {
    c->err = 1;
    return 0xffffu;
  }
  struct rd_tok t = c->toks[c->pos++];
  if (t.kind == RD_NUM) {
    uint16_t id = (*count)++;
    pool[id] = (struct rd_node){RD_NUM, t.val, 0xffffu, 0xffffu};
    return id;
  }
  if (t.kind == RD_LP) {
    uint16_t inner = rd_build_ast_expr(c, pool, count, cap);
    if (c->pos < c->len && c->toks[c->pos].kind == RD_RP)
      ++c->pos;
    else
      c->err = 1;
    return inner;
  }
  c->err = 1;
  return 0xffffu;
}

uint16_t rd_build_ast_expr(struct rd_cursor *c, struct rd_node *pool,
                           uint16_t *count, uint16_t cap) {
  uint16_t lhs = rd_build_ast_primary(c, pool, count, cap);
  while (c->pos < c->len && *count < cap) {
    uint8_t k = c->toks[c->pos].kind;
    if (k != RD_ADD && k != RD_SUB && k != RD_MUL)
      break;
    ++c->pos;
    uint16_t rhs = rd_build_ast_primary(c, pool, count, cap);
    uint16_t id = (*count)++;
    pool[id] = (struct rd_node){k, 0, lhs, rhs};
    lhs = id;
  }
  return lhs;
}

uint32_t rd_eval_ast_stack(const struct rd_node *pool, uint16_t root,
                           uint16_t count) {
  if (root >= count || count > 64u)
    return 0;
  uint16_t order[64];
  uint16_t visit[64];
  size_t vn = 0;
  size_t on = 0;
  visit[vn++] = root;
  while (vn > 0 && on < 64u) {
    uint16_t id = visit[--vn];
    order[on++] = id;
    if (pool[id].left < count && vn < 64u)
      visit[vn++] = pool[id].left;
    if (pool[id].right < count && vn < 64u)
      visit[vn++] = pool[id].right;
  }
  uint32_t vals[64] = {0};
  for (size_t i = on; i > 0; --i) {
    uint16_t id = order[i - 1u];
    const struct rd_node *nd = &pool[id];
    if (nd->kind == RD_NUM)
      vals[id] = nd->val;
    else if (nd->left < count && nd->right < count) {
      uint32_t a = vals[nd->left], b = vals[nd->right];
      vals[id] = nd->kind == RD_ADD ? (a + b)
                 : nd->kind == RD_SUB ? (a - b)
                                      : (a * b);
    }
  }
  return vals[root];
}

int main(int argc, char **argv) {
  uint32_t x = (uint32_t)argc;
  struct rd_tok toks[15] = {
      {RD_SUB, 0},     {RD_LP, 0},  {RD_NUM, x + 3u}, {RD_ADD, 0},
      {RD_NUM, x + 2u}, {RD_RP, 0}, {RD_MUL, 0},      {RD_NUM, 4u},
      {RD_SUB, 0},     {RD_NUM, 2u}, {RD_POW, 0},     {RD_NUM, 2u},
      {RD_ADD, 0},     {RD_NUM, 7u}, {RD_DIV, 0}};
  struct rd_tok simple[9] = {
      {RD_LP, 0}, {RD_NUM, x + 5u}, {RD_ADD, 0}, {RD_NUM, 3u}, {RD_RP, 0},
      {RD_MUL, 0}, {RD_NUM, 2u},    {RD_SUB, 0}, {RD_NUM, x + 1u}};
  uint8_t err = 0;
  uint32_t acc = rd_parse_expr_rec(toks, 14, &err);
  struct rd_cursor c1 = {toks, 14, 0, 0};
  uint32_t first_term = rd_parse_mul_left(&c1);
  acc += rd_parse_add_tail(&c1, first_term);
  struct rd_cursor c2 = {toks, 14, 0, 0};
  acc += rd_parse_expr_prec_loop(&c2, 0);
  const struct rd_tok *p = simple;
  acc += rd_parse_expr_ptr(&p, simple + 9, &err);
  struct rd_cursor c3 = {simple, 9, 0, 0};
  struct rd_node pool[64];
  uint16_t count = 0;
  uint16_t root = rd_build_ast_expr(&c3, pool, &count, 64);
  acc += rd_eval_ast_stack(pool, root, count);
  return (int)((acc + err + c1.err + c2.err + c3.err) & 0x7fu) +
         (argv[0][0] == 0);
}
