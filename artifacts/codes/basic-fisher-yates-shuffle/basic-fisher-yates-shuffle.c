#include <stddef.h>
#include <stdint.h>

typedef struct {
  uint32_t key;
  uint32_t val;
} ShuffleItem;

// Fisher-Yates variants contrasting direction, bounded-range sampling, and AoS/SoA layouts.
static uint32_t xorshift32(uint32_t *state) {
  uint32_t x = *state;
  x ^= x << 13u;
  x ^= x >> 17u;
  x ^= x << 5u;
  *state = x;
  return x;
}

static uint32_t lcg32(uint32_t *state) {
  *state = *state * 1664525u + 1013904223u;
  return *state;
}

static uint32_t hash_u32_arr(const uint32_t *a, size_t n) {
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < n; ++i)
    h = (h ^ a[i]) * 16777619u;
  return h;
}

uint32_t fy_backward_xorshift(const uint32_t *src, size_t n, uint32_t seed) {
  uint32_t a[64] = {0};
  if (n > 64)
    return 0u;
  for (size_t i = 0; i < n; ++i)
    a[i] = src[i];
  uint32_t rng = seed | 1u;
  for (size_t i = n; i > 1; --i) {
    size_t j = (size_t)(xorshift32(&rng) % (uint32_t)i);
    uint32_t t = a[i - 1];
    a[i - 1] = a[j];
    a[j] = t;
  }
  return hash_u32_arr(a, n);
}

uint32_t fy_forward_xorshift(const uint32_t *src, size_t n, uint32_t seed) {
  uint32_t a[64] = {0};
  if (n > 64)
    return 0u;
  for (size_t i = 0; i < n; ++i)
    a[i] = src[i];
  uint32_t rng = seed | 1u;
  for (size_t i = 0; i + 1 < n; ++i) {
    size_t span = n - i;
    size_t j = i + (size_t)(xorshift32(&rng) % (uint32_t)span);
    uint32_t t = a[i];
    a[i] = a[j];
    a[j] = t;
  }
  return hash_u32_arr(a, n);
}

uint32_t fy_inside_out(const uint32_t *src, size_t n, uint32_t seed) {
  uint32_t dst[64] = {0};
  if (n == 0 || n > 64)
    return 0u;
  uint32_t rng = seed | 1u;
  dst[0] = src[0];
  for (size_t i = 1; i < n; ++i) {
    size_t j = (size_t)(xorshift32(&rng) % (uint32_t)(i + 1));
    if (j != i)
      dst[i] = dst[j];
    dst[j] = src[i];
  }
  return hash_u32_arr(dst, n);
}

static uint32_t bounded_lemire(uint32_t *rng, uint32_t range) {
  uint32_t x = xorshift32(rng);
  uint64_t m = (uint64_t)x * (uint64_t)range;
  uint32_t l = (uint32_t)m;
  if (l < range) {
    uint32_t threshold = (0u - range) % range;
    while (l < threshold) {
      x = xorshift32(rng);
      m = (uint64_t)x * (uint64_t)range;
      l = (uint32_t)m;
    }
  }
  return (uint32_t)(m >> 32u);
}

uint32_t fy_lemire_range(const uint32_t *src, size_t n, uint32_t seed) {
  uint32_t a[64] = {0};
  if (n > 64)
    return 0u;
  for (size_t i = 0; i < n; ++i)
    a[i] = src[i];
  uint32_t rng = seed | 1u;
  for (size_t i = n; i > 1; --i) {
    size_t j = (size_t)bounded_lemire(&rng, (uint32_t)i);
    uint32_t t = a[i - 1];
    a[i - 1] = a[j];
    a[j] = t;
  }
  return hash_u32_arr(a, n);
}

static uint32_t bounded_mask(uint32_t *rng, uint32_t range) {
  uint32_t mask = 1u;
  while (mask < range)
    mask = (mask << 1u) | 1u;
  uint32_t v;
  do {
    v = xorshift32(rng) & mask;
  } while (v >= range);
  return v;
}

uint32_t fy_rejection_mask(const uint32_t *src, size_t n, uint32_t seed) {
  uint32_t a[64] = {0};
  if (n > 64)
    return 0u;
  for (size_t i = 0; i < n; ++i)
    a[i] = src[i];
  uint32_t rng = seed | 1u;
  for (size_t i = n; i > 1; --i) {
    size_t j = (size_t)bounded_mask(&rng, (uint32_t)i);
    uint32_t t = a[i - 1];
    a[i - 1] = a[j];
    a[j] = t;
  }
  return hash_u32_arr(a, n);
}

uint32_t fy_partial_k(const uint32_t *src, size_t n, size_t k, uint32_t seed) {
  uint32_t a[64] = {0};
  if (n > 64 || k > n)
    return 0u;
  for (size_t i = 0; i < n; ++i)
    a[i] = src[i];
  uint32_t rng = seed | 1u;
  for (size_t i = 0; i < k; ++i) {
    size_t j = i + (size_t)(xorshift32(&rng) % (uint32_t)(n - i));
    uint32_t t = a[i];
    a[i] = a[j];
    a[j] = t;
  }
  return hash_u32_arr(a, k);
}

