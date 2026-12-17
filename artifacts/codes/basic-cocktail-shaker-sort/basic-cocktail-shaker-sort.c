#include <stddef.h>
#include <stdint.h>

// Bidirectional bubble passes, contrasted by loop bounds, exit tests, and selects.
size_t cocktail_sort_full_range(int32_t *values, size_t count) {
  size_t swaps = 0;
  for (size_t round = 0; round < count / 2; ++round) {
    for (size_t i = 1; i < count; ++i) {
      if (values[i - 1] > values[i]) {
        int32_t saved = values[i - 1];
        values[i - 1] = values[i];
        values[i] = saved;
        ++swaps;
      }
    }
    for (size_t i = count - 1; i > 0; --i) {
      if (values[i - 1] > values[i]) {
        int32_t saved = values[i - 1];
        values[i - 1] = values[i];
        values[i] = saved;
        ++swaps;
      }
    }
  }
  return swaps;
}

size_t cocktail_sort_early_exit(int32_t *values, size_t count) {
  size_t passes = 0;
  int swapped = 1;
  for (size_t first = 0, last = count; swapped && last - first > 1;
       ++first, --last) {
    swapped = 0;
    for (size_t i = first + 1; i < last; ++i) {
      if (values[i - 1] > values[i]) {
        int32_t saved = values[i - 1];
        values[i - 1] = values[i];
        values[i] = saved;
        swapped = 1;
      }
    }
    ++passes;
    if (!swapped)
      break;
    swapped = 0;
    for (size_t i = last - 1; i > first; --i) {
      if (values[i - 1] > values[i]) {
        int32_t saved = values[i - 1];
        values[i - 1] = values[i];
        values[i] = saved;
        swapped = 1;
      }
    }
    ++passes;
  }
  return passes;
}

size_t cocktail_sort_last_swap(int32_t *values, size_t count) {
  size_t first = 0;
  size_t last = count > 0 ? count - 1 : 0;
  size_t comparisons = 0;
  while (first < last) {
    size_t bound = first;
    for (size_t i = first; i < last; ++i, ++comparisons) {
      if (values[i] > values[i + 1]) {
        int32_t saved = values[i];
        values[i] = values[i + 1];
        values[i + 1] = saved;
        bound = i;
      }
    }
    last = bound;
    for (size_t i = last; i > first; --i, ++comparisons) {
      if (values[i - 1] > values[i]) {
        int32_t saved = values[i - 1];
        values[i - 1] = values[i];
        values[i] = saved;
        bound = i;
      }
    }
    first = bound;
  }
  return comparisons;
}

size_t cocktail_sort_branchless(int32_t *values, size_t count) {
  size_t swaps = 0;
  for (size_t first = 0, last = count; last - first > 1; ++first, --last) {
    for (size_t i = first + 1; i < last; ++i) {
      int32_t left = values[i - 1];
      int32_t right = values[i];
      values[i - 1] = left > right ? right : left;
      values[i] = left > right ? left : right;
      swaps += (size_t)(left > right);
    }
    for (size_t i = last - 1; i > first; --i) {
      int32_t left = values[i - 1];
      int32_t right = values[i];
      values[i - 1] = left > right ? right : left;
      values[i] = left > right ? left : right;
      swaps += (size_t)(left > right);
    }
  }
  return swaps;
}

int main(int argc, char **argv) {
  int32_t full[64];
  int32_t early[64];
  int32_t bounded[64];
  int32_t selected[64];
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];
  for (size_t i = 0; i < 64; ++i) {
    int32_t value = (int32_t)(((uint32_t)i * 37u + seed) % 101u) - 50;
    full[i] = value;
    early[i] = value;
    bounded[i] = value;
    selected[i] = value;
  }
  size_t stats = cocktail_sort_full_range(full, 64);
  stats += cocktail_sort_early_exit(early, 64) * 3u;
  stats += cocktail_sort_last_swap(bounded, 64) * 5u;
  stats += cocktail_sort_branchless(selected, 64) * 7u;

  uint32_t hash = (uint32_t)stats;
  for (size_t i = 0; i < 64; ++i) {
    hash = hash * 31u + (uint32_t)full[i];
    hash = hash * 31u + (uint32_t)early[i];
    hash = hash * 31u + (uint32_t)bounded[i];
    hash = hash * 31u + (uint32_t)selected[i];
  }
  return (int)(hash & 0x7fu) + (argv[0][0] == 0);
}