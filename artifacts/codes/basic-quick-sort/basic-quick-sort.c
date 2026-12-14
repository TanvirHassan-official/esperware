#include <stddef.h>
#include <stdint.h>

struct sort_range {
  int32_t *base;
  size_t count;
};

// Variants contrast partition schemes and how recursive calls are lowered.
size_t quicksort_lomuto_recursive(int32_t *values, size_t count) {
  if (count < 2)
    return 0;
  int32_t pivot = values[count - 1];
  size_t store = 0;
  for (size_t i = 0; i < count - 1; ++i) {
    if (values[i] < pivot) {
      int32_t saved = values[i];
      values[i] = values[store];
      values[store++] = saved;
    }
  }
  values[count - 1] = values[store];
  values[store] = pivot;
  return 1 + quicksort_lomuto_recursive(values, store) +
         quicksort_lomuto_recursive(values + store + 1, count - store - 1);
}

size_t quicksort_hoare_recursive(int32_t *values, size_t count) {
  if (count < 2)
    return 0;
  int32_t pivot = values[(count - 1) / 2];
  size_t left = 0;
  size_t right = count - 1;
  for (;;) {
    while (values[left] < pivot)
      ++left;
    while (values[right] > pivot)
      --right;
    if (left >= right)
      break;
    int32_t saved = values[left];
    values[left++] = values[right];
    values[right--] = saved;
  }
  size_t split = right + 1;
  return 1 + quicksort_hoare_recursive(values, split) +
         quicksort_hoare_recursive(values + split, count - split);
}

size_t quicksort_loop_on_larger_side(int32_t *values, size_t count) {
  size_t depth = 0;
  while (count > 1) {
    int32_t pivot = values[count - 1];
    size_t store = 0;
    for (size_t i = 0; i < count - 1; ++i) {
      if (values[i] < pivot) {
        int32_t saved = values[i];
        values[i] = values[store];
        values[store++] = saved;
      }
    }
    values[count - 1] = values[store];
    values[store] = pivot;
    size_t upper = count - store - 1;
    size_t child;
    if (store < upper) {
      child = 1 + quicksort_loop_on_larger_side(values, store);
      values += store + 1;
      count = upper;
    } else {
      child = 1 + quicksort_loop_on_larger_side(values + store + 1, upper);
      count = store;
    }
    depth = child > depth ? child : depth;
  }
  return depth;
}

size_t quicksort_explicit_stack(int32_t *values, size_t count) {
  struct sort_range stack[66] = {{values, count}};
  size_t top = 1;
  size_t partitions = 0;
  while (top > 0) {
    struct sort_range range = stack[--top];
    if (range.count < 2)
      continue;
    int32_t pivot = range.base[range.count - 1];
    size_t store = 0;
    for (size_t i = 0; i < range.count - 1; ++i) {
      if (range.base[i] < pivot) {
        int32_t saved = range.base[i];
        range.base[i] = range.base[store];
        range.base[store++] = saved;
      }
    }
    range.base[range.count - 1] = range.base[store];
    range.base[store] = pivot;
    struct sort_range lower = {range.base, store};
    struct sort_range upper = {range.base + store + 1, range.count - store - 1};
    // The smaller range goes on top, which bounds the stack logarithmically.
    stack[top++] = lower.count > upper.count ? lower : upper;
    stack[top++] = lower.count > upper.count ? upper : lower;
    ++partitions;
  }
  return partitions;
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];
  int32_t values[4][64];
  for (size_t variant = 0; variant < 4; ++variant)
    for (size_t i = 0; i < 64; ++i)
      values[variant][i] = (int32_t)(((uint32_t)i * 37u + seed) % 101u) - 50;

  size_t work = quicksort_lomuto_recursive(values[0], 64);
  work += quicksort_hoare_recursive(values[1], 64);
  work += quicksort_loop_on_larger_side(values[2], 64);
  work += quicksort_explicit_stack(values[3], 64);

  uint32_t digest = (uint32_t)work;
  for (size_t variant = 0; variant < 4; ++variant)
    for (size_t i = 0; i < 64; ++i)
      digest = digest * 31u + (uint32_t)values[variant][i];

  return (int)(digest & 0x7fu) + (argv[0][0] == 0);
}