uint32_t fy_pointer_walk(const uint32_t *src, size_t n, uint32_t seed) {
  uint32_t a[64] = {0};
  if (n == 0 || n > 64)
    return 0u;
  for (size_t i = 0; i < n; ++i)
    a[i] = src[i];
  uint32_t rng = seed | 1u;
  uint32_t *end = a + n;
  while (end > a + 1) {
    --end;
    uint32_t span = (uint32_t)(end - a) + 1u;
    uint32_t *pick = a + (xorshift32(&rng) % span);
    uint32_t t = *end;
    *end = *pick;
    *pick = t;
  }
  return hash_u32_arr(a, n);
}

uint32_t fy_lcg_swap_if_ne(const uint32_t *src, size_t n, uint32_t seed) {
  uint32_t a[64] = {0};
  if (n > 64)
    return 0u;
  for (size_t i = 0; i < n; ++i)
    a[i] = src[i];
  uint32_t rng = seed;
  for (size_t i = n; i > 1; --i) {
    size_t j = (size_t)(lcg32(&rng) % (uint32_t)i);
    if (j != i - 1) {
      uint32_t t = a[i - 1];
      a[i - 1] = a[j];
      a[j] = t;
    }
  }
  return hash_u32_arr(a, n);
}

uint32_t fy_unconditional_swap(const uint32_t *src, size_t n, uint32_t seed) {
  uint32_t a[64] = {0};
  if (n > 64)
    return 0u;
  for (size_t i = 0; i < n; ++i)
    a[i] = src[i];
  uint32_t rng = seed;
  for (size_t i = n; i > 1; --i) {
    size_t j = (size_t)(lcg32(&rng) % (uint32_t)i);
    uint32_t x = a[i - 1];
    uint32_t y = a[j];
    a[i - 1] = y;
    a[j] = x;
  }
  return hash_u32_arr(a, n);
}

uint32_t fy_sattolo_cycle(const uint32_t *src, size_t n, uint32_t seed) {
  uint32_t a[64] = {0};
  if (n > 64)
    return 0u;
  for (size_t i = 0; i < n; ++i)
    a[i] = src[i];
  uint32_t rng = seed | 1u;
  for (size_t i = n; i > 1; --i) {
    size_t j = (size_t)(xorshift32(&rng) % (uint32_t)(i - 1));
    uint32_t t = a[i - 1];
    a[i - 1] = a[j];
    a[j] = t;
  }
  return hash_u32_arr(a, n);
}

uint32_t fy_soa_pairs(const uint32_t *keys_src, const uint32_t *vals_src,
                      size_t n, uint32_t seed) {
  uint32_t keys[64] = {0};
  uint32_t vals[64] = {0};
  if (n > 64)
    return 0u;
  for (size_t i = 0; i < n; ++i) {
    keys[i] = keys_src[i];
    vals[i] = vals_src[i];
  }
  uint32_t rng = seed | 1u;
  for (size_t i = n; i > 1; --i) {
    size_t j = (size_t)(xorshift32(&rng) % (uint32_t)i);
    uint32_t tk = keys[i - 1];
    keys[i - 1] = keys[j];
    keys[j] = tk;
    uint32_t tv = vals[i - 1];
    vals[i - 1] = vals[j];
    vals[j] = tv;
  }
  return hash_u32_arr(keys, n) ^ hash_u32_arr(vals, n);
}

uint32_t fy_aos_items(const ShuffleItem *src, size_t n, uint32_t seed) {
  ShuffleItem items[64];
  if (n > 64)
    return 0u;
  for (size_t i = 0; i < n; ++i)
    items[i] = src[i];
  uint32_t rng = seed | 1u;
  for (size_t i = n; i > 1; --i) {
    size_t j = (size_t)(xorshift32(&rng) % (uint32_t)i);
    ShuffleItem t = items[i - 1];
    items[i - 1] = items[j];
    items[j] = t;
  }
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < n; ++i) {
    h = (h ^ items[i].key) * 16777619u;
    h = (h ^ items[i].val) * 16777619u;
  }
  return h;
}

int main(int argc, char **argv) {
  uint32_t keys[48];
  uint32_t vals[48];
  ShuffleItem items[48];
  for (size_t i = 0; i < 48; ++i) {
    keys[i] = (uint32_t)i * 3u + (uint32_t)(unsigned)argc;
    vals[i] = (uint32_t)(i ^ (size_t)(unsigned)argc) * 5u + 1u;
    items[i].key = keys[i];
    items[i].val = vals[i];
  }
  uint32_t seed = 0x9e3779b9u ^ ((uint32_t)(unsigned)argc * 2654435761u);
  uint32_t acc = 0;
  acc ^= fy_backward_xorshift(keys, 48, seed);
  acc += fy_forward_xorshift(keys, 48, seed + 1u);
  acc ^= fy_inside_out(keys, 48, seed + 2u);
  acc += fy_lemire_range(keys, 48, seed + 3u);
  acc ^= fy_rejection_mask(keys, 48, seed + 4u);
  acc += fy_partial_k(keys, 48, 12, seed + 5u);
  acc ^= fy_pointer_walk(keys, 48, seed + 6u);
  acc += fy_lcg_swap_if_ne(keys, 48, seed + 7u);
  acc ^= fy_unconditional_swap(keys, 48, seed + 8u);
  acc += fy_sattolo_cycle(keys, 48, seed + 9u);
  acc ^= fy_soa_pairs(keys, vals, 48, seed + 10u);
  acc += fy_aos_items(items, 48, seed + 11u);
  return (int)((acc + (uint32_t)(unsigned char)argv[0][0]) & 0x7fu);
}
