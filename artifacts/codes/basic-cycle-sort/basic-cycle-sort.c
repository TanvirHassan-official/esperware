#include <stddef.h>
#include <stdint.h>

// Ranking by scan is quadratic; a value that names its own slot needs no scan.
size_t cycle_sort_distinct(uint32_t *values, size_t count) {
  size_t writes = 0;
  for (size_t start = 0; start + 1 < count; ++start) {
    uint32_t item = values[start];
    size_t target = start;
    for (size_t i = start + 1; i < count; ++i)
      target += values[i] < item;
    if (target == start)
      continue;
    do {
      uint32_t displaced = values[target];
      values[target] = item;
      item = displaced;
      ++writes;
      target = start;
      for (size_t i = start + 1; i < count; ++i)
        target += values[i] < item;
    } while (target != start);
    values[start] = item;
    ++writes;
  }
  return writes;
}

size_t cycle_sort_duplicates(uint32_t *values, size_t count) {
  size_t writes = 0;
  for (size_t start = 0; start + 1 < count; ++start) {
    uint32_t item = values[start];
    size_t target = start;
    do {
      target = start;
      for (size_t i = start + 1; i < count; ++i)
        target += values[i] < item;
      // An item ranked at start on the first pass is already in place.
      if (target == start && item == values[start])
        break;
      while (item == values[target])
        ++target;
      uint32_t displaced = values[target];
      values[target] = item;
      item = displaced;
      ++writes;
    } while (target != start);
  }
  return writes;
}

// Requires values to be a permutation of 0..count-1.
size_t cycle_sort_permutation(uint32_t *values, size_t count) {
  size_t writes = 0;
  for (size_t i = 0; i < count; ++i) {
    while (values[i] != i) {
      uint32_t home = values[i];
      values[i] = values[home];
      values[home] = home;
      ++writes;
    }
  }
  return writes;
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];
  uint32_t distinct[64];
  uint32_t duplicates[64];
  uint32_t permutation[64];
  for (size_t i = 0; i < 64; ++i) {
    distinct[i] = (((uint32_t)i * 37u + seed) & 63u) * 3u;
    duplicates[i] = ((uint32_t)i * 11u + seed) % 9u;
    permutation[i] = ((uint32_t)i * 29u + seed) & 63u;
  }

  size_t writes = cycle_sort_distinct(distinct, 64);
  writes += cycle_sort_duplicates(duplicates, 64);
  writes += cycle_sort_permutation(permutation, 64);

  uint32_t hash = (uint32_t)writes;
  for (size_t i = 0; i < 64; ++i) {
    hash = hash * 31u + distinct[i];
    hash = hash * 31u + duplicates[i];
    hash = hash * 31u + permutation[i];
  }
  return (int)(hash & 0x7fu) + (argv[0][0] == 0);
}