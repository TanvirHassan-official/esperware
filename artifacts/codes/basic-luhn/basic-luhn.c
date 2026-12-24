#include <stddef.h>
#include <stdint.h>

// Contrasts reverse, forward, branchless, LUT, divmod, and mod-N Luhn sums.
uint32_t luhn_sum_reverse(const uint8_t *digits, size_t len) {
  uint32_t sum = 0u;
  uint32_t dbl = 0u;
  while (len > 0u) {
    uint32_t d = digits[--len];
    if (dbl != 0u) {
      d *= 2u;
      if (d > 9u)
        d -= 9u;
    }
    sum += d;
    dbl ^= 1u;
  }
  return sum;
}

uint32_t luhn_sum_forward(const uint8_t *digits, size_t len) {
  uint32_t sum = 0u;
  uint32_t dbl = (uint32_t)((len & 1u) == 0u);
  for (size_t i = 0; i < len; ++i) {
    uint32_t d = digits[i];
    if (dbl != 0u) {
      d *= 2u;
      if (d > 9u)
        d -= 9u;
    }
    sum += d;
    dbl ^= 1u;
  }
  return sum;
}

uint32_t luhn_sum_lut(const uint8_t *digits, size_t len) {
  static const uint8_t dbl_lut[10] = {0u, 2u, 4u, 6u, 8u, 1u, 3u, 5u, 7u, 9u};
  uint32_t sum = 0u;
  uint32_t dbl = 0u;
  while (len > 0u) {
    uint32_t d = digits[--len];
    sum += dbl != 0u ? dbl_lut[d % 10u] : d;
    dbl ^= 1u;
  }
  return sum;
}

uint32_t luhn_sum_branchless(const uint8_t *digits, size_t len) {
  uint32_t sum = 0u;
  uint32_t dbl = 0u;
  while (len > 0u) {
    uint32_t d = digits[--len];
    uint32_t doubled = d << 1u;
    uint32_t folded = doubled - (uint32_t)(doubled > 9u) * 9u;
    uint32_t mask = 0u - dbl;
    sum += (folded & mask) | (d & ~mask);
    dbl ^= 1u;
  }
  return sum;
}

uint32_t luhn_sum_divmod(const uint8_t *digits, size_t len) {
  uint32_t sum = 0u;
  uint32_t dbl = 0u;
  while (len > 0u) {
    uint32_t d = digits[--len];
    if (dbl != 0u) {
      d *= 2u;
      d = (d / 10u) + (d % 10u);
    }
    sum += d;
    dbl ^= 1u;
  }
  return sum;
}

uint32_t luhn_validate_digits(const uint8_t *digits, size_t len) {
  return (uint32_t)((luhn_sum_reverse(digits, len) % 10u) == 0u);
}

uint8_t luhn_check_digit(const uint8_t *payload, size_t len) {
  uint32_t sum = 0u;
  uint32_t dbl = 1u;
  while (len > 0u) {
    uint32_t d = payload[--len];
    if (dbl != 0u) {
      d *= 2u;
      if (d > 9u)
        d -= 9u;
    }
    sum += d;
    dbl ^= 1u;
  }
  return (uint8_t)((10u - (sum % 10u)) % 10u);
}

uint32_t luhn_validate_u64(uint64_t value) {
  uint32_t sum = 0u;
  uint32_t dbl = 0u;
  while (value > 0u) {
    uint32_t d = (uint32_t)(value % 10u);
    value /= 10u;
    if (dbl != 0u) {
      d *= 2u;
      if (d > 9u)
        d -= 9u;
    }
    sum += d;
    dbl ^= 1u;
  }
  return (uint32_t)((sum % 10u) == 0u);
}

uint8_t luhn_check_digit_u64(uint64_t payload) {
  uint32_t sum = 0u;
  uint32_t dbl = 1u;
  while (payload > 0u) {
    uint32_t d = (uint32_t)(payload % 10u);
    payload /= 10u;
    if (dbl != 0u) {
      d *= 2u;
      if (d > 9u)
        d -= 9u;
    }
    sum += d;
    dbl ^= 1u;
  }
  return (uint8_t)((10u - (sum % 10u)) % 10u);
}

uint32_t luhn_sum_ascii(const char *str, size_t len) {
  uint32_t sum = 0u;
  uint32_t dbl = 0u;
  while (len > 0u) {
    uint32_t d = (uint32_t)(unsigned char)(str[--len] - '0');
    if (d > 9u)
      return 0xffffffffu;
    if (dbl != 0u) {
      d *= 2u;
      if (d > 9u)
        d -= 9u;
    }
    sum += d;
    dbl ^= 1u;
  }
  return sum;
}

uint32_t luhn_mod_n_check(const uint8_t *digits, size_t len, uint32_t base) {
  uint32_t sum = 0u;
  uint32_t factor = 2u;
  while (len > 0u) {
    uint32_t prod = (uint32_t)digits[--len] * factor;
    sum += (prod / base) + (prod % base);
    factor = factor == 2u ? 1u : 2u;
  }
  uint32_t rem = sum % base;
  return (base - rem) % base;
}

int main(int argc, char **argv) {
  uint8_t digits[17];
  char ascii[17];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  uint64_t num = 0u;
  for (size_t i = 0; i < 16u; ++i) {
    uint8_t d = (uint8_t)((seed + (uint32_t)i * 7u) % 10u);
    digits[i] = d;
    ascii[i] = (char)('0' + d);
    num = num * 10u + d;
  }
  uint8_t chk = luhn_check_digit(digits, 16u);
  digits[16] = chk;
  ascii[16] = (char)('0' + chk);
  uint8_t chk64 = luhn_check_digit_u64(num);
  uint64_t full_num = num * 10u + chk64;
  uint32_t acc = 0u;
  acc ^= luhn_sum_reverse(digits, 17u);
  acc ^= luhn_sum_forward(digits, 17u);
  acc ^= luhn_sum_lut(digits, 17u);
  acc ^= luhn_sum_branchless(digits, 17u);
  acc ^= luhn_sum_divmod(digits, 17u);
  acc ^= luhn_validate_digits(digits, 17u);
  acc ^= luhn_validate_u64(full_num);
  acc ^= luhn_sum_ascii(ascii, 17u);
  acc ^= luhn_mod_n_check(digits, 16u, 16u);
  acc ^= (uint32_t)(chk ^ chk64);
  return (int)((acc ^ (uint32_t)(argv[0][0] == 0)) & 0x7fu);
}
