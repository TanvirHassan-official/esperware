#include <stddef.h>
#include <stdint.h>

uint64_t sum_tail_recursive(const uint32_t *values, size_t count,
                            uint64_t sum) {
  if (count == 0)
    return sum;
  return sum_tail_recursive(values + 1, count - 1, sum + *values);
}

uint64_t sum_non_tail_recursive(const uint32_t *values, size_t count) {
  if (count == 0)
    return 0;
  return *values ^ (sum_non_tail_recursive(values + 1, count - 1) * 3u);
}

uint64_t sum_iterative(const uint32_t *values, size_t count) {
  uint64_t sum = 0;
  for (size_t i = 0; i < count; ++i)
    sum += values[i];
  return sum;
}

int main(int argc, char **argv) {
  uint32_t values[16];
  for (size_t i = 0; i < 16; ++i)
    values[i] = (uint32_t)(i + argc + argv[0][0]);
  return (int)((sum_tail_recursive(values, 16, 0) +
                sum_non_tail_recursive(values, 16) +
                sum_iterative(values, 16)) &
               0x7fu);
}
