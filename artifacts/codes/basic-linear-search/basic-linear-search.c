#include <stddef.h>
#include <stdint.h>

struct kv_pair {
  int32_t key;
  int32_t val;
};

// Variants contrast loop shape, sentinel, unrolling, branchless scan, and layout.
size_t linear_find_first_index(const int32_t *arr, size_t count, int32_t target) {
  for (size_t i = 0; i < count; ++i) {
    if (arr[i] == target)
      return i;
  }
  return count;
}

size_t linear_find_last_reverse(const int32_t *arr, size_t count, int32_t target) {
  size_t i = count;
  while (i > 0) {
    --i;
    if (arr[i] == target)
      return i;
  }
  return count;
}

size_t linear_find_pointer_walk(const int32_t *arr, size_t count, int32_t target) {
  const int32_t *end = arr + count;
  for (const int32_t *p = arr; p != end; ++p) {
    if (*p == target)
      return (size_t)(p - arr);
  }
  return count;
}

// Caller reserves buf[count] as a writable sentinel slot.
size_t linear_find_sentinel(int32_t *buf, size_t count, int32_t target) {
  buf[count] = target;
  size_t i = 0;
  while (buf[i] != target)
    ++i;
  return i;
}

size_t linear_find_unrolled4(const int32_t *arr, size_t count, int32_t target) {
  size_t i = 0;
  while (i + 4 <= count) {
    if (arr[i] == target)
      return i;
    if (arr[i + 1] == target)
      return i + 1;
    if (arr[i + 2] == target)
      return i + 2;
    if (arr[i + 3] == target)
      return i + 3;
    i += 4;
  }
  while (i < count) {
    if (arr[i] == target)
      return i;
    ++i;
  }
  return count;
}

size_t linear_find_branchless_last(const int32_t *arr, size_t count, int32_t target) {
  size_t idx = count;
  for (size_t i = 0; i < count; ++i)
    idx = (arr[i] == target) ? i : idx;
  return idx;
}

size_t linear_find_branchless_first(const int32_t *arr, size_t count, int32_t target) {
  size_t idx = count;
  uint32_t found = 0;
  for (size_t i = 0; i < count; ++i) {
    uint32_t hit = (arr[i] == target) ? 1u : 0u;
    uint32_t take = hit & (found ^ 1u);
    idx = take ? i : idx;
    found |= hit;
  }
  return idx;
}

size_t linear_find_two_sided(const int32_t *arr, size_t count, int32_t target) {
  if (count == 0)
    return 0;
  size_t lo = 0;
  size_t hi = count - 1;
  while (lo <= hi) {
    if (arr[lo] == target)
      return lo;
    if (arr[hi] == target)
      return hi;
    if (hi == 0)
      break;
    ++lo;
    --hi;
  }
  return count;
}

size_t linear_find_early_stop_sorted(const int32_t *arr, size_t count, int32_t target) {
  for (size_t i = 0; i < count; ++i) {
    if (arr[i] == target)
      return i;
    if (arr[i] > target)
      break;
  }
  return count;
}

size_t linear_count_matches(const int32_t *arr, size_t count, int32_t target) {
  size_t hits = 0;
  for (size_t i = 0; i < count; ++i)
    hits += (arr[i] == target) ? 1u : 0u;
  return hits;
}

int32_t linear_find_kv_aos(const struct kv_pair *pairs, size_t count, int32_t target,
                           int32_t fallback) {
  for (size_t i = 0; i < count; ++i) {
    if (pairs[i].key == target)
      return pairs[i].val;
  }
  return fallback;
}

int32_t linear_find_kv_soa(const int32_t *keys, const int32_t *vals, size_t count,
                           int32_t target, int32_t fallback) {
  for (size_t i = 0; i < count; ++i) {
    if (keys[i] == target)
      return vals[i];
  }
  return fallback;
}

int main(int argc, char **argv) {
  enum { N = 64 };
  int32_t data[N + 1];
  int32_t sorted[N];
  int32_t keys[N];
  int32_t vals[N];
  struct kv_pair pairs[N];
  uint32_t seed = (uint32_t)argc;
  if (argv[0][0])
    seed += (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < N; ++i) {
    uint32_t h = (uint32_t)(i * 7u) ^ seed;
    data[i] = (int32_t)(h & 31u);
    sorted[i] = (int32_t)(i * 2u) + (int32_t)(seed & 3u);
    keys[i] = (int32_t)(i * 3u) + (int32_t)(seed & 1u);
    vals[i] = (int32_t)((i * 5u + seed) & 63u);
    pairs[i].key = keys[i];
    pairs[i].val = vals[i];
  }

  int32_t target = (int32_t)((seed * 3u + 5u) & 31u);
  int32_t sorted_target = (int32_t)(((seed + 11u) & 31u) * 2u + (seed & 3u));
  int32_t kv_target = (int32_t)(((seed + 7u) & 31u) * 3u + (seed & 1u));

  uint64_t acc = 0;
  acc += linear_find_first_index(data, N, target);
  acc += linear_find_last_reverse(data, N, target);
  acc += linear_find_pointer_walk(data, N, target);
  acc += linear_find_sentinel(data, N, target);
  acc += linear_find_unrolled4(data, N, target);
  acc += linear_find_branchless_last(data, N, target);
  acc += linear_find_branchless_first(data, N, target);
  acc += linear_find_two_sided(data, N, target);
  acc += linear_find_early_stop_sorted(sorted, N, sorted_target);
  acc += linear_count_matches(data, N, target);
  acc += (uint32_t)linear_find_kv_aos(pairs, N, kv_target, -1);
  acc += (uint32_t)linear_find_kv_soa(keys, vals, N, kv_target, -1);

  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
