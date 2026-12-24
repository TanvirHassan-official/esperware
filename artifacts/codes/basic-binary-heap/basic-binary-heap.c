#include <stdint.h>

// Binary min-heaps contrast O(n log n) top-down push against O(n) bottom-up Floyd heapify.
typedef struct binary_heap {
  int32_t data[64];
  uint32_t size;
} binary_heap;

static void bh_sift_down(binary_heap *h, uint32_t idx) {
  int32_t val = h->data[idx];
  while (idx * 2u + 1u < h->size) {
    uint32_t child = idx * 2u + 1u;
    if (child + 1u < h->size && h->data[child + 1u] < h->data[child])
      child += 1u;
    if (val <= h->data[child])
      break;
    h->data[idx] = h->data[child];
    idx = child;
  }
  h->data[idx] = val;
}

void bh_push(binary_heap *h, int32_t val) {
  if (h->size >= 64u)
    return;
  uint32_t idx = h->size++;
  while (idx > 0u) {
    uint32_t parent = (idx - 1u) / 2u;
    if (h->data[parent] <= val)
      break;
    h->data[idx] = h->data[parent];
    idx = parent;
  }
  h->data[idx] = val;
}

int32_t bh_pop(binary_heap *h) {
  if (h->size == 0u)
    return 0;
  int32_t min_val = h->data[0];
  h->size -= 1u;
  if (h->size > 0u) {
    h->data[0] = h->data[h->size];
    bh_sift_down(h, 0u);
  }
  return min_val;
}

void bh_build_floyd(binary_heap *h, const int32_t *values, uint32_t count) {
  uint32_t n = count < 64u ? count : 64u;
  h->size = n;
  for (uint32_t i = 0u; i < n; ++i)
    h->data[i] = values[i];
  for (uint32_t i = n / 2u; i > 0u; --i)
    bh_sift_down(h, i - 1u);
}

int bh_is_valid(const binary_heap *h) {
  for (uint32_t i = 1u; i < h->size; ++i) {
    if (h->data[(i - 1u) / 2u] > h->data[i])
      return 0;
  }
  return 1;
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;
  if (argv[0][0])
    seed += (uint32_t)(unsigned char)argv[0][0];

  int32_t values[64];
  binary_heap pushed = {{0}, 0u};
  for (uint32_t i = 0u; i < 64u; ++i) {
    values[i] = (int32_t)((i * 37u + seed) % 101u);
    bh_push(&pushed, values[i]);
  }

  binary_heap floyd = {{0}, 0u};
  bh_build_floyd(&floyd, values, 64u);

  int ok = bh_is_valid(&pushed) && bh_is_valid(&floyd);
  int32_t sum = 0;
  for (uint32_t i = 0u; i < 8u; ++i)
    sum += bh_pop(&pushed) + bh_pop(&floyd);

  uint32_t result = (uint32_t)sum + (uint32_t)ok;
  return (int)(result & 0x7fu) + (argv[0][0] == 0);
}
