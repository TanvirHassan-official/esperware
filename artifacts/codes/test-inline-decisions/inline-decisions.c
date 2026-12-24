#include <stdint.h>

static uint32_t scramble(uint32_t x) { return (x ^ (x >> 13)) * 0x45d9f3bu; }
static uint32_t fold(uint32_t x) { return scramble(x) ^ (scramble(x) >> 11); }

uint32_t pipeline(uint32_t x) {
  uint32_t a = scramble(x + 3u);
  uint32_t b = fold(a ^ 0x1234u);
  return scramble(b + x);
}

int main(int argc, char **argv) {
  return (int)(pipeline((uint32_t)argc + (unsigned char)argv[0][0]) & 0x7fu);
}
