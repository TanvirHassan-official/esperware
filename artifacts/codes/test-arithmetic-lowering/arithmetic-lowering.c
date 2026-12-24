#include <stdint.h>

int32_t signed_divide_10(int32_t value) { return value / 10; }
int32_t signed_remainder_7(int32_t value) { return value % 7; }
uint32_t unsigned_divide_10(uint32_t value) { return value / 10u; }
uint32_t unsigned_remainder_7(uint32_t value) { return value % 7u; }

int32_t choose_min(int32_t left, int32_t right) {
  return left < right ? left : right;
}

uint32_t absolute_value(int32_t value) {
  uint32_t bits = (uint32_t)value;
  return value < 0 ? 0u - bits : bits;
}

int main(int argc, char **argv) {
  int32_t value = (int32_t)(argc * 7919) - (unsigned char)argv[0][0];
  uint32_t bits = (uint32_t)value;
  return (signed_divide_10(value) + signed_remainder_7(value) +
          (int32_t)unsigned_divide_10(bits) +
          (int32_t)unsigned_remainder_7(bits) + choose_min(value, argc) +
          absolute_value(value)) &
         0x7f;
}
