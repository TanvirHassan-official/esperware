#include <stddef.h>
#include <stdint.h>

enum sy_kind {
  SY_NUM = 0,
  SY_ADD = 1,
  SY_SUB = 2,
  SY_MUL = 3,
  SY_DIV = 4,
  SY_POW = 5,
  SY_LPAREN = 6,
  SY_RPAREN = 7,
  SY_UMINUS = 8
};

struct sy_tok {
  uint8_t kind;
  uint32_t value;
};

// Contrast: operator metadata (switch/table/packed/mask), shunting-yard variants, RPN eval.
uint8_t prec_switch(uint8_t op) {
  switch (op) {
  case SY_ADD:
  case SY_SUB:
    return 1;
  case SY_MUL:
  case SY_DIV:
    return 2;
  case SY_POW:
    return 3;
  case SY_UMINUS:
    return 4;
  default:
    return 0;
  }
}

uint8_t prec_table(uint8_t op) {
  static const uint8_t tbl[9] = {0, 1, 1, 2, 2, 3, 0, 0, 4};
  return op < 9u ? tbl[op] : 0u;
}

uint8_t op_meta_packed(uint8_t op) {
  // Low 3 bits: precedence. Bit 3: right-associative flag.
  static const uint8_t meta[9] = {0, 1, 1, 2, 2, 11, 0, 0, 12};
  return op < 9u ? meta[op] : 0u;
}

uint8_t is_right_assoc_branch(uint8_t op) {
  return (op == SY_POW || op == SY_UMINUS) ? 1u : 0u;
}

uint8_t is_right_assoc_mask(uint8_t op) {
  const uint32_t mask = (1u << SY_POW) | (1u << SY_UMINUS);
  return op < 16u ? (uint8_t)((mask >> op) & 1u) : 0u;
}

size_t sy_convert_basic(const struct sy_tok *in, size_t n, struct sy_tok *out,
                        size_t cap) {
  struct sy_tok ops[64];
  size_t sp = 0;
  size_t out_n = 0;
  for (size_t i = 0; i < n; ++i) {
    struct sy_tok t = in[i];
    if (t.kind == SY_NUM) {
      if (out_n < cap)
        out[out_n++] = t;
    } else if (t.kind >= SY_ADD && t.kind <= SY_DIV) {
      uint8_t p = prec_switch(t.kind);
      while (sp > 0 && prec_switch(ops[sp - 1u].kind) >= p) {
        if (out_n < cap)
          out[out_n++] = ops[--sp];
        else
          --sp;
      }
      if (sp < 64u)
        ops[sp++] = t;
    }
  }
  while (sp > 0 && out_n < cap)
    out[out_n++] = ops[--sp];
  return out_n;
}

size_t sy_convert_assoc(const struct sy_tok *in, size_t n, struct sy_tok *out,
                        size_t cap) {
  struct sy_tok ops[64];
  size_t sp = 0;
  size_t out_n = 0;
  for (size_t i = 0; i < n; ++i) {
    struct sy_tok t = in[i];
    if (t.kind == SY_NUM) {
      if (out_n < cap)
        out[out_n++] = t;
    } else if (t.kind >= SY_ADD && t.kind <= SY_POW) {
      uint8_t m = op_meta_packed(t.kind);
      uint8_t p = (uint8_t)(m & 7u);
      uint8_t rassoc = (uint8_t)(m >> 3);
      while (sp > 0) {
        uint8_t tp = (uint8_t)(op_meta_packed(ops[sp - 1u].kind) & 7u);
        if (tp > p || (tp == p && !rassoc)) {
          if (out_n < cap)
            out[out_n++] = ops[--sp];
          else
            --sp;
        } else {
          break;
        }
      }
      if (sp < 64u)
        ops[sp++] = t;
    }
  }
  while (sp > 0 && out_n < cap)
    out[out_n++] = ops[--sp];
  return out_n;
}

