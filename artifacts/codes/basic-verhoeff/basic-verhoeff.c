#include <stddef.h>
#include <stdint.h>

typedef struct {
  uint8_t d[100];
  uint8_t p[80];
  uint8_t inv[10];
} VerhoeffTables;

// Contrasts table-driven, unrolled, algebraic D5, and iterated permutation.
void verhoeff_tables_init(VerhoeffTables *t) {
  static const uint8_t d_init[100] = {
      0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 1, 2, 3, 4, 0, 6, 7, 8, 9, 5,
      2, 3, 4, 0, 1, 7, 8, 9, 5, 6, 3, 4, 0, 1, 2, 8, 9, 5, 6, 7,
      4, 0, 1, 2, 3, 9, 5, 6, 7, 8, 5, 9, 8, 7, 6, 0, 4, 3, 2, 1,
      6, 5, 9, 8, 7, 1, 0, 4, 3, 2, 7, 6, 5, 9, 8, 2, 1, 0, 4, 3,
      8, 7, 6, 5, 9, 3, 2, 1, 0, 4, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0};
  static const uint8_t p_init[80] = {
      0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 1, 5, 7, 6, 2, 8, 3, 0, 9, 4,
      5, 8, 0, 3, 7, 9, 6, 1, 4, 2, 8, 9, 1, 6, 0, 4, 3, 5, 2, 7,
      9, 4, 5, 3, 1, 2, 6, 8, 7, 0, 4, 2, 8, 6, 5, 7, 3, 9, 0, 1,
      2, 7, 9, 3, 8, 0, 6, 4, 1, 5, 7, 0, 4, 6, 9, 1, 3, 2, 5, 8};
  static const uint8_t inv_init[10] = {0, 4, 3, 2, 1, 5, 6, 7, 8, 9};
  for (size_t i = 0; i < 100u; ++i)
    t->d[i] = d_init[i];
  for (size_t i = 0; i < 80u; ++i)
    t->p[i] = p_init[i];
  for (size_t i = 0; i < 10u; ++i)
    t->inv[i] = inv_init[i];
}

uint8_t verhoeff_state_reverse(const uint8_t *digits, size_t len,
                               const VerhoeffTables *t) {
  uint8_t c = 0u;
  size_t pos = 0u;
  while (len > 0u) {
    uint8_t dig = (uint8_t)(digits[--len] % 10u);
    uint8_t pv = t->p[(pos % 8u) * 10u + dig];
    c = t->d[(size_t)c * 10u + pv];
    ++pos;
  }
  return c;
}

uint8_t verhoeff_state_mask_step(const uint8_t *digits, size_t len,
                                 const VerhoeffTables *t) {
  uint8_t c = 0u;
  size_t pos = 0u;
  while (len > 0u) {
    uint8_t dig = (uint8_t)(digits[--len] % 10u);
    c = t->d[(size_t)c * 10u + t->p[pos * 10u + dig]];
    pos = (pos + 1u) & 7u;
  }
  return c;
}

uint8_t verhoeff_state_unrolled4(const uint8_t *digits, size_t len,
                                 const VerhoeffTables *t) {
  uint8_t c = 0u;
  size_t pos = 0u;
  while (len >= 4u) {
    c = t->d[(size_t)c * 10u + t->p[pos * 10u + (digits[--len] % 10u)]];
    pos = (pos + 1u) & 7u;
    c = t->d[(size_t)c * 10u + t->p[pos * 10u + (digits[--len] % 10u)]];
    pos = (pos + 1u) & 7u;
    c = t->d[(size_t)c * 10u + t->p[pos * 10u + (digits[--len] % 10u)]];
    pos = (pos + 1u) & 7u;
    c = t->d[(size_t)c * 10u + t->p[pos * 10u + (digits[--len] % 10u)]];
    pos = (pos + 1u) & 7u;
  }
  while (len > 0u) {
    c = t->d[(size_t)c * 10u + t->p[pos * 10u + (digits[--len] % 10u)]];
    pos = (pos + 1u) & 7u;
  }
  return c;
}

