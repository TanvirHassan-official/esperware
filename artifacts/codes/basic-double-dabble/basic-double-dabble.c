#include <stddef.h>
#include <stdint.h>

// Contrasts shift-add-3 double-dabble forms against branchless, SWAR, and div10.
uint32_t bcd_dabble_8bit_loop(uint8_t value) {
  uint32_t bcd = 0;
  for (unsigned i = 0; i < 8u; ++i) {
    if ((bcd & 0x00fu) >= 5u)
      bcd += 0x003u;
    if ((bcd & 0x0f0u) >= 0x050u)
      bcd += 0x030u;
    if ((bcd & 0xf00u) >= 0x500u)
      bcd += 0x300u;
    bcd = (bcd << 1) | ((uint32_t)value >> (7u - i) & 1u);
  }
  return bcd;
}

uint32_t bcd_dabble_16bit_loop(uint16_t value) {
  uint32_t bcd = 0;
  for (unsigned i = 0; i < 16u; ++i) {
    for (unsigned d = 0; d < 5u; ++d) {
      unsigned shift = d * 4u;
      if (((bcd >> shift) & 0x0fu) >= 5u)
        bcd += 3u << shift;
    }
    bcd = (bcd << 1) | (((uint32_t)value >> (15u - i)) & 1u);
  }
  return bcd;
}

uint64_t bcd_dabble_32bit_loop(uint32_t value) {
  uint64_t bcd = 0;
  for (unsigned i = 0; i < 32u; ++i) {
    for (unsigned d = 0; d < 10u; ++d) {
      unsigned shift = d * 4u;
      if (((bcd >> shift) & 0x0fu) >= 5u)
        bcd += 3ULL << shift;
    }
    bcd = (bcd << 1) | (uint64_t)((value >> (31u - i)) & 1u);
  }
  return bcd;
}

uint32_t bcd_dabble_branchless_add3(uint16_t value) {
  uint32_t bcd = 0;
  for (unsigned i = 0; i < 16u; ++i) {
    for (unsigned d = 0; d < 5u; ++d) {
      unsigned shift = d * 4u;
      uint32_t nib = (bcd >> shift) & 0x0fu;
      uint32_t ge5 = ((nib + 3u) >> 3) & 1u;
      bcd += (ge5 * 3u) << shift;
    }
    bcd = (bcd << 1) | (((uint32_t)value >> (15u - i)) & 1u);
  }
  return bcd;
}

uint32_t bcd_dabble_swar_add3(uint16_t value) {
  uint32_t bcd = 0;
  for (unsigned i = 0; i < 16u; ++i) {
    // Bit 3 of (nibble + 3) is 1 iff nibble >= 5 for valid BCD digits 0..9.
    uint32_t carry = ((bcd + 0x33333333u) & 0x88888888u) >> 3;
    bcd += carry * 3u;
    bcd = (bcd << 1) | (((uint32_t)value >> (15u - i)) & 1u);
  }
  return bcd;
}

size_t bcd_dabble_unpacked_array(uint16_t value, uint8_t digits[5]) {
  for (size_t d = 0; d < 5u; ++d)
    digits[d] = 0;
  for (unsigned i = 0; i < 16u; ++i) {
    for (size_t d = 0; d < 5u; ++d) {
      if (digits[d] >= 5u)
        digits[d] = (uint8_t)(digits[d] + 3u);
    }
    uint8_t carry = (uint8_t)((value >> (15u - i)) & 1u);
    for (size_t d = 0; d < 5u; ++d) {
      uint8_t next = (uint8_t)((digits[d] << 1) | carry);
      carry = (uint8_t)((next >> 4) & 1u);
      digits[d] = (uint8_t)(next & 0x0fu);
    }
  }
  return 5u;
}

uint32_t bcd_dabble_early_skip(uint16_t value) {
  if (value == 0u)
    return 0u;
  unsigned bit = 15u;
  while (((value >> bit) & 1u) == 0u)
    --bit;
  uint32_t bcd = 0;
  for (;;) {
    uint32_t carry = ((bcd + 0x33333333u) & 0x88888888u) >> 3;
    bcd += carry * 3u;
    bcd = (bcd << 1) | (((uint32_t)value >> bit) & 1u);
    if (bit == 0u)
      break;
    --bit;
  }
  return bcd;
}

