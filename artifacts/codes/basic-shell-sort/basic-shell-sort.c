#include <stddef.h>
#include <stdint.h>

// Gap sequences: halving shifts, Knuth divides by 3, Ciura loads from a table.
uint32_t shell_sort_halving_gaps(int32_t *values, size_t count) {
  uint32_t moves = 0;
  for (size_t gap = count / 2; gap > 0; gap /= 2) {
    for (size_t i = gap; i < count; ++i) {
      int32_t key = values[i];
      size_t j = i;
      while (j >= gap && values[j - gap] > key) {
        values[j] = values[j - gap];
        j -= gap;
        ++moves;
      }
      values[j] = key;
    }
  }
  return moves;
}

uint32_t shell_sort_knuth_gaps(int32_t *values, size_t count) {
  uint32_t moves = 0;
  size_t gap = 1;
  while (gap < count / 3)
    gap = gap * 3 + 1;
  for (; gap > 0; gap /= 3) {
    for (size_t i = gap; i < count; ++i) {
      int32_t key = values[i];
      size_t j = i;
      while (j >= gap && values[j - gap] > key) {
        values[j] = values[j - gap];
        j -= gap;
        ++moves;
      }
      values[j] = key;
    }
  }
  return moves;
}

uint32_t shell_sort_ciura_table(int32_t *values, size_t count) {
  const size_t gaps[] = {701, 301, 132, 57, 23, 10, 4, 1};
  uint32_t moves = 0;
  for (size_t g = 0; g < sizeof gaps / sizeof gaps[0]; ++g) {
    size_t gap = gaps[g];
    for (size_t i = gap; i < count; ++i) {
      int32_t key = values[i];
      size_t j = i;
      while (j >= gap && values[j - gap] > key) {
        values[j] = values[j - gap];
        j -= gap;
        ++moves;
      }
      values[j] = key;
    }
  }
  return moves;
}

int main(int argc, char **argv) {
  int32_t halving[64];
  int32_t knuth[64];
  int32_t ciura[64];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 64; ++i) {
    uint32_t mixed = ((uint32_t)i * 37u + seed * 13u) % 101u;
    halving[i] = (int32_t)mixed - 50;
    knuth[i] = halving[i];
    ciura[i] = halving[i];
  }

  uint32_t result = shell_sort_halving_gaps(halving, 64);
  result += shell_sort_knuth_gaps(knuth, 64);
  result += shell_sort_ciura_table(ciura, 64);

  for (size_t i = 0; i < 64; ++i) {
    uint32_t weight = (uint32_t)i + 1u;
    result += (uint32_t)(halving[i] + 50) * weight;
    result ^= (uint32_t)(knuth[i] + 50) * weight;
    result += (uint32_t)(ciura[i] + 50) * weight;
  }
  return (int)(result & 0x7fu) + (argv[0][0] == 0);
}