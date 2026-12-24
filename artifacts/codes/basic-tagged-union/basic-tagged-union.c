#include <stddef.h>
#include <stdint.h>

enum value_kind { VALUE_INT, VALUE_UINT, VALUE_FLOAT, VALUE_PAIR, VALUE_BYTES };

struct pair {
  uint32_t first;
  uint32_t second;
};

struct value {
  enum value_kind kind;
  union {
    int32_t i;
    uint32_t u;
    float f;
    struct pair pair;
    uint8_t bytes[8];
  } as;
};

enum number_kind { NUMBER_UINT, NUMBER_FLOAT };

struct number {
  enum number_kind kind;
  union {
    uint32_t u;
    float f;
  } as;
};

enum event_kind { EVENT_KEY, EVENT_CLICK };

union event {
  struct {
    uint32_t kind;
    uint32_t code;
  } key;
  struct {
    uint32_t kind;
    uint16_t x;
    uint16_t y;
  } click;
};

enum expr_kind { EXPR_LITERAL, EXPR_ADD, EXPR_MUL, EXPR_XOR };

struct expr {
  enum expr_kind kind;
  union {
    uint32_t literal;
    struct {
      uint8_t left;
      uint8_t right;
    } children;
  } as;
};

struct value construct_by_value(enum value_kind kind, uint32_t seed) {
  struct value out = {kind, {0}};
  switch (kind) {
  case VALUE_INT:
    out.as.i = (int32_t)(seed & 0xffffu) - 100;
    break;
  case VALUE_UINT:
    out.as.u = seed * 17u;
    break;
  case VALUE_FLOAT:
    out.as.f = (float)(seed & 0xffu) * 0.5f;
    break;
  case VALUE_PAIR:
    out.as.pair = (struct pair){seed, seed ^ 0x55u};
    break;
  case VALUE_BYTES:
    for (uint32_t i = 0; i < 8u; ++i)
      out.as.bytes[i] = (uint8_t)(seed + i);
    break;
  }
  return out;
}

uint32_t switch_on_tag(const struct value *v) {
  switch (v->kind) {
  case VALUE_INT:
    return (uint32_t)v->as.i + 11u;
  case VALUE_UINT:
    return v->as.u ^ 0xa5u;
  case VALUE_FLOAT:
    return (uint32_t)(v->as.f * 4.0f);
  case VALUE_PAIR:
    return v->as.pair.first * v->as.pair.second;
  case VALUE_BYTES:
    return (uint32_t)v->as.bytes[0] + v->as.bytes[7];
  default:
    return 0;
  }
}

uint32_t guarded_member_access(const struct value *v, uint32_t fallback) {
  if (v->kind == VALUE_UINT)
    return v->as.u;
  return fallback;
}

uint32_t tag_table_lookup(const struct value *v) {
  static const uint8_t payload_sizes[] = {4, 4, 4, 8, 8};
  return payload_sizes[v->kind];
}

uint32_t tag_set_bit_test(const struct value *v) {
  const uint32_t numeric_mask =
      (1u << VALUE_INT) | (1u << VALUE_UINT) | (1u << VALUE_FLOAT);
  return (numeric_mask >> (uint32_t)v->kind) & 1u;
}

uint32_t two_tag_equality(const struct value *a, const struct value *b) {
  if (a->kind != b->kind)
    return 0;
  switch (a->kind) {
  case VALUE_INT:
    return a->as.i == b->as.i;
  case VALUE_UINT:
    return a->as.u == b->as.u;
  case VALUE_FLOAT:
    return a->as.f == b->as.f;
  case VALUE_PAIR:
    return a->as.pair.first == b->as.pair.first &&
           a->as.pair.second == b->as.pair.second;
  case VALUE_BYTES:
    for (size_t i = 0; i < 8; ++i)
      if (a->as.bytes[i] != b->as.bytes[i])
        return 0;
    return 1;
  default:
    return 0;
  }
}

void retag_in_place(struct value *v) {
  if (v->kind != VALUE_INT)
    return;
  int32_t old = v->as.i;
  v->kind = VALUE_UINT;
  v->as.u = old < 0 ? 0u - (uint32_t)old : (uint32_t)old;
}

uint32_t register_passed_union(struct number n) {
  if (n.kind == NUMBER_FLOAT)
    return (uint32_t)(n.as.f + 1.5f);
  return n.as.u + 3u;
}

uint32_t common_initial_tag(const union event *e) {
  // The shared first member may be read through either struct.
  if (e->key.kind == EVENT_KEY)
    return e->key.code;
  return (uint32_t)e->click.x + ((uint32_t)e->click.y << 8);
}

uint32_t recursive_variant_eval(const struct expr *nodes, size_t index) {
  const struct expr *node = &nodes[index];
  if (node->kind == EXPR_LITERAL)
    return node->as.literal;
  uint32_t left = recursive_variant_eval(nodes, node->as.children.left);
  uint32_t right = recursive_variant_eval(nodes, node->as.children.right);
  if (node->kind == EXPR_ADD)
    return left + right;
  if (node->kind == EXPR_MUL)
    return left * right;
  return left ^ right;
}

int main(int argc, char **argv) {
  uint32_t salt = (uint32_t)argc + (uint8_t)argv[0][0];
  struct value values[64];
  for (uint32_t i = 0; i < 64u; ++i)
    values[i] = construct_by_value((enum value_kind)((i + salt) % 5u), i + salt);

  uint32_t total = 0;
  for (size_t i = 0; i < 64; ++i) {
    total += guarded_member_access(&values[i], salt);
    total += tag_table_lookup(&values[i]);
    total += tag_set_bit_test(&values[i]);
    total += two_tag_equality(&values[i], &values[(i + (size_t)argc * 5u) % 64u]);
    retag_in_place(&values[i]);
    total += switch_on_tag(&values[i]);
  }

  struct number number = {NUMBER_UINT, {salt}};
  if (argc & 1) {
    number.kind = NUMBER_FLOAT;
    number.as.f = (float)(salt & 0xffu);
  }

  union event event;
  if (salt & 2u) {
    event.key.kind = EVENT_KEY;
    event.key.code = salt * 3u;
  } else {
    event.click.kind = EVENT_CLICK;
    event.click.x = (uint16_t)(salt & 0xffu);
    event.click.y = (uint16_t)argc;
  }

  const struct expr nodes[7] = {
      {EXPR_LITERAL, {.literal = salt}},
      {EXPR_LITERAL, {.literal = (uint32_t)argc}},
      {EXPR_LITERAL, {.literal = salt + 7u}},
      {EXPR_LITERAL, {.literal = 3u}},
      {EXPR_ADD, {.children = {0, 1}}},
      {EXPR_MUL, {.children = {2, 3}}},
      {EXPR_XOR, {.children = {4, 5}}},
  };

  total += register_passed_union(number);
  total += common_initial_tag(&event);
  total += recursive_variant_eval(nodes, 6);

  return (int)(total & 0x7fu) + (argv[0][0] == 0);
}