#include <stddef.h>
#include <stdint.h>

_Static_assert(sizeof(float) == sizeof(uint32_t), "float must be 32 bits");

enum ValueTag { VALUE_I32, VALUE_U16_PAIR, VALUE_F32 };

struct TaggedValue {
  enum ValueTag tag;
  union {
    int32_t i32;
    uint16_t u16_pair[2];
    float f32;
  } as;
};

uint32_t pun_float_bits(float value) {
  union {
    float f32;
    uint32_t u32;
  } view;
  view.f32 = value;
  return view.u32;
}

uint32_t sum_overlaid_bytes(uint32_t word) {
  union {
    uint32_t u32;
    uint8_t bytes[sizeof(uint32_t)];
  } view;
  view.u32 = word;
  uint32_t sum = 0;
  for (size_t i = 0; i < sizeof(view.bytes); ++i)
    sum += view.bytes[i];
  return sum;
}

uint64_t swap_overlaid_halves(uint64_t word) {
  union {
    uint64_t u64;
    uint32_t halves[2];
  } view;
  view.u64 = word;
  uint32_t first = view.halves[0];
  view.halves[0] = view.halves[1];
  view.halves[1] = first;
  return view.u64;
}

uint32_t read_tagged_value(const struct TaggedValue *value) {
  switch (value->tag) {
  case VALUE_I32:
    return (uint32_t)value->as.i32;
  case VALUE_U16_PAIR:
    return (uint32_t)value->as.u16_pair[0] + (uint32_t)value->as.u16_pair[1];
  case VALUE_F32:
    // Callers keep f32 non-negative and within uint32_t range.
    return (uint32_t)value->as.f32;
  }
  return 0;
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  struct TaggedValue values[64];
  for (size_t i = 0; i < 64; ++i) {
    uint32_t mixed = (seed + (uint32_t)i) & 0xffffu;
    if (i % 3 == 0) {
      values[i].tag = VALUE_I32;
      values[i].as.i32 = (int32_t)mixed - 100;
    } else if (i % 3 == 1) {
      values[i].tag = VALUE_U16_PAIR;
      values[i].as.u16_pair[0] = (uint16_t)mixed;
      values[i].as.u16_pair[1] = (uint16_t)i;
    } else {
      values[i].tag = VALUE_F32;
      values[i].as.f32 = (float)mixed;
    }
  }

  uint32_t result = 0;
  for (size_t i = 0; i < 64; ++i)
    result += read_tagged_value(&values[i]);

  result ^= pun_float_bits((float)seed * 0.5f) >> 16;
  result += sum_overlaid_bytes(seed * 0x01030507u);
  uint64_t swapped = swap_overlaid_halves(((uint64_t)seed << 32) | result);
  result = (uint32_t)(swapped >> 32) + (uint32_t)swapped;

  return (int)(result & 0x7fu) + (argv[0][0] == 0);
}