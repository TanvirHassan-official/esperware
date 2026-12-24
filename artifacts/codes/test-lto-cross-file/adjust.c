#include <stdint.h>

uint32_t adjust(uint32_t x) { return (x >> 3) + (x & 7u); }
