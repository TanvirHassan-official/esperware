#include <stddef.h>
#include <stdint.h>

// Contrasts flat table, pointer walk, unrolled, and nibble-packed Damm states.
void damm_table_init(uint8_t *table) {
  static const uint8_t init[100] = {
      0, 3, 1, 7, 5, 9, 8, 6, 4, 2, 7, 0, 9, 2, 1, 5, 4, 8, 6, 3,
      4, 2, 0, 6, 8, 7, 1, 3, 5, 9, 1, 7, 5, 0, 9, 8, 3, 4, 2, 6,
      6, 1, 2, 3, 0, 4, 5, 9, 7, 8, 3, 6, 7, 4, 2, 0, 9, 5, 8, 1,
      5, 8, 6, 9, 7, 2, 0, 1, 3, 4, 8, 9, 4, 5, 3, 6, 2, 0, 1, 7,
      9, 4, 3, 8, 6, 1, 7, 2, 0, 5, 2, 5, 8, 1, 4, 3, 6, 7, 9, 0};
  for (size_t i = 0; i < 100u; ++i)
    table[i] = init[i];
}

uint8_t damm_state_index(const uint8_t *digits, size_t len,
                         const uint8_t *table) {
  uint8_t interim = 0u;
  for (size_t i = 0; i < len; ++i)
    interim = table[(size_t)interim * 10u + (digits[i] % 10u)];
  return interim;
}

uint8_t damm_state_ptr_walk(const uint8_t *digits, size_t len,
                            const uint8_t *table) {
  uint8_t interim = 0u;
  const uint8_t *end = digits + len;
  for (const uint8_t *p = digits; p != end; ++p)
    interim = table[(size_t)interim * 10u + (*p % 10u)];
  return interim;
}

uint8_t damm_state_unrolled4(const uint8_t *digits, size_t len,
                             const uint8_t *table) {
  uint8_t s = 0u;
  size_t i = 0;
  for (; i + 4u <= len; i += 4u) {
    s = table[(size_t)s * 10u + (digits[i] % 10u)];
    s = table[(size_t)s * 10u + (digits[i + 1u] % 10u)];
    s = table[(size_t)s * 10u + (digits[i + 2u] % 10u)];
    s = table[(size_t)s * 10u + (digits[i + 3u] % 10u)];
  }
  for (; i < len; ++i)
    s = table[(size_t)s * 10u + (digits[i] % 10u)];
  return s;
}

uint8_t damm_state_packed_lut(const uint8_t *digits, size_t len) {
  static const uint64_t rows[10] = {
      0x2468957130ull, 0x3684512907ull, 0x9531786024ull, 0x6243890571ull,
      0x8795403216ull, 0x1859024763ull, 0x4310279685ull, 0x7102635498ull,
      0x5027168349ull, 0x0976341852ull};
  uint32_t interim = 0u;
  for (size_t i = 0; i < len; ++i) {
    uint32_t d = (uint32_t)(digits[i] % 10u);
    interim = (uint32_t)((rows[interim] >> (d * 4u)) & 0xfu);
  }
  return (uint8_t)interim;
}

uint8_t damm_state_u64(uint64_t value, const uint8_t *table) {
  uint8_t buf[20];
  size_t count = 0u;
  if (value == 0u)
    buf[count++] = 0u;
  while (value > 0u) {
    buf[count++] = (uint8_t)(value % 10u);
    value /= 10u;
  }
  uint8_t interim = 0u;
  while (count > 0u)
    interim = table[(size_t)interim * 10u + buf[--count]];
  return interim;
}

uint8_t damm_check_digit(const uint8_t *payload, size_t len,
                         const uint8_t *table) {
  return damm_state_index(payload, len, table);
}

uint32_t damm_validate(const uint8_t *digits, size_t len,
                       const uint8_t *table) {
  return (uint32_t)(damm_state_index(digits, len, table) == 0u);
}

uint8_t damm_state_ascii(const char *str, size_t len, const uint8_t *table) {
  uint8_t interim = 0u;
  for (size_t i = 0; i < len; ++i) {
    uint32_t d = (uint32_t)(unsigned char)(str[i] - '0');
    if (d > 9u)
      return 255u;
    interim = table[(size_t)interim * 10u + d];
  }
  return interim;
}

uint32_t damm_verify_antisym(const uint8_t *table) {
  for (size_t i = 0; i < 10u; ++i) {
    if (table[i * 10u + i] != 0u)
      return 0u;
  }
  for (size_t i = 0; i < 10u; ++i) {
    for (size_t j = 0; j < 10u; ++j) {
      for (size_t k = 0; k < 10u; ++k) {
        if (i != j && table[table[k * 10u + i] * 10u + j] ==
                          table[table[k * 10u + j] * 10u + i])
          return 0u;
      }
    }
  }
  return 1u;
}

uint32_t damm_count_detected_swaps(const uint8_t *digits, size_t len,
                                   const uint8_t *table) {
  uint8_t orig = damm_state_index(digits, len, table);
  uint8_t tmp[32];
  size_t n = len > 32u ? 32u : len;
  for (size_t i = 0; i < n; ++i)
    tmp[i] = digits[i];
  uint32_t detected = 0u;
  for (size_t i = 0; i + 1u < n; ++i) {
    if (tmp[i] == tmp[i + 1u])
      continue;
    uint8_t t = tmp[i];
    tmp[i] = tmp[i + 1u];
    tmp[i + 1u] = t;
    if (damm_state_index(tmp, n, table) != orig)
      ++detected;
    t = tmp[i];
    tmp[i] = tmp[i + 1u];
    tmp[i + 1u] = t;
  }
  return detected;
}

int main(int argc, char **argv) {
  uint8_t table[100];
  uint8_t digits[17];
  char ascii[17];
  damm_table_init(table);
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0] * 3u;
  uint64_t num = 0u;
  for (size_t i = 0; i < 16u; ++i) {
    uint8_t d = (uint8_t)((seed + (uint32_t)i * 3u) % 10u);
    digits[i] = d;
    ascii[i] = (char)('0' + d);
    num = num * 10u + d;
  }
  uint8_t chk = damm_check_digit(digits, 16u, table);
  digits[16] = chk;
  ascii[16] = (char)('0' + chk);
  uint32_t acc = 0u;
  acc ^= damm_state_index(digits, 17u, table);
  acc ^= damm_state_ptr_walk(digits, 17u, table);
  acc ^= damm_state_unrolled4(digits, 17u, table);
  acc ^= damm_state_packed_lut(digits, 17u);
  acc ^= damm_state_u64(num * 10u + chk, table);
  acc ^= damm_validate(digits, 17u, table);
  acc ^= damm_state_ascii(ascii, 17u, table);
  acc ^= damm_verify_antisym(table);
  acc ^= damm_count_detected_swaps(digits, 16u, table);
  acc ^= (uint32_t)chk;
  return (int)((acc ^ (uint32_t)(argv[0][0] == 0)) & 0x7fu);
}
