#include <stdint.h>

enum color { COLOR_RED, COLOR_GREEN, COLOR_BLUE, COLOR_YELLOW, COLOR_COUNT };

enum flag {
  FLAG_READ = 1u << 0,
  FLAG_WRITE = 1u << 1,
  FLAG_EXEC = 1u << 2,
  FLAG_HIDDEN = 1u << 3
};

enum big_value { BIG_LOW = 5, BIG_HIGH = 0x7fffffff };

// Enum to value: switch vs table lookup vs arithmetic on the enumerator.
int color_switch(enum color c, int value) {
  switch (c) {
  case COLOR_RED:
    return value + 11;
  case COLOR_GREEN:
    return value - 7;
  case COLOR_BLUE:
    return value * 3;
  case COLOR_YELLOW:
    return value ^ 0x55;
  default:
    return -1;
  }
}

uint32_t color_table(enum color c) {
  static const uint32_t table[COLOR_COUNT] = {0xff0000u, 0x00ff00u, 0x0000ffu,
                                              0xffff00u};
  return (unsigned)c < (unsigned)COLOR_COUNT ? table[c] : 0u;
}

enum color color_next_wrap(enum color c) {
  return (enum color)(((unsigned)c + 1u) % (unsigned)COLOR_COUNT);
}

uint32_t flag_mask_test(uint32_t permissions) {
  uint32_t result = 0;
  if (permissions & FLAG_READ)
    result += 1u;
  if (permissions & FLAG_WRITE)
    result += 10u;
  if ((permissions & (FLAG_EXEC | FLAG_HIDDEN)) == (FLAG_EXEC | FLAG_HIDDEN))
    result += 100u;
  return result;
}

uint32_t enum_wide_value(uint32_t x) {
  enum big_value v = (x & 1u) ? BIG_HIGH : BIG_LOW;
  return (uint32_t)v + x;
}

int main(int argc, char **argv) {
  unsigned seed = (unsigned)argc;
  if (argv[0][0])
    seed += (unsigned char)argv[0][0];

  uint32_t acc = 0;
  enum color c = (enum color)(seed % (unsigned)COLOR_COUNT);
  for (unsigned i = 0; i < 16; ++i) {
    acc += (uint32_t)color_switch(c, (int)(i + seed));
    acc += color_table(c) >> 8;
    c = color_next_wrap(c);
  }

  acc += flag_mask_test(seed & 0xfu);
  acc += enum_wide_value(seed);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}