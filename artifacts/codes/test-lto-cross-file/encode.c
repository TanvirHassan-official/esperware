#include <stdint.h>

uint32_t encode(uint32_t x) { return (x ^ 0x5a5a1234u) * 33u; }