size_t sy_convert_parens(const struct sy_tok *in, size_t n, struct sy_tok *out,
                         size_t cap) {
  struct sy_tok ops[64];
  size_t sp = 0;
  size_t out_n = 0;
  for (size_t i = 0; i < n; ++i) {
    struct sy_tok t = in[i];
    if (t.kind == SY_NUM) {
      if (out_n < cap)
        out[out_n++] = t;
    } else if (t.kind == SY_LPAREN) {
      if (sp < 64u)
        ops[sp++] = t;
    } else if (t.kind == SY_RPAREN) {
      while (sp > 0 && ops[sp - 1u].kind != SY_LPAREN && out_n < cap)
        out[out_n++] = ops[--sp];
      if (sp > 0 && ops[sp - 1u].kind == SY_LPAREN)
        --sp;
    } else if (t.kind >= SY_ADD && t.kind <= SY_POW) {
      uint8_t p = prec_table(t.kind);
      uint8_t ra = is_right_assoc_mask(t.kind);
      while (sp > 0 && ops[sp - 1u].kind != SY_LPAREN) {
        uint8_t tp = prec_table(ops[sp - 1u].kind);
        if (!(tp > p || (tp == p && !ra)))
          break;
        if (out_n < cap)
          out[out_n++] = ops[--sp];
        else
          --sp;
      }
      if (sp < 64u)
        ops[sp++] = t;
    }
  }
  while (sp > 0 && out_n < cap) {
    if (ops[--sp].kind != SY_LPAREN)
      out[out_n++] = ops[sp];
  }
  return out_n;
}

size_t sy_convert_pointer_stack(const struct sy_tok *in, size_t n,
                                struct sy_tok *out, size_t cap) {
  struct sy_tok ops[64];
  struct sy_tok *sp = ops;
  struct sy_tok *op_end = ops + 64;
  struct sy_tok *dst = out;
  struct sy_tok *dst_end = out + cap;
  for (const struct sy_tok *p = in; p < in + n; ++p) {
    if (p->kind == SY_NUM) {
      if (dst < dst_end)
        *dst++ = *p;
    } else if (p->kind == SY_LPAREN) {
      if (sp < op_end)
        *sp++ = *p;
    } else if (p->kind == SY_RPAREN) {
      while (sp > ops && (sp - 1)->kind != SY_LPAREN && dst < dst_end)
        *dst++ = *--sp;
      if (sp > ops)
        --sp;
    } else {
      uint8_t pr = prec_table(p->kind);
      uint8_t ra = is_right_assoc_branch(p->kind);
      while (sp > ops && (sp - 1)->kind != SY_LPAREN && dst < dst_end) {
        uint8_t tp = prec_table((sp - 1)->kind);
        if (!(tp > pr || (tp == pr && !ra)))
          break;
        *dst++ = *--sp;
      }
      if (sp < op_end)
        *sp++ = *p;
    }
  }
  while (sp > ops && dst < dst_end) {
    struct sy_tok t = *--sp;
    if (t.kind != SY_LPAREN)
      *dst++ = t;
  }
  return (size_t)(dst - out);
}

size_t sy_convert_unary(const struct sy_tok *in, size_t n, struct sy_tok *out,
                        size_t cap) {
  struct sy_tok ops[64];
  size_t sp = 0;
  size_t out_n = 0;
  uint8_t expect_operand = 1;
  for (size_t i = 0; i < n; ++i) {
    struct sy_tok t = in[i];
    if (t.kind == SY_NUM) {
      if (out_n < cap)
        out[out_n++] = t;
      expect_operand = 0;
    } else if (t.kind == SY_LPAREN) {
      if (sp < 64u)
        ops[sp++] = t;
      expect_operand = 1;
    } else if (t.kind == SY_RPAREN) {
      while (sp > 0 && ops[sp - 1u].kind != SY_LPAREN && out_n < cap)
        out[out_n++] = ops[--sp];
      if (sp > 0)
        --sp;
      expect_operand = 0;
    } else {
      if (t.kind == SY_SUB && expect_operand)
        t.kind = SY_UMINUS;
      uint8_t pr = prec_switch(t.kind);
      uint8_t ra = is_right_assoc_mask(t.kind);
      while (sp > 0 && ops[sp - 1u].kind != SY_LPAREN && out_n < cap) {
        uint8_t tp = prec_switch(ops[sp - 1u].kind);
        if (!(tp > pr || (tp == pr && !ra)))
          break;
        out[out_n++] = ops[--sp];
      }
      if (sp < 64u)
        ops[sp++] = t;
      expect_operand = 1;
    }
  }
  while (sp > 0 && out_n < cap)
    if (ops[--sp].kind != SY_LPAREN)
      out[out_n++] = ops[sp];
  return out_n;
}

