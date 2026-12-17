#include <stddef.h>
#include <stdint.h>

// Gap sequences and swap styles change the arithmetic and branches around one pass.
size_t comb_sort_divide_shrink(int32_t *values, size_t count) {
  size_t gap = count;
  size_t swaps = 0;
  int swapped = 1;
  while (gap > 1 || swapped) {
    if (gap > 1)
      gap = gap * 10u / 13u;
    swapped = 0;
    for (size_t i = 0; i + gap < count; ++i) {
      if (values[i] > values[i + gap]) {
        int32_t saved = values[i];
        values[i] = values[i + gap];
        values[i + gap] = saved;
        swapped = 1;
        ++swaps;
      }
    }
  }
  return swaps;
}

size_t comb_sort_shift_shrink(int32_t *values, size_t count) {
  size_t gap = count;
  size_t passes = 0;
  int swapped = 1;
  while (gap > 1 || swapped) {
    if (gap > 1)
      gap = (gap >> 1) + (gap >> 2);
    swapped = 0;
    for (size_t i = 0; i + gap < count; ++i) {
      if (values[i] > values[i + gap]) {
        int32_t saved = values[i];
        values[i] = values[i + gap];
        values[i + gap] = saved;
        swapped = 1;
      }
    }
    ++passes;
  }
  return passes;
}

size_t comb_sort_rule_of_eleven(int32_t *values, size_t count) {
  size_t gap = count;
  size_t gap_sum = 0;
  int swapped = 1;
  while (gap > 1 || swapped) {
    if (gap > 1) {
      gap = gap * 10u / 13u;
      if (gap == 9 || gap == 10)
        gap = 11;
    }
    gap_sum += gap;
    swapped = 0;
    for (size_t i = 0; i + gap < count; ++i) {
      if (values[i] > values[i + gap]) {
        int32_t saved = values[i];
        values[i] = values[i + gap];
        values[i + gap] = saved;
        swapped = 1;
      }
    }
  }
  return gap_sum;
}

size_t comb_sort_gap_table(int32_t *values, size_t count) {
  const size_t gaps[] = {48, 36, 27, 20, 15, 11, 8, 6, 4, 3, 2, 1};
  const size_t gap_count = sizeof gaps / sizeof gaps[0];
  size_t index = 0;
  size_t swaps = 0;
  int swapped = 1;
  while (index + 1 < gap_count || swapped) {
    size_t gap = gaps[index];
    swapped = 0;
    for (size_t i = 0; i + gap < count; ++i) {
      if (values[i] > values[i + gap]) {
        int32_t saved = values[i];
        values[i] = values[i + gap];
        values[i + gap] = saved;
        swapped = 1;
        ++swaps;
      }
    }
    if (index + 1 < gap_count)
      ++index;
  }
  return swaps;
}

size_t comb_sort_branchless_swap(int32_t *values, size_t count) {
  size_t gap = count;
  size_t swaps = 0;
  int swapped = 1;
  while (gap > 1 || swapped) {
    if (gap > 1)
      gap = gap * 10u / 13u;
    swapped = 0;
    for (size_t i = 0; i + gap < count; ++i) {
      int32_t left = values[i];
      int32_t right = values[i + gap];
      int out_of_order = left > right;
      values[i] = out_of_order ? right : left;
      values[i + gap] = out_of_order ? left : right;
      swapped |= out_of_order;
      swaps += (size_t)out_of_order;
    }
  }
  return swaps;
}

int main(int argc, char **argv) {
  int32_t divided[64];
  int32_t shifted[64];
  int32_t eleven[64];
  int32_t tabled[64];
  int32_t selected[64];
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];
  for (size_t i = 0; i < 64; ++i) {
    int32_t value = (int32_t)(((uint32_t)i * 37u + seed) % 101u) - 50;
    divided[i] = value;
    shifted[i] = value;
    eleven[i] = value;
    tabled[i] = value;
    selected[i] = value;
  }
  size_t stats = comb_sort_divide_shrink(divided, 64);
  stats += comb_sort_shift_shrink(shifted, 64) * 3u;
  stats += comb_sort_rule_of_eleven(eleven, 64) * 5u;
  stats += comb_sort_gap_table(tabled, 64) * 7u;
  stats += comb_sort_branchless_swap(selected, 64) * 11u;

  uint32_t hash = (uint32_t)stats;
  for (size_t i = 0; i < 64; ++i) {
    hash = hash * 31u + (uint32_t)divided[i];
    hash = hash * 31u + (uint32_t)shifted[i];
    hash = hash * 31u + (uint32_t)eleven[i];
    hash = hash * 31u + (uint32_t)tabled[i];
    hash = hash * 31u + (uint32_t)selected[i];
  }
  return (int)(hash & 0x7fu) + (argv[0][0] == 0);
}