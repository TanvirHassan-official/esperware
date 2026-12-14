#include <stddef.h>
#include <stdint.h>

// Same lookup contract over four storage layouts: scan, sorted search, direct index, hashing.

#define TABLE_SIZE 128u
#define HASH_SLOT(key) ((uint32_t)(((key) * 2654435761u) >> 25))

typedef struct {
  uint32_t key;
  uint32_t value;
  uint8_t used;
} Slot;

uint32_t linear_scan_get(const uint32_t *keys, const uint32_t *values,
                         size_t count, uint32_t key, uint32_t fallback) {
  for (size_t i = 0; i < count; ++i) {
    if (keys[i] == key)
      return values[i];
  }
  return fallback;
}

uint32_t sorted_binary_get(const uint32_t *keys, const uint32_t *values,
                           size_t count, uint32_t key, uint32_t fallback) {
  size_t lo = 0;
  size_t hi = count;
  while (lo < hi) {
    size_t mid = lo + (hi - lo) / 2;
    if (keys[mid] < key)
      lo = mid + 1;
    else
      hi = mid;
  }
  if (lo < count && keys[lo] == key)
    return values[lo];
  return fallback;
}

uint32_t direct_index_get(const uint32_t *table, size_t count, uint32_t key,
                          uint32_t fallback) {
  return key < count ? table[key] : fallback;
}

// Caller keeps the table below full so the probe loop always finds a free slot.
void open_addressing_put(Slot *slots, uint32_t key, uint32_t value) {
  uint32_t i = HASH_SLOT(key);
  while (slots[i].used && slots[i].key != key)
    i = (i + 1u) & (TABLE_SIZE - 1u);
  slots[i].key = key;
  slots[i].value = value;
  slots[i].used = 1;
}

uint32_t open_addressing_get(const Slot *slots, uint32_t key,
                             uint32_t fallback) {
  uint32_t i = HASH_SLOT(key);
  while (slots[i].used) {
    if (slots[i].key == key)
      return slots[i].value;
    i = (i + 1u) & (TABLE_SIZE - 1u);
  }
  return fallback;
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  uint32_t keys[64];
  uint32_t values[64];
  uint32_t direct[64];
  Slot slots[TABLE_SIZE];

  for (size_t i = 0; i < TABLE_SIZE; ++i) {
    slots[i].key = 0;
    slots[i].value = 0;
    slots[i].used = 0;
  }
  for (size_t i = 0; i < 64; ++i) {
    keys[i] = (uint32_t)i * 7u + (seed & 3u);
    values[i] = (keys[i] * 31u) ^ seed;
    direct[i] = (uint32_t)i * seed;
    open_addressing_put(slots, keys[i], values[i]);
  }

  uint32_t acc = 0;
  for (size_t q = 0; q < 64; ++q) {
    uint32_t probe = (uint32_t)q * 3u + seed;
    acc += linear_scan_get(keys, values, 64, probe, 1u);
    acc += sorted_binary_get(keys, values, 64, probe, 2u);
    acc += direct_index_get(direct, 64, probe & 127u, 3u);
    acc += open_addressing_get(slots, probe, 4u);
  }
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}