uint32_t bcd_dabble_unrolled_8bit(uint8_t value) {
  uint32_t bcd = (uint32_t)(value >> 5);
  if ((bcd & 0x0fu) >= 5u)
    bcd += 3u;
  bcd = (bcd << 1) | (((uint32_t)value >> 4) & 1u);
  if ((bcd & 0x0fu) >= 5u)
    bcd += 3u;
  bcd = (bcd << 1) | (((uint32_t)value >> 3) & 1u);
  if ((bcd & 0x0fu) >= 5u)
    bcd += 3u;
  if ((bcd & 0xf0u) >= 0x50u)
    bcd += 0x30u;
  bcd = (bcd << 1) | (((uint32_t)value >> 2) & 1u);
  if ((bcd & 0x0fu) >= 5u)
    bcd += 3u;
  if ((bcd & 0xf0u) >= 0x50u)
    bcd += 0x30u;
  bcd = (bcd << 1) | (((uint32_t)value >> 1) & 1u);
  if ((bcd & 0x0fu) >= 5u)
    bcd += 3u;
  if ((bcd & 0xf0u) >= 0x50u)
    bcd += 0x30u;
  bcd = (bcd << 1) | ((uint32_t)value & 1u);
  return bcd;
}

uint32_t bcd_dabble_recursive_step(uint16_t value, unsigned remaining,
                                   uint32_t bcd) {
  if (remaining == 0u)
    return bcd;
  uint32_t carry = ((bcd + 0x33333333u) & 0x88888888u) >> 3;
  bcd += carry * 3u;
  bcd = (bcd << 1) | (((uint32_t)value >> (remaining - 1u)) & 1u);
  return bcd_dabble_recursive_step(value, remaining - 1u, bcd);
}

uint32_t bcd_reverse_to_binary(uint32_t bcd, unsigned bits) {
  uint32_t value = 0;
  for (unsigned i = 0; i < bits; ++i) {
    value |= (bcd & 1u) << i;
    bcd >>= 1;
    uint32_t ge8 = (bcd & 0x88888888u) >> 3;
    bcd -= ge8 * 3u;
  }
  return value;
}

uint32_t bcd_div10_compare(uint16_t value) {
  uint32_t bcd = 0;
  unsigned shift = 0;
  while (value != 0u) {
    bcd |= (uint32_t)(value % 10u) << shift;
    value = (uint16_t)(value / 10u);
    shift += 4u;
  }
  return bcd;
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc * 131u + (unsigned char)argv[0][0];
  uint8_t v8 = (uint8_t)(seed & 0xffu);
  uint16_t v16 = (uint16_t)((seed * 257u) & 0xffffu);
  uint32_t v32 = seed * 0x9e37u + 12345u;
  uint8_t digits[5];

  uint32_t r1 = bcd_dabble_8bit_loop(v8);
  uint32_t r2 = bcd_dabble_16bit_loop(v16);
  uint64_t r3 = bcd_dabble_32bit_loop(v32);
  uint32_t r4 = bcd_dabble_branchless_add3(v16);
  uint32_t r5 = bcd_dabble_swar_add3(v16);
  size_t len = bcd_dabble_unpacked_array(v16, digits);
  uint32_t r6 = 0;
  for (size_t i = 0; i < len; ++i)
    r6 = (r6 << 4) | digits[i];
  uint32_t r7 = bcd_dabble_early_skip(v16);
  uint32_t r8 = bcd_dabble_unrolled_8bit(v8);
  uint32_t r9 = bcd_dabble_recursive_step(v16, 16u, 0u);
  uint32_t r10 = bcd_reverse_to_binary(r5, 16u);
  uint32_t r11 = bcd_div10_compare(v16);

  uint32_t acc = r1 ^ r2 ^ (uint32_t)r3 ^ (uint32_t)(r3 >> 32) ^ r4 ^ r5 ^ r6 ^
                 r7 ^ r8 ^ r9 ^ r10 ^ r11;
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