uint8_t verhoeff_d5_mul_formula(uint8_t a, uint8_t b) {
  uint32_t ar = a % 5u;
  uint32_t br = b % 5u;
  if (a < 5u) {
    if (b < 5u)
      return (uint8_t)((ar + br) % 5u);
    return (uint8_t)(5u + ((ar + br) % 5u));
  }
  if (b < 5u)
    return (uint8_t)(5u + ((ar + 5u - br) % 5u));
  return (uint8_t)((ar + 5u - br) % 5u);
}

uint8_t verhoeff_perm_iter(uint8_t k, uint8_t digit) {
  static const uint8_t base[10] = {1, 5, 7, 6, 2, 8, 3, 0, 9, 4};
  uint8_t v = (uint8_t)(digit % 10u);
  uint32_t steps = k & 7u;
  for (uint32_t i = 0; i < steps; ++i)
    v = base[v];
  return v;
}

uint8_t verhoeff_state_algebraic(const uint8_t *digits, size_t len) {
  uint8_t c = 0u;
  uint8_t pos = 0u;
  while (len > 0u) {
    uint8_t pv = verhoeff_perm_iter(pos, digits[--len]);
    c = verhoeff_d5_mul_formula(c, pv);
    pos = (uint8_t)((pos + 1u) & 7u);
  }
  return c;
}

uint8_t verhoeff_check_digit(const uint8_t *payload, size_t len,
                             const VerhoeffTables *t) {
  uint8_t c = 0u;
  size_t pos = 1u;
  while (len > 0u) {
    uint8_t dig = (uint8_t)(payload[--len] % 10u);
    c = t->d[(size_t)c * 10u + t->p[pos * 10u + dig]];
    pos = (pos + 1u) & 7u;
  }
  return t->inv[c];
}

uint32_t verhoeff_validate(const uint8_t *digits, size_t len,
                           const VerhoeffTables *t) {
  return (uint32_t)(verhoeff_state_mask_step(digits, len, t) == 0u);
}

uint8_t verhoeff_state_u64(uint64_t value, const VerhoeffTables *t) {
  uint8_t c = 0u;
  size_t pos = 0u;
  do {
    uint8_t dig = (uint8_t)(value % 10u);
    value /= 10u;
    c = t->d[(size_t)c * 10u + t->p[pos * 10u + dig]];
    pos = (pos + 1u) & 7u;
  } while (value > 0u);
  return c;
}

uint8_t verhoeff_state_ascii(const char *str, size_t len,
                             const VerhoeffTables *t) {
  uint8_t c = 0u;
  size_t pos = 0u;
  while (len > 0u) {
    uint32_t dig = (uint32_t)(unsigned char)(str[--len] - '0');
    if (dig > 9u)
      return 255u;
    c = t->d[(size_t)c * 10u + t->p[pos * 10u + dig]];
    pos = (pos + 1u) & 7u;
  }
  return c;
}

uint32_t verhoeff_verify_inverse(const VerhoeffTables *t) {
  for (size_t i = 0; i < 10u; ++i) {
    if (t->d[i * 10u + t->inv[i]] != 0u)
      return 0u;
  }
  return 1u;
}

int main(int argc, char **argv) {
  VerhoeffTables t;
  uint8_t digits[17];
  char ascii[17];
  verhoeff_tables_init(&t);
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0] * 7u;
  uint64_t num = 0u;
  for (size_t i = 0; i < 16u; ++i) {
    uint8_t d = (uint8_t)((seed + (uint32_t)i * 9u) % 10u);
    digits[i] = d;
    ascii[i] = (char)('0' + d);
    num = num * 10u + d;
  }
  uint8_t chk = verhoeff_check_digit(digits, 16u, &t);
  digits[16] = chk;
  ascii[16] = (char)('0' + chk);
  uint32_t acc = 0u;
  acc ^= verhoeff_state_reverse(digits, 17u, &t);
  acc ^= verhoeff_state_mask_step(digits, 17u, &t);
  acc ^= verhoeff_state_unrolled4(digits, 17u, &t);
  acc ^= verhoeff_state_algebraic(digits, 17u);
  acc ^= verhoeff_validate(digits, 17u, &t);
  acc ^= verhoeff_state_u64(num * 10u + chk, &t);
  acc ^= verhoeff_state_ascii(ascii, 17u, &t);
  acc ^= verhoeff_verify_inverse(&t);
  acc ^= (uint32_t)chk;
  return (int)((acc ^ (uint32_t)(argv[0][0] == 0)) & 0x7fu);
}
