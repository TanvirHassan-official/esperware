#include <stddef.h>
#include <stdint.h>

void copy_bytes(uint8_t *restrict destination, const uint8_t *restrict source,
                size_t count) {
  for (size_t i = 0; i < count; ++i)
    destination[i] = source[i];
}

void clear_bytes(uint8_t *destination, size_t count) {
  for (size_t i = 0; i < count; ++i)
    destination[i] = 0;
}

uint64_t checksum(const uint8_t *bytes, size_t count) {
  uint64_t sum = 0;
  for (size_t i = 0; i < count; ++i)
    sum = sum * 33 + bytes[i];
  return sum;
}

int main(int argc, char **argv) {
  uint8_t source[256], copy[256];
  for (size_t i = 0; i < 256; ++i)
    source[i] = (uint8_t)(i + argc + argv[0][0]);
  copy_bytes(copy, source, 256);
  clear_bytes(source, (size_t)(argc & 31));
  return (int)((checksum(copy, 256) ^ checksum(source, 256)) & 0x7fu);
}
