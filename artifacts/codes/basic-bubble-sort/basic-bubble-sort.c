#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Variants contrast pass bounds, exit conditions, swap lowering, and recursion.
size_t bubble_sort_full_passes(int32_t *values, size_t count) {
  size_t swaps = 0;
  for (size_t pass = 1; pass < count; ++pass) {
    for (size_t i = 1; i <= count - pass; ++i) {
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

size_t bubble_sort_early_exit(int32_t *values, size_t count) {
  size_t passes = 0;
  bool swapped = true;
  for (size_t end = count; end > 1 && swapped; --end) {
    swapped = false;
    for (size_t i = 1; i < end; ++i) {
      if (values[i - 1] > values[i]) {
        int32_t saved = values[i - 1];
        values[i - 1] = values[i];
        values[i] = saved;
        swapped = true;
      }
    }
    ++passes;
  }
  return passes;
}

size_t bubble_sort_last_swap_bound(int32_t *values, size_t count) {
  size_t passes = 0;
  size_t end = count;
  while (end > 1) {
    size_t last_swap = 0;
    for (size_t i = 1; i < end; ++i) {
      if (values[i - 1] > values[i]) {
        int32_t saved = values[i - 1];
        values[i - 1] = values[i];
        values[i] = saved;
        last_swap = i;
      }
    }
    end = last_swap; // Elements at and after the last swap are final.
    ++passes;
  }
  return passes;
}

size_t bubble_sort_branchless_swap(int32_t *values, size_t count) {
  size_t swaps = 0;
  for (size_t end = count; end > 1; --end) {
    for (size_t i = 1; i < end; ++i) {
      int32_t left = values[i - 1];
      int32_t right = values[i];
      values[i - 1] = left < right ? left : right;
      values[i] = left < right ? right : left;
      swaps += (size_t)(left > right);
    }
  }
  return swaps;
}

size_t bubble_sort_tail_recursive(int32_t *values, size_t count, size_t swaps) {
  if (count < 2)
    return swaps;
  for (size_t i = 1; i < count; ++i) {
    if (values[i - 1] > values[i]) {
      int32_t saved = values[i - 1];
      values[i - 1] = values[i];
      values[i] = saved;
      ++swaps;
    }
  }
  return bubble_sort_tail_recursive(values, count - 1, swaps);
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];
  int32_t values[5][64];
  for (size_t variant = 0; variant < 5; ++variant)
    for (size_t i = 0; i < 64; ++i)
      values[variant][i] = (int32_t)(((uint32_t)i * 37u + seed) % 101u) - 50;

  size_t work = bubble_sort_full_passes(values[0], 64);
  work += bubble_sort_early_exit(values[1], 64);
  work += bubble_sort_last_swap_bound(values[2], 64);
  work += bubble_sort_branchless_swap(values[3], 64);
  work += bubble_sort_tail_recursive(values[4], 64, 0);

  uint32_t digest = (uint32_t)work;
  for (size_t variant = 0; variant < 5; ++variant)
    for (size_t i = 0; i < 64; ++i)
      digest = digest * 31u + (uint32_t)values[variant][i];

  return (int)(digest & 0x7fu) + (argv[0][0] == 0);
}