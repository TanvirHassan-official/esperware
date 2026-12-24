#include <stdint.h>

uint32_t rotate_left(uint32_t value, unsigned count) {
  count &= 31u;
  return (value << count) | (value >> ((32u - count) & 31u));
}

unsigned count_bits(uint32_t value) {
  return (unsigned)__builtin_popcount(value);
}

unsigned trailing_zeros_nonzero(uint32_t value) {
  return (unsigned)__builtin_ctz(value);
}

uint32_t reverse_bytes(uint32_t value) { return __builtin_bswap32(value); }

uint32_t clear_mask(uint32_t value, uint32_t mask) { return value & ~mask; }

int main(int argc, char **argv) {
  uint32_t value = (uint32_t)argc + (unsigned char)argv[0][0] + 1u;
  return (int)((rotate_left(value, value) + count_bits(value) +
                trailing_zeros_nonzero(value) + reverse_bytes(value) +
                clear_mask(value, value >> 3)) &
               0x7fu);
}
