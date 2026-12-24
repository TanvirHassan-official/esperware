#include <stdint.h>

__attribute__((noinline)) uint32_t visit(unsigned seed) {
  volatile uint8_t bytes[48];
  for (unsigned i = 0; i < sizeof bytes; ++i)
    bytes[i] = (uint8_t)(seed + i * 7u);
  uint32_t total = 0;
  for (unsigned i = 0; i < sizeof bytes; ++i)
    total += bytes[i];
  return total;
}

__attribute__((noinline)) uint32_t visit_vla(unsigned seed, unsigned count) {
  volatile uint8_t bytes[count];
  for (unsigned i = 0; i < count; ++i)
    bytes[i] = (uint8_t)(seed + i * 11u);
  uint32_t total = 0;
  for (unsigned i = 0; i < count; ++i)
    total += bytes[i];
  return total;
}

int main(int argc, char **argv) {
  unsigned seed = (unsigned)argc + (unsigned char)argv[0][0];
  unsigned count = 16u + (seed & 15u);
  return (int)((visit(seed) + visit_vla(seed, count)) & 0x7fu);
}
