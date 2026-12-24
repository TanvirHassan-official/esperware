#include <stdint.h>

static const uint32_t lookup[] = {3, 5, 8, 13, 21, 34, 55, 89};
static volatile uint32_t bias = 7;
static uint32_t encode(uint32_t x);
static uint32_t (*volatile transform)(uint32_t) = encode;

static uint32_t encode(uint32_t x) { return (x ^ bias) + 0x10203u; }

int main(int argc, char **argv) {
  uint32_t index = ((uint32_t)argc + (unsigned char)argv[0][0]) & 7u;
  return (int)(transform(lookup[index]) & 0x7fu);
}
