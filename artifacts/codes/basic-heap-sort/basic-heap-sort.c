#include <stddef.h>
#include <stdint.h>

// Variants differ in how an element is sifted down the max-heap.
void heap_sort_iterative(int32_t *values, size_t count) {
  size_t start = count / 2;
  size_t end = count;
  while (end > 1) {
    if (start > 0) {
      --start;
    } else {
      --end;
      int32_t top = values[0];
      values[0] = values[end];
      values[end] = top;
    }
    size_t root = start;
    while (root < end / 2) {
      size_t child = 2 * root + 1;
      if (child + 1 < end && values[child] < values[child + 1])
        ++child;
      if (values[root] >= values[child])
        break;
      int32_t temp = values[root];
      values[root] = values[child];
      values[child] = temp;
      root = child;
    }
  }
}

void sift_down_tail_recursive(int32_t *values, size_t root, size_t count) {
  if (root >= count / 2)
    return;
  size_t child = 2 * root + 1;
  if (child + 1 < count && values[child] < values[child + 1])
    ++child;
  if (values[root] >= values[child])
    return;
  int32_t temp = values[root];
  values[root] = values[child];
  values[child] = temp;
  sift_down_tail_recursive(values, child, count);
}

void heap_sort_recursive(int32_t *values, size_t count) {
  for (size_t start = count / 2; start > 0; --start)
    sift_down_tail_recursive(values, start - 1, count);
  for (size_t end = count; end > 1; --end) {
    int32_t top = values[0];
    values[0] = values[end - 1];
    values[end - 1] = top;
    sift_down_tail_recursive(values, 0, end - 1);
  }
}

void heap_sort_bottom_up(int32_t *values, size_t count) {
  size_t start = count / 2;
  size_t end = count;
  while (end > 1) {
    if (start > 0) {
      --start;
    } else {
      --end;
      int32_t top = values[0];
      values[0] = values[end];
      values[end] = top;
    }
    size_t node = start;
    while (node < end / 2) {
      size_t child = 2 * node + 1;
      if (child + 1 < end && values[child] < values[child + 1])
        ++child;
      node = child;
    }
    while (values[node] < values[start])
      node = (node - 1) / 2;
    int32_t carried = values[node];
    values[node] = values[start];
    while (node > start) {
      node = (node - 1) / 2;
      int32_t temp = values[node];
      values[node] = carried;
      carried = temp;
    }
  }
}

int main(int argc, char **argv) {
  int32_t iterative[64];
  int32_t recursive[64];
  int32_t bottom_up[64];
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];
  for (size_t i = 0; i < 64; ++i) {
    uint32_t mixed = ((uint32_t)i * 53u + seed * 13u) % 97u;
    int32_t value = (int32_t)mixed - 48;
    iterative[i] = value;
    recursive[i] = value;
    bottom_up[i] = value;
  }

  heap_sort_iterative(iterative, 64);
  heap_sort_recursive(recursive, 64);
  heap_sort_bottom_up(bottom_up, 64);

  uint32_t result = 0;
  for (size_t i = 0; i < 64; ++i) {
    result = result * 31u + (uint32_t)iterative[i];
    result = result * 31u + (uint32_t)recursive[i];
    result = result * 31u + (uint32_t)bottom_up[i];
  }
  return (int)(result & 0x7fu) + (argv[0][0] == 0);
}