#include <stddef.h>
#include <stdint.h>

// Contrast: index loop vs pointer walk vs recursion vs branchless clamp for the same reduction shapes.
uint64_t sum_index_loop(const uint32_t *values, size_t count) {
  uint64_t sum = 0;
  for (size_t i = 0; i < count; ++i)
    sum += values[i];
  return sum;
}

uint64_t sum_pointer_walk(const uint32_t *values, size_t count) {
  uint64_t sum = 0;
  const uint32_t *end = values + count;
  for (const uint32_t *p = values; p != end; ++p)
    sum += *p;
  return sum;
}

uint64_t sum_recursive(const uint32_t *values, size_t count) {
  if (count == 0)
    return 0;
  return values[0] + sum_recursive(values + 1, count - 1);
}

uint32_t max_branch(const uint32_t *values, size_t count) {
  uint32_t best = 0;
  for (size_t i = 0; i < count; ++i) {
    if (values[i] > best)
      best = values[i];
  }
  return best;
}

uint32_t max_branchless(const uint32_t *values, size_t count) {
  uint32_t best = 0;
  for (size_t i = 0; i < count; ++i) {
    uint32_t mask = (uint32_t)0 - (uint32_t)(values[i] > best);
    best = (values[i] & mask) | (best & ~mask);
  }
  return best;
}

int main(int argc, char **argv) {
  uint32_t values[64];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 64; ++i) {
    seed = seed * 1664525u + 1013904223u;
    values[i] = (seed >> 8) & 0xffffu;
  }
  return (int)((sum_index_loop(values, 64) + sum_pointer_walk(values, 64) +
                sum_recursive(values, 64) + max_branch(values, 64) +
                max_branchless(values, 64)) &
               0x7fu) +
         (argv[0][0] == 0);
}