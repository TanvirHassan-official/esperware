#include <stddef.h>
#include <stdint.h>

enum char_class {
  CC_OTHER = 0,
  CC_WS = 1,
  CC_DIGIT = 2,
  CC_ALPHA = 3,
  CC_OP = 4,
  CC_PUNCT = 5
};

struct lex_token {
  uint8_t kind;
  uint16_t start;
  uint16_t len;
  uint32_t value;
};

// Contrast: char classification (branch/LUT/bitmask), scanning, int parsing, keyword lookup, lexer dispatch.
uint8_t classify_branch(uint8_t ch) {
  if (ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r')
    return CC_WS;
  if (ch >= '0' && ch <= '9')
    return CC_DIGIT;
  if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || ch == '_')
    return CC_ALPHA;
  if (ch == '+' || ch == '-' || ch == '*' || ch == '/' || ch == '=' ||
      ch == '!' || ch == '<' || ch == '>' || ch == '&' || ch == '|')
    return CC_OP;
  if (ch == '(' || ch == ')' || ch == '{' || ch == '}' || ch == ';' ||
      ch == ',')
    return CC_PUNCT;
  return CC_OTHER;
}

uint8_t classify_table(uint8_t ch, const uint8_t *lut) {
  return lut[ch];
}

uint8_t classify_bitmask(uint8_t ch) {
  const uint64_t ws_lo = (1ULL << 9) | (1ULL << 10) | (1ULL << 13) | (1ULL << 32);
  const uint64_t dig_lo = 0x03ff000000000000ULL;
  const uint64_t op_lo = (1ULL << 33) | (1ULL << 38) | (1ULL << 42) |
                         (1ULL << 43) | (1ULL << 45) | (1ULL << 47) |
                         (1ULL << 60) | (1ULL << 61) | (1ULL << 62);
  const uint64_t pun_lo = (1ULL << 40) | (1ULL << 41) | (1ULL << 44) | (1ULL << 59);
  if (ch < 64u) {
    uint64_t bit = 1ULL << ch;
    if (ws_lo & bit)
      return CC_WS;
    if (dig_lo & bit)
      return CC_DIGIT;
    if (op_lo & bit)
      return CC_OP;
    if (pun_lo & bit)
      return CC_PUNCT;
    return CC_OTHER;
  }
  if (ch < 128u) {
    uint64_t bit = 1ULL << (ch - 64u);
    const uint64_t alpha_hi = 0x07fffffe87fffffeULL;
    if (alpha_hi & bit)
      return CC_ALPHA;
    if (ch == '|')
      return CC_OP;
    if (ch == '{' || ch == '}')
      return CC_PUNCT;
  }
  return CC_OTHER;
}

size_t skip_ws_index(const uint8_t *src, size_t len, size_t pos) {
  while (pos < len) {
    uint8_t ch = src[pos];
    if (ch != ' ' && ch != '\t' && ch != '\n' && ch != '\r')
      break;
    ++pos;
  }
  return pos;
}

