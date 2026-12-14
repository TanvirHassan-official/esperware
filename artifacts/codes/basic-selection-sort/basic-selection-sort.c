#include <stddef.h>
#include <stdint.h>

typedef struct {
  int32_t key;
  uint32_t tag;
} Item;

// Variants differ in how the minimum is tracked, placed, and iterated.
void selection_sort_swap(int32_t *values, size_t count) {
  for (size_t i = 0; i + 1 < count; ++i) {
    size_t min = i;
    for (size_t j = i + 1; j < count; ++j) {
      if (values[j] < values[min])
        min = j;
    }
    if (min != i) {
      int32_t temp = values[i];
      values[i] = values[min];
      values[min] = temp;
    }
  }
}

void selection_sort_branchless(int32_t *values, size_t count) {
  for (size_t i = 0; i + 1 < count; ++i) {
    size_t min = i;
    int32_t smallest = values[i];
    for (size_t j = i + 1; j < count; ++j) {
      int32_t current = values[j];
      min = current < smallest ? j : min;
      smallest = current < smallest ? current : smallest;
    }
    values[min] = values[i];
    values[i] = smallest;
  }
}

void selection_sort_double_ended(int32_t *values, size_t count) {
  size_t left = 0;
  size_t right = count;
  while (right - left > 1) {
    size_t min = left;
    size_t max = left;
    for (size_t i = left + 1; i < right; ++i) {
      if (values[i] < values[min])
        min = i;
      if (values[i] > values[max])
        max = i;
    }
    --right;
    int32_t smallest = values[min];
    values[min] = values[left];
    values[left] = smallest;
    if (max == left)
      max = min; // The first swap moved the maximum.
    int32_t largest = values[max];
    values[max] = values[right];
    values[right] = largest;
    ++left;
  }
}

void selection_sort_stable_shift(Item *items, size_t count) {
  for (size_t i = 0; i + 1 < count; ++i) {
    size_t min = i;
    for (size_t j = i + 1; j < count; ++j) {
      if (items[j].key < items[min].key)
        min = j;
    }
    Item smallest = items[min];
    for (size_t k = min; k > i; --k)
      items[k] = items[k - 1];
    items[i] = smallest;
  }
}

void selection_sort_tail_recursive(int32_t *values, size_t count) {
  if (count < 2)
    return;
  size_t min = 0;
  for (size_t i = 1; i < count; ++i) {
    if (values[i] < values[min])
      min = i;
  }
  int32_t temp = values[0];
  values[0] = values[min];
  values[min] = temp;
  selection_sort_tail_recursive(values + 1, count - 1);
}

int main(int argc, char **argv) {
  int32_t swapped[64];
  int32_t branchless[64];
  int32_t double_ended[64];
  int32_t recursive[64];
  Item items[64];
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];
  for (size_t i = 0; i < 64; ++i) {
    uint32_t mixed = ((uint32_t)i * 37u + seed * 11u) % 101u;
    int32_t value = (int32_t)mixed - 50;
    swapped[i] = value;
    branchless[i] = value;
    double_ended[i] = value;
    recursive[i] = value;
    items[i].key = (int32_t)(mixed % 8u);
    items[i].tag = (uint32_t)i;
  }

  selection_sort_swap(swapped, 64);
  selection_sort_branchless(branchless, 64);
  selection_sort_double_ended(double_ended, 64);
  selection_sort_stable_shift(items, 64);
  selection_sort_tail_recursive(recursive, 64);

  uint32_t result = 0;
  for (size_t i = 0; i < 64; ++i) {
    result = result * 31u + (uint32_t)swapped[i];
    result = result * 31u + (uint32_t)branchless[i];
    result = result * 31u + (uint32_t)double_ended[i];
    result = result * 31u + (uint32_t)recursive[i];
    result = result * 31u + (uint32_t)items[i].key + items[i].tag;
  }
  return (int)(result & 0x7fu) + (argv[0][0] == 0);
}