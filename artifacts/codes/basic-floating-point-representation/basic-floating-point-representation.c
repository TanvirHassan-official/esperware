#include <stdint.h>
#include <string.h>

uint32_t float_bits_memcpy(float value) {
  uint32_t bits;
  memcpy(&bits, &value, sizeof bits);
  return bits;
}

uint32_t float_bits_union(float value) {
  union {
    float f;
    uint32_t u;
  } pun;
  pun.f = value;
  return pun.u;
}

float float_from_bits(uint32_t bits) {
  float value;
  memcpy(&value, &bits, sizeof value);
  return value;
}

uint32_t float_exponent_field(float value) {
  return (float_bits_memcpy(value) >> 23) & 0xffu;
}

uint32_t float_mantissa_field(float value) {
  return float_bits_memcpy(value) & 0x7fffffu;
}

float float_abs_bitmask(float value) {
  return float_from_bits(float_bits_memcpy(value) & 0x7fffffffu);
}

float float_negate_bitflip(float value) {
  return float_from_bits(float_bits_memcpy(value) ^ 0x80000000u);
}

int float_is_nan_self_compare(float value) { return value != value; }

int float_is_nan_bits(float value) {
  uint32_t bits = float_bits_memcpy(value);
  return (bits & 0x7fffffffu) > 0x7f800000u;
}

float float_add_one_ulp(float value) {
  return float_from_bits(float_bits_memcpy(value) + 1u);
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;
  if (argv[0][0])
    seed += (unsigned char)argv[0][0];

  uint32_t acc = 0;
  for (uint32_t i = 0; i < 16; ++i) {
    float value = (float)(seed + i) * 0.375f;
    acc += float_bits_memcpy(value) ^ float_bits_union(value);
    acc += float_exponent_field(value) + float_mantissa_field(value);
    acc += float_bits_memcpy(float_abs_bitmask(-value));
    acc += float_bits_memcpy(float_negate_bitflip(value));
    acc += (uint32_t)float_is_nan_self_compare(value);
    acc += (uint32_t)float_is_nan_bits(value);
    acc += float_bits_memcpy(float_add_one_ulp(value));
  }

  float nan_value = float_from_bits(0x7fc00000u + (seed & 0xffu));
  acc += (uint32_t)float_is_nan_self_compare(nan_value);
  acc += (uint32_t)float_is_nan_bits(nan_value);

  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}