size_t skip_ws_pointer(const uint8_t *src, size_t len, size_t pos) {
  const uint8_t *end = src + len;
  const uint8_t *p = src + pos;
  while (p < end && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r'))
    ++p;
  return (size_t)(p - src);
}

size_t scan_ident_index(const uint8_t *src, size_t len, size_t pos) {
  while (pos < len) {
    uint8_t c = classify_branch(src[pos]);
    if (c != CC_ALPHA && c != CC_DIGIT)
      break;
    ++pos;
  }
  return pos;
}

size_t scan_ident_lut(const uint8_t *src, size_t len, size_t pos,
                      const uint8_t *lut) {
  while (pos < len) {
    uint8_t c = lut[src[pos]];
    if (c != CC_ALPHA && c != CC_DIGIT)
      break;
    ++pos;
  }
  return pos;
}

size_t scan_uint_muladd(const uint8_t *src, size_t len, size_t pos,
                        uint32_t *out) {
  uint32_t val = 0;
  while (pos < len && src[pos] >= '0' && src[pos] <= '9') {
    val = val * 10u + (uint32_t)(src[pos] - '0');
    ++pos;
  }
  *out = val;
  return pos;
}

size_t scan_uint_shiftadd(const uint8_t *src, size_t len, size_t pos,
                          uint32_t *out) {
  uint32_t val = 0;
  while (pos < len && src[pos] >= '0' && src[pos] <= '9') {
    val = (val << 3) + (val << 1) + (uint32_t)(src[pos] - '0');
    ++pos;
  }
  *out = val;
  return pos;
}

size_t scan_op_nested_switch(const uint8_t *src, size_t len, size_t pos,
                             uint8_t *op) {
  uint8_t a = src[pos];
  uint8_t b = (pos + 1u < len) ? src[pos + 1u] : 0u;
  switch (a) {
  case '=':
    if (b == '=') {
      *op = 20;
      return pos + 2u;
    }
    *op = 10;
    return pos + 1u;
  case '!':
    if (b == '=') {
      *op = 21;
      return pos + 2u;
    }
    *op = 11;
    return pos + 1u;
  case '<':
    if (b == '=') {
      *op = 22;
      return pos + 2u;
    }
    *op = 12;
    return pos + 1u;
  case '>':
    if (b == '=') {
      *op = 23;
      return pos + 2u;
    }
    *op = 13;
    return pos + 1u;
  default:
    *op = (uint8_t)(a & 0x1fu);
    return pos + 1u;
  }
}

size_t scan_op_packed_cmp(const uint8_t *src, size_t len, size_t pos,
                          uint8_t *op) {
  uint8_t a = src[pos];
  if (pos + 1u < len) {
    uint16_t pair = (uint16_t)(((uint16_t)a << 8) | (uint16_t)src[pos + 1u]);
    switch (pair) {
    case 0x3d3du:
      *op = 20;
      return pos + 2u;
    case 0x213du:
      *op = 21;
      return pos + 2u;
    case 0x3c3du:
      *op = 22;
      return pos + 2u;
    case 0x3e3du:
      *op = 23;
      return pos + 2u;
    case 0x2626u:
      *op = 24;
      return pos + 2u;
    case 0x7c7cu:
      *op = 25;
      return pos + 2u;
    default:
      break;
    }
  }
  *op = (uint8_t)(a & 0x1fu);
  return pos + 1u;
}

uint8_t keyword_len_switch(const uint8_t *src, size_t len) {
  switch (len) {
  case 2:
    if (src[0] == 'i' && src[1] == 'f')
      return 1;
    break;
  case 3:
    if (src[0] == 'f' && src[1] == 'o' && src[2] == 'r')
      return 2;
    if (src[0] == 'l' && src[1] == 'e' && src[2] == 't')
      return 3;
    break;
  case 4:
    if (src[0] == 'e' && src[1] == 'l' && src[2] == 's' && src[3] == 'e')
      return 4;
    break;
  case 5:
    if (src[0] == 'w' && src[1] == 'h' && src[2] == 'i' && src[3] == 'l' &&
        src[4] == 'e')
      return 5;
    break;
  default:
    break;
  }
  return 0;
}

uint8_t keyword_hash_probe(const uint8_t *src, size_t len) {
  static const char *const words[4] = {"if", "for", "else", "while"};
  static const uint8_t wlen[4] = {2, 3, 4, 5};
  static const uint8_t wid[4] = {1, 2, 4, 5};
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < len; ++i)
    h = (h ^ src[i]) * 16777619u;
  uint32_t idx = h & 3u;
  for (uint32_t step = 0; step < 4u; ++step) {
    uint32_t k = (idx + step) & 3u;
    if (wlen[k] == len) {
      size_t j = 0;
      while (j < len && src[j] == (uint8_t)words[k][j])
        ++j;
      if (j == len)
        return wid[k];
    }
  }
  return 0;
}

