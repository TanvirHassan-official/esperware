#include <stddef.h>
#include <stdint.h>

// Multiset count queries over four layouts: buckets, sorted array, hash table, pair list.

uint32_t bucket_multiset_count(const uint32_t *values, size_t count,
                               uint32_t query) {
  uint32_t buckets[32] = {0};
  for (size_t i = 0; i < count; ++i)
    buckets[values[i] & 31u] += 1u;
  return buckets[query & 31u];
}

static void sorted_insert(uint32_t *sorted, size_t size, uint32_t key) {
  size_t pos = size;
  while (pos > 0 && sorted[pos - 1] > key) {
    sorted[pos] = sorted[pos - 1];
    --pos;
  }
  sorted[pos] = key;
}

uint32_t sorted_multiset_count(const uint32_t *values, size_t count,
                               uint32_t query) {
  uint32_t sorted[64] = {0};
  if (count > 64)
    count = 64;
  for (size_t i = 0; i < count; ++i)
    sorted_insert(sorted, i, values[i]);
  size_t lo = 0, hi = count;
  while (lo < hi) {
    size_t mid = lo + (hi - lo) / 2;
    if (sorted[mid] < query)
      lo = mid + 1;
    else
      hi = mid;
  }
  size_t lower = lo;
  hi = count;
  while (lo < hi) {
    size_t mid = lo + (hi - lo) / 2;
    if (sorted[mid] <= query)
      lo = mid + 1;
    else
      hi = mid;
  }
  return (uint32_t)(lo - lower);
}

uint32_t hash_multiset_count(const uint32_t *values, size_t count,
                             uint32_t query) {
  uint32_t keys[128] = {0};
  uint32_t counts[128] = {0};
  if (count > 64)
    count = 64;
  for (size_t i = 0; i < count; ++i) {
    uint32_t slot = (values[i] * 0x9e3779b1u) >> 25;
    while (counts[slot] != 0 && keys[slot] != values[i])
      slot = (slot + 1u) & 127u;
    keys[slot] = values[i];
    counts[slot] += 1u;
  }
  uint32_t slot = (query * 0x9e3779b1u) >> 25;
  while (counts[slot] != 0) {
    if (keys[slot] == query)
      return counts[slot];
    slot = (slot + 1u) & 127u;
  }
  return 0;
}

uint32_t pair_list_multiset_count(const uint32_t *values, size_t count,
                                  uint32_t query) {
  uint32_t keys[64] = {0};
  uint32_t counts[64] = {0};
  size_t distinct = 0;
  if (count > 64)
    count = 64;
  for (size_t i = 0; i < count; ++i) {
    size_t j = 0;
    while (j < distinct && keys[j] != values[i])
      ++j;
    if (j == distinct) {
      keys[j] = values[i];
      ++distinct;
    }
    counts[j] += 1u;
  }
  for (size_t j = 0; j < distinct; ++j)
    if (keys[j] == query)
      return counts[j];
  return 0;
}

int main(int argc, char **argv) {
  uint32_t values[64];
  for (size_t i = 0; i < 64; ++i)
    values[i] = (uint32_t)((i * 7u + (size_t)argc * 13u) % 23u);
  uint32_t query = (uint32_t)argc;
  if (argv[0][0])
    query += (uint32_t)(unsigned char)argv[0][0];
  query %= 23u;
  uint32_t total = bucket_multiset_count(values, 64, query) +
                   sorted_multiset_count(values, 64, query) * 3u +
                   hash_multiset_count(values, 64, query) * 5u +
                   pair_list_multiset_count(values, 64, query) * 7u + query;
  return (int)(total & 0x7fu) + (argv[0][0] == 0);
}