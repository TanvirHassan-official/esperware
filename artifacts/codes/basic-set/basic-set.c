#include <stddef.h>
#include <stdint.h>

enum { KEY_COUNT = 32, TABLE_SIZE = 128, PROBE_COUNT = 64 };

#define EMPTY_SLOT 0xffffffffu

// One membership query, four set layouts. All keys and probes are below 256.
uint32_t bitset_hits(const uint64_t *bits, const uint32_t *probes, size_t n) {
  uint32_t hits = 0;
  for (size_t i = 0; i < n; ++i) {
    uint32_t key = probes[i];
    hits += (uint32_t)((bits[key >> 6] >> (key & 63u)) & 1u);
  }
  return hits;
}

uint32_t sorted_hits(const uint32_t *sorted, size_t count,
                     const uint32_t *probes, size_t n) {
  uint32_t hits = 0;
  for (size_t i = 0; i < n; ++i) {
    size_t lo = 0;
    size_t hi = count;
    while (lo < hi) {
      size_t mid = lo + (hi - lo) / 2;
      if (sorted[mid] < probes[i])
        lo = mid + 1;
      else
        hi = mid;
    }
    hits += (uint32_t)(lo < count && sorted[lo] == probes[i]);
  }
  return hits;
}

uint32_t linear_hits(const uint32_t *items, size_t count,
                     const uint32_t *probes, size_t n) {
  uint32_t hits = 0;
  for (size_t i = 0; i < n; ++i) {
    for (size_t j = 0; j < count; ++j) {
      if (items[j] == probes[i]) {
        ++hits;
        break;
      }
    }
  }
  return hits;
}

// The table always keeps at least one empty slot, so probing terminates.
void hash_insert(uint32_t *table, uint32_t key) {
  uint32_t slot = (key * 2654435761u) >> 25;
  while (table[slot] != EMPTY_SLOT && table[slot] != key)
    slot = (slot + 1u) & (TABLE_SIZE - 1u);
  table[slot] = key;
}

uint32_t hash_hits(const uint32_t *table, const uint32_t *probes, size_t n) {
  uint32_t hits = 0;
  for (size_t i = 0; i < n; ++i) {
    uint32_t slot = (probes[i] * 2654435761u) >> 25;
    while (table[slot] != EMPTY_SLOT) {
      if (table[slot] == probes[i]) {
        ++hits;
        break;
      }
      slot = (slot + 1u) & (TABLE_SIZE - 1u);
    }
  }
  return hits;
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  uint32_t base = (uint32_t)argc & 3u;

  uint32_t keys[KEY_COUNT];
  uint64_t bits[4] = {0u, 0u, 0u, 0u};
  uint32_t table[TABLE_SIZE];
  uint32_t probes[PROBE_COUNT];

  for (size_t i = 0; i < TABLE_SIZE; ++i)
    table[i] = EMPTY_SLOT;
  for (size_t i = 0; i < KEY_COUNT; ++i) {
    keys[i] = (uint32_t)i * 7u + 3u + base;
    bits[keys[i] >> 6] |= (uint64_t)1 << (keys[i] & 63u);
    hash_insert(table, keys[i]);
  }
  for (size_t i = 0; i < PROBE_COUNT; ++i)
    probes[i] = ((uint32_t)i * 5u + seed) & 255u;

  uint32_t total = bitset_hits(bits, probes, PROBE_COUNT) +
                   sorted_hits(keys, KEY_COUNT, probes, PROBE_COUNT) * 3u +
                   linear_hits(keys, KEY_COUNT, probes, PROBE_COUNT) * 5u +
                   hash_hits(table, probes, PROBE_COUNT) * 7u;
  return (int)(total & 0x7fu) + (argv[0][0] == 0);
}