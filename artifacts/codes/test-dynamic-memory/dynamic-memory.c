#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

uint64_t allocated_sum(size_t count, uint32_t seed) {
  uint32_t *values = calloc(count, sizeof(*values));
  if (values == NULL)
    return 0;

  for (size_t i = 0; i < count; ++i)
    values[i] = seed + (uint32_t)i;

  uint32_t *larger = realloc(values, (count + 1) * sizeof(*values));
  if (larger == NULL) {
    free(values);
    return 0;
  }
  values = larger;
  values[count] = seed ^ 0x55aa;

  uint64_t sum = 0;
  for (size_t i = 0; i <= count; ++i)
    sum += values[i];
  free(values);
  return sum;
}

int main(int argc, char **argv) {
  size_t count = 8u + ((unsigned char)argv[0][0] & 7u);
  return (int)(allocated_sum(count, (uint32_t)argc) & 0x7fu);
}
