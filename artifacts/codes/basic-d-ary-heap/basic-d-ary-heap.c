#include <stdint.h>

// 4-ary min-heaps reduce tree height at the cost of scanning 4 children per sift-down step.
typedef struct d_heap {
  int32_t data[64];
  uint32_t size;
} d_heap;

static void dh_sift_down(d_heap *h, uint32_t idx) {
  int32_t val = h->data[idx];
  while (idx * 4u + 1u < h->size) {
    uint32_t first = idx * 4u + 1u;
    uint32_t end = first + 4u;
    if (end > h->size)
      end = h->size;
    uint32_t best = first;
    for (uint32_t c = first + 1u; c < end; ++c) {
      if (h->data[c] < h->data[best])
        best = c;
    }
    if (val <= h->data[best])
      break;
    h->data[idx] = h->data[best];
    idx = best;
  }
  h->data[idx] = val;
}

void dh_push(d_heap *h, int32_t val) {
  if (h->size >= 64u)
    return;
  uint32_t idx = h->size++;
  while (idx > 0u) {
    uint32_t parent = (idx - 1u) / 4u;
    if (h->data[parent] <= val)
      break;
    h->data[idx] = h->data[parent];
    idx = parent;
  }
  h->data[idx] = val;
}

int32_t dh_pop(d_heap *h) {
  if (h->size == 0u)
    return 0;
  int32_t min_val = h->data[0];
  h->size -= 1u;
  if (h->size > 0u) {
    h->data[0] = h->data[h->size];
    dh_sift_down(h, 0u);
  }
  return min_val;
}

void dh_build(d_heap *h, const int32_t *values, uint32_t count) {
  uint32_t n = count < 64u ? count : 64u;
  h->size = n;
  for (uint32_t i = 0u; i < n; ++i)
    h->data[i] = values[i];
  for (uint32_t i = (n + 2u) / 4u; i > 0u; --i)
    dh_sift_down(h, i - 1u);
}

int dh_is_valid(const d_heap *h) {
  for (uint32_t i = 1u; i < h->size; ++i) {
    if (h->data[(i - 1u) / 4u] > h->data[i])
      return 0;
  }
  return 1;
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;
  if (argv[0][0])
    seed += (uint32_t)(unsigned char)argv[0][0];

  int32_t values[64];
  d_heap pushed = {{0}, 0u};
  for (uint32_t i = 0u; i < 64u; ++i) {
    values[i] = (int32_t)((i * 29u + seed) % 97u);
    dh_push(&pushed, values[i]);
  }

  d_heap built = {{0}, 0u};
  dh_build(&built, values, 64u);

  int ok = dh_is_valid(&pushed) && dh_is_valid(&built);
  int32_t sum = 0;
  for (uint32_t i = 0u; i < 8u; ++i)
    sum += dh_pop(&pushed) + dh_pop(&built);

  uint32_t result = (uint32_t)sum + (uint32_t)ok;
  return (int)(result & 0x7fu) + (argv[0][0] == 0);
}
