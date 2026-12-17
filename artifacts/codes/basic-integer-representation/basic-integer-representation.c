#include <stddef.h>
#include <stdint.h>

// Contrast: sign vs zero extension, signed vs unsigned divide by 16, bit-field sign extension.
int32_t sum_sign_extended(const int8_t *values, size_t count) {
  int32_t sum = 0;
  for (size_t i = 0; i < count; ++i)
    sum += values[i];
  return sum;
}

uint32_t sum_zero_extended(const uint8_t *values, size_t count) {
  uint32_t sum = 0;
  for (size_t i = 0; i < count; ++i)
    sum += (uint32_t)values[i];
  return sum;
}

int64_t signed_div_by_16_sum(const int32_t *values, size_t count) {
  int64_t sum = 0;
  for (size_t i = 0; i < count; ++i)
    sum += values[i] / 16;
  return sum;
}

uint64_t unsigned_div_by_16_sum(const uint32_t *values, size_t count) {
  uint64_t sum = 0;
  for (size_t i = 0; i < count; ++i)
    sum += values[i] / 16u;
  return sum;
}

// bits must be in 1..30
int64_t sum_sign_extended_fields(const uint32_t *raw, size_t count,
                                 unsigned bits) {
  int64_t sum = 0;
  uint32_t sign = 1u << (bits - 1u);
  uint32_t mask = (1u << bits) - 1u;
  for (size_t i = 0; i < count; ++i)
    sum += (int32_t)((raw[i] & mask) ^ sign) - (int32_t)sign;
  return sum;
}

int main(int argc, char **argv) {
  uint8_t bytes[64];
  int32_t words[64];
  uint32_t uwords[64];
  unsigned seed = (unsigned)argc * 53u + (unsigned char)argv[0][0];
  for (size_t i = 0; i < 64; ++i) {
    bytes[i] = (uint8_t)((unsigned)i * 7u + seed + 0x80u);
    words[i] = ((int32_t)i - 32) * 1000 - (argc & 0xff);
    uwords[i] = (uint32_t)i * 0x9e3779b1u + seed * 2654435761u;
  }
  unsigned bits = 5u + ((unsigned)argc & 7u);
  int32_t a = sum_sign_extended((const int8_t *)bytes, 64);
  uint32_t b = sum_zero_extended(bytes, 64);
  int64_t c = signed_div_by_16_sum(words, 64);
  uint64_t d = unsigned_div_by_16_sum(uwords, 64);
  int64_t e = sum_sign_extended_fields(uwords, 64, bits);
  uint64_t mix = (uint64_t)a + (uint64_t)b + (uint64_t)c + d + (uint64_t)e;
  return (int)(mix & 0x7fu) + (argv[0][0] == 0);
}