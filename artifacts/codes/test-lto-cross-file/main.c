#include <stdint.h>

extern uint32_t encode(uint32_t);
extern uint32_t adjust(uint32_t);

static uint32_t fixed_pipeline(void) { return adjust(encode(0x12345678u)); }

int main(int argc, char **argv) {
  uint32_t input = (uint32_t)argc + (unsigned char)argv[0][0];
  return (int)((adjust(encode(input)) + fixed_pipeline()) & 0x7fu);
}