size_t tokenize_switch(const uint8_t *src, size_t len, struct lex_token *out,
                       size_t cap) {
  size_t pos = 0;
  size_t count = 0;
  while (pos < len && count < cap) {
    pos = skip_ws_index(src, len, pos);
    if (pos >= len)
      break;
    uint8_t c = classify_branch(src[pos]);
    struct lex_token tok = {c, (uint16_t)pos, 1, 0};
    switch (c) {
    case CC_ALPHA: {
      size_t end = scan_ident_index(src, len, pos);
      tok.len = (uint16_t)(end - pos);
      tok.value = keyword_len_switch(src + pos, tok.len);
      pos = end;
      break;
    }
    case CC_DIGIT: {
      size_t end = scan_uint_muladd(src, len, pos, &tok.value);
      tok.len = (uint16_t)(end - pos);
      pos = end;
      break;
    }
    case CC_OP: {
      uint8_t op = 0;
      size_t end = scan_op_nested_switch(src, len, pos, &op);
      tok.len = (uint16_t)(end - pos);
      tok.value = op;
      pos = end;
      break;
    }
    default:
      tok.value = src[pos];
      ++pos;
      break;
    }
    out[count++] = tok;
  }
  return count;
}

size_t tokenize_table(const uint8_t *src, size_t len, const uint8_t *lut,
                      struct lex_token *out, size_t cap) {
  size_t pos = 0;
  size_t count = 0;
  while (pos < len && count < cap) {
    pos = skip_ws_pointer(src, len, pos);
    if (pos >= len)
      break;
    uint8_t c = lut[src[pos]];
    struct lex_token tok = {c, (uint16_t)pos, 1, 0};
    if (c == CC_ALPHA) {
      size_t end = scan_ident_lut(src, len, pos, lut);
      tok.len = (uint16_t)(end - pos);
      tok.value = keyword_hash_probe(src + pos, tok.len);
      pos = end;
    } else if (c == CC_DIGIT) {
      size_t end = scan_uint_shiftadd(src, len, pos, &tok.value);
      tok.len = (uint16_t)(end - pos);
      pos = end;
    } else if (c == CC_OP) {
      uint8_t op = 0;
      size_t end = scan_op_packed_cmp(src, len, pos, &op);
      tok.len = (uint16_t)(end - pos);
      tok.value = op;
      pos = end;
    } else {
      tok.value = src[pos];
      ++pos;
    }
    out[count++] = tok;
  }
  return count;
}

int main(int argc, char **argv) {
  uint8_t lut[256];
  uint32_t acc = 0;
  for (size_t i = 0; i < 256; ++i) {
    uint8_t b = classify_branch((uint8_t)i);
    uint8_t m = classify_bitmask((uint8_t)i);
    lut[i] = b;
    acc += (uint32_t)(b ^ m);
  }
  const uint8_t seed[] = "if x1 == 42 let y = x1 + 7; else while (y >= 0) y--;";
  uint8_t src[64];
  size_t n = sizeof(src);
  uint8_t tweak = (uint8_t)((unsigned)argc & 7u);
  for (size_t i = 0; i < n; ++i) {
    uint8_t ch = seed[i % (sizeof(seed) - 1u)];
    if (ch >= '0' && ch <= '9')
      ch = (uint8_t)('0' + (((unsigned)(ch - '0') + tweak) % 10u));
    src[i] = ch;
  }
  acc += classify_table(src[argc & 63], lut);
  struct lex_token t1[64];
  struct lex_token t2[64];
  size_t c1 = tokenize_switch(src, n, t1, 64);
  size_t c2 = tokenize_table(src, n, lut, t2, 64);
  for (size_t i = 0; i < c1; ++i)
    acc += t1[i].value + t1[i].kind + t1[i].len;
  for (size_t i = 0; i < c2; ++i)
    acc ^= (t2[i].value << 1) + t2[i].kind;
  return (int)((acc + (uint32_t)(c1 ^ c2)) & 0x7fu) + (argv[0][0] == 0);
}
