#include <stddef.h>
#include <stdint.h>

uint64_t sum_until_zero(const int32_t *values, size_t count) {
  uint64_t sum = 0;
  for (size_t i = 0; i < count; ++i) {
    if (values[i] == 0)
      break;
    if (values[i] < 0)
      continue;
    sum += (uint32_t)values[i];
  }
  return sum;
}

uint64_t sum_reverse(const uint32_t *values, size_t count) {
  uint64_t sum = 0;
  while (count > 0)
    sum += values[--count];
  return sum;
}

uint64_t sum_pointer_walk(const uint32_t *values, size_t count) {
  uint64_t sum = 0;
  const uint32_t *end = values + count;
  for (const uint32_t *p = values; p != end; ++p)
    sum += *p;
  return sum;
}

int main(int argc, char **argv) {
  int32_t values[64];
  for (size_t i = 0; i < 64; ++i)
    values[i] = i == 37 ? 0 : (int32_t)i - (int32_t)argc;
  return (int)((sum_until_zero(values, 64) +
                sum_reverse((const uint32_t *)values, 64) +
                sum_pointer_walk((const uint32_t *)values, 64)) &
               0x7fu) +
         (argv[0][0] == 0);
}