uint32_t eval_rpn_switch(const struct sy_tok *rpn, size_t n) {
  uint32_t st[64];
  size_t sp = 0;
  for (size_t i = 0; i < n; ++i) {
    uint8_t k = rpn[i].kind;
    if (k == SY_NUM) {
      if (sp < 64u)
        st[sp++] = rpn[i].value;
    } else if (k == SY_UMINUS) {
      if (sp > 0)
        st[sp - 1u] = 0u - st[sp - 1u];
    } else if (sp >= 2u) {
      uint32_t b = st[--sp];
      uint32_t a = st[--sp];
      uint32_t res = 0;
      switch (k) {
      case SY_ADD:
        res = a + b;
        break;
      case SY_SUB:
        res = a - b;
        break;
      case SY_MUL:
        res = a * b;
        break;
      case SY_DIV:
        res = b == 0u ? 0u : a / b;
        break;
      case SY_POW: {
        uint32_t e = b & 7u;
        res = 1u;
        for (uint32_t j = 0; j < e; ++j)
          res *= a;
        break;
      }
      default:
        break;
      }
      st[sp++] = res;
    }
  }
  return sp > 0 ? st[sp - 1u] : 0u;
}

uint32_t eval_rpn_branchless_addsub(const struct sy_tok *rpn, size_t n) {
  uint32_t st[64];
  size_t sp = 0;
  for (size_t i = 0; i < n; ++i) {
    uint8_t k = rpn[i].kind;
    if (k == SY_NUM) {
      if (sp < 64u)
        st[sp++] = rpn[i].value;
    } else if (k == SY_UMINUS && sp > 0) {
      st[sp - 1u] = 0u - st[sp - 1u];
    } else if (sp >= 2u) {
      uint32_t b = st[--sp];
      uint32_t a = st[--sp];
      uint32_t res = 0;
      if (k == SY_ADD || k == SY_SUB) {
        uint32_t mask = 0u - (uint32_t)(k == SY_SUB);
        res = a + ((b ^ mask) - mask);
      } else if (k == SY_MUL) {
        res = a * b;
      } else if (k == SY_DIV) {
        res = b == 0u ? 0u : a / b;
      } else if (k == SY_POW) {
        uint32_t e = b & 7u;
        res = 1u;
        while (e > 0u) {
          if (e & 1u)
            res *= a;
          a *= a;
          e >>= 1;
        }
      }
      st[sp++] = res;
    }
  }
  return sp > 0 ? st[sp - 1u] : 0u;
}

int main(int argc, char **argv) {
  uint32_t base = (uint32_t)argc;
  struct sy_tok expr[17] = {
      {SY_SUB, 0},     {SY_LPAREN, 0},  {SY_NUM, base + 2u},
      {SY_ADD, 0},     {SY_NUM, base + 5u}, {SY_RPAREN, 0},
      {SY_MUL, 0},     {SY_NUM, 3u},    {SY_SUB, 0},
      {SY_NUM, 2u},    {SY_POW, 0},     {SY_NUM, 2u},
      {SY_POW, 0},     {SY_NUM, (base & 3u) + 1u}, {SY_ADD, 0},
      {SY_NUM, 8u},    {SY_DIV, 0}};
  struct sy_tok flat[9] = {
      {SY_NUM, base + 3u}, {SY_ADD, 0}, {SY_NUM, base + 4u},
      {SY_MUL, 0},         {SY_NUM, 2u}, {SY_SUB, 0},
      {SY_NUM, 6u},        {SY_DIV, 0}, {SY_NUM, 3u}};
  struct sy_tok rpn1[32], rpn2[32], rpn3[32], rpn4[32], rpn5[32];
  size_t n1 = sy_convert_basic(flat, 9, rpn1, 32);
  size_t n2 = sy_convert_assoc(expr + 2, 13, rpn2, 32);
  size_t n3 = sy_convert_parens(expr + 1, 14, rpn3, 32);
  size_t n4 = sy_convert_pointer_stack(expr + 1, 14, rpn4, 32);
  size_t n5 = sy_convert_unary(expr, 15, rpn5, 32);
  uint32_t acc = eval_rpn_switch(rpn1, n1) + eval_rpn_switch(rpn2, n2) +
                 eval_rpn_branchless_addsub(rpn3, n3) +
                 eval_rpn_switch(rpn4, n4) +
                 eval_rpn_branchless_addsub(rpn5, n5);
  for (uint8_t op = 0; op < 9u; ++op)
    acc += (uint32_t)prec_switch(op) + (uint32_t)prec_table(op) +
           (uint32_t)op_meta_packed(op) + (uint32_t)is_right_assoc_branch(op) +
           (uint32_t)is_right_assoc_mask(op);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
