#include <stddef.h>
#include <stdint.h>

uint64_t sum_for(const uint32_t *values, size_t count) {
  uint64_t sum = 0;
  for (size_t i = 0; i < count; ++i)
    sum += values[i];
  return sum;
}

uint64_t sum_while(const uint32_t *values, size_t count) {
  uint64_t sum = 0;
  size_t i = 0;
  while (i < count)
    sum += values[i++];
  return sum;
}

uint64_t sum_do_while(const uint32_t *values, size_t count) {
  if (count == 0)
    return 0;
  uint64_t sum = 0;
  size_t i = 0;
  do
    sum += values[i++];
  while (i < count);
  return sum;
}

uint64_t sum_two_ended(const uint32_t *values, size_t count) {
  uint64_t sum = 0;
  for (size_t left = 0, right = count; left < right; ++left, --right) {
    sum += values[left];
    if (left + 1 < right)
      sum += values[right - 1];
  }
  return sum;
}

uint64_t sum_two_counters(const uint32_t *left, const uint32_t *right,
                          size_t left_count, size_t right_count) {
  uint64_t sum = 0;
  for (size_t i = 0, j = 0; i < left_count && j < right_count; ++i, j += 2)
    sum += left[i] + right[j];
  return sum;
}

uint64_t recurrence_128(const uint32_t *values) {
  uint64_t state = 1;
  for (size_t i = 0; i < 128; ++i)
    state = state * 33 + values[i] + i;
  return state;
}

int main(int argc, char **argv) {
  uint32_t a[128], b[256];
  size_t count = 32u + ((unsigned char)argv[0][0] & 31u);
  for (size_t i = 0; i < 128; ++i)
    a[i] = (uint32_t)(i + argc);
  for (size_t i = 0; i < 256; ++i)
    b[i] = (uint32_t)(i * 3u + argc);
  return (int)((sum_for(a, count) + sum_while(a, count) +
                sum_do_while(a, count) + sum_two_ended(a, count) +
                sum_two_counters(a, b, count, 2 * count) + recurrence_128(a)) &
               0x7fu);
}
