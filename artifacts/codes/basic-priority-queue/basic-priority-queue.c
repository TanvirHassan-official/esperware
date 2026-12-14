#include <stddef.h>
#include <stdint.h>

// Heap build by repeated sift-up vs bottom-up sift-down; heap pop vs sorted-array queue.
uint32_t heap_build_by_push(const uint32_t *values, size_t count,
                            uint32_t *heap) {
  for (size_t i = 0; i < count; ++i) {
    heap[i] = values[i];
    size_t child = i;
    while (child > 0) {
      size_t parent = (child - 1) / 2;
      if (heap[parent] <= heap[child])
        break;
      uint32_t tmp = heap[parent];
      heap[parent] = heap[child];
      heap[child] = tmp;
      child = parent;
    }
  }
  uint32_t checksum = 0;
  for (size_t i = 0; i < count; ++i)
    checksum += heap[i] * (uint32_t)(i + 1);
  return checksum;
}

uint32_t heap_build_floyd(uint32_t *heap, size_t count) {
  for (size_t start = count / 2; start-- > 0;) {
    size_t parent = start;
    for (;;) {
      size_t child = 2 * parent + 1;
      if (child >= count)
        break;
      if (child + 1 < count && heap[child + 1] < heap[child])
        ++child;
      if (heap[parent] <= heap[child])
        break;
      uint32_t tmp = heap[parent];
      heap[parent] = heap[child];
      heap[child] = tmp;
      parent = child;
    }
  }
  uint32_t checksum = 0;
  for (size_t i = 0; i < count; ++i)
    checksum += heap[i] * (uint32_t)(i + 1);
  return checksum;
}

// Requires a valid min-heap and pops <= count.
uint64_t heap_pop_min_sum(uint32_t *heap, size_t count, size_t pops) {
  uint64_t sum = 0;
  for (; pops > 0; --pops) {
    sum += heap[0];
    --count;
    heap[0] = heap[count];
    size_t parent = 0;
    for (;;) {
      size_t child = 2 * parent + 1;
      if (child >= count)
        break;
      if (child + 1 < count && heap[child + 1] < heap[child])
        ++child;
      if (heap[parent] <= heap[child])
        break;
      uint32_t tmp = heap[parent];
      heap[parent] = heap[child];
      heap[child] = tmp;
      parent = child;
    }
  }
  return sum;
}

// Descending sorted array: minimum sits at the end, so pop is O(1).
uint64_t sorted_array_queue_sum(const uint32_t *values, size_t count,
                                uint32_t *sorted, size_t pops) {
  for (size_t i = 0; i < count; ++i) {
    uint32_t value = values[i];
    size_t j = i;
    while (j > 0 && sorted[j - 1] < value) {
      sorted[j] = sorted[j - 1];
      --j;
    }
    sorted[j] = value;
  }
  uint64_t sum = 0;
  for (size_t p = 0; p < pops; ++p)
    sum += sorted[count - 1 - p];
  return sum;
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  uint32_t values[64];
  uint32_t pushed[64];
  uint32_t floyd[64];
  uint32_t popped[64];
  uint32_t sorted[64];
  for (size_t i = 0; i < 64; ++i) {
    values[i] = (seed + (uint32_t)i * 2654435761u) >> 8;
    floyd[i] = values[i];
  }
  uint64_t total = heap_build_by_push(values, 64, pushed);
  total += heap_build_floyd(floyd, 64);
  for (size_t i = 0; i < 64; ++i)
    popped[i] = floyd[i];
  total += heap_pop_min_sum(popped, 64, 16);
  total += sorted_array_queue_sum(values, 64, sorted, 16);
  return (int)(total & 0x7fu) + (argv[0][0] == 0);
}