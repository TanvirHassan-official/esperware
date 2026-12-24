#include <stdint.h>

enum { TABLE_COUNT = 4, LOCAL_BIAS = 19 };

static const uint32_t constants[TABLE_COUNT] = {7, 13, 29, 43};
uint32_t global_total = 5;
static uint32_t file_total;
static volatile uint32_t status_word = 3;
static _Thread_local uint32_t thread_total;

uint64_t storage_demo(uint32_t input) {
  uint32_t upper = input >> 16;
  int32_t signed_value =
      upper >= 0x8000u ? (int32_t)upper - 0x10000 : (int32_t)upper;
  int16_t signed_small = (int16_t)signed_value;
  uint16_t unsigned_small = (uint16_t)(input & 0xffffu);
  int32_t signed_wide = signed_small;
  uint32_t unsigned_wide = unsigned_small;
  const uint32_t runtime_constant =
      input + constants[input & (TABLE_COUNT - 1)];
  static uint32_t function_total;

  global_total += unsigned_wide;
  file_total += (uint32_t)signed_wide;
  function_total += runtime_constant + LOCAL_BIAS;
  thread_total += input;
  status_word = status_word + 1;

  return global_total + file_total + function_total + thread_total +
         status_word + (uint32_t)signed_wide;
}

int main(int argc, char **argv) {
  uint32_t automatic_value = (uint32_t)argc + (unsigned char)argv[0][0];
  const uint32_t read_only_local = automatic_value ^ 0x1234u;
  return (int)((storage_demo(automatic_value) + read_only_local) & 0x7fu);
}
