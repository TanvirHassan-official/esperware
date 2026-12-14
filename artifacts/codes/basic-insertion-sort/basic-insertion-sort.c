#include <stddef.h>
#include <stdint.h>

// Variants differ in data movement, position search, and inner-loop guards.
size_t insertion_sort_swap(int32_t *values, size_t count) {
  size_t swaps = 0;
  for (size_t i = 1; i < count; ++i) {
    for (size_t j = i; j > 0 && values[j - 1] > values[j]; --j) {
      int32_t held = values[j];
      values[j] = values[j - 1];
      values[j - 1] = held;
      ++swaps;
    }
  }
  return swaps;
}

size_t insertion_sort_shift(int32_t *values, size_t count) {
  size_t shifts = 0;
  for (size_t i = 1; i < count; ++i) {
    int32_t key = values[i];
    size_t j = i;
    while (j > 0 && values[j - 1] > key) {
      values[j] = values[j - 1];
      --j;
    }
    values[j] = key;
    shifts += i - j;
  }
  return shifts;
}

size_t insertion_sort_binary_search(int32_t *values, size_t count) {
  size_t probes = 0;
  for (size_t i = 1; i < count; ++i) {
    int32_t key = values[i];
    size_t low = 0;
    size_t high = i;
    while (low < high) {
      size_t mid = low + (high - low) / 2;
      if (values[mid] <= key)
        low = mid + 1;
      else
        high = mid;
      ++probes;
    }
    for (size_t j = i; j > low; --j)
      values[j] = values[j - 1];
    values[low] = key;
  }
  return probes;
}

size_t insertion_sort_sentinel(int32_t *values, size_t count) {
  if (count < 2)
    return 0;
  size_t smallest = 0;
  for (size_t i = 1; i < count; ++i)
    if (values[i] < values[smallest])
      smallest = i;
  int32_t minimum = values[smallest];
  values[smallest] = values[0];
  values[0] = minimum;
  size_t shifts = 0;
  for (size_t i = 2; i < count; ++i) {
    int32_t key = values[i];
    size_t j = i;
    // values[0] is the minimum, so this loop needs no bounds check.
    for (; values[j - 1] > key; --j, ++shifts)
      values[j] = values[j - 1];
    values[j] = key;
  }
  return shifts;
}

int main(int argc, char **argv) {
  int32_t swapped[64];
  int32_t shifted[64];
  int32_t searched[64];
  int32_t guarded[64];
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];
  for (size_t i = 0; i < 64; ++i) {
    int32_t value = (int32_t)(((uint32_t)i * 37u + seed) % 101u) - 50;
    swapped[i] = value;
    shifted[i] = value;
    searched[i] = value;
    guarded[i] = value;
  }

  size_t work = insertion_sort_swap(swapped, 64) +
                insertion_sort_shift(shifted, 64);
  work += insertion_sort_binary_search(searched, 64) +
          insertion_sort_sentinel(guarded, 64);

  uint32_t digest = (uint32_t)work;
  for (size_t i = 0; i < 64; ++i) {
    digest = digest * 31u + (uint32_t)swapped[i];
    digest = digest * 31u + (uint32_t)shifted[i];
    digest = digest * 31u + (uint32_t)searched[i];
    digest = digest * 31u + (uint32_t)guarded[i];
  }
  return (int)(digest & 0x7fu) + (argv[0][0] == 0);
}