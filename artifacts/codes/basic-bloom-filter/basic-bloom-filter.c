#include <stddef.h>
#include <stdint.h>

#define WORD_COUNT 8u
#define BIT_COUNT 512u
#define PRIME_BIT_COUNT 509u
#define PROBE_COUNT 4u

typedef struct {
  uint64_t words[WORD_COUNT];
} BitFilter;

typedef struct {
  uint8_t bytes[BIT_COUNT];
} ByteFilter;

typedef struct {
  uint8_t counters[BIT_COUNT];
} CountingFilter;

// Variants contrast bit addressing, index reduction, probe control flow, and cell width.
uint32_t hash_mix32(uint32_t key) {
  key ^= key >> 16;
  key *= 0x7feb352du;
  key ^= key >> 15;
  key *= 0x846ca68bu;
  return key ^ (key >> 16);
}

void insert_masked_index(BitFilter *filter, uint32_t key) {
  uint32_t hash = hash_mix32(key);
  uint32_t step = (hash >> 16) | 1u;
  for (uint32_t i = 0; i < PROBE_COUNT; ++i) {
    uint32_t bit = (hash + i * step) & (BIT_COUNT - 1u);
    filter->words[bit >> 6] |= UINT64_C(1) << (bit & 63u);
  }
}

uint32_t query_early_exit(const BitFilter *filter, uint32_t key) {
  uint32_t hash = hash_mix32(key);
  uint32_t step = (hash >> 16) | 1u;
  for (uint32_t i = 0; i < PROBE_COUNT; ++i) {
    uint32_t bit = (hash + i * step) & (BIT_COUNT - 1u);
    if ((filter->words[bit >> 6] & (UINT64_C(1) << (bit & 63u))) == 0)
      return 0;
  }
  return 1;
}

uint32_t query_branchless(const BitFilter *filter, uint32_t key) {
  uint32_t hash = hash_mix32(key);
  uint32_t step = (hash >> 16) | 1u;
  uint64_t found = 1;
  for (uint32_t i = 0; i < PROBE_COUNT; ++i) {
    uint32_t bit = (hash + i * step) & (BIT_COUNT - 1u);
    found &= filter->words[bit >> 6] >> (bit & 63u);
  }
  return (uint32_t)found;
}

void insert_modulo_prime(BitFilter *filter, uint32_t key) {
  uint32_t hash = hash_mix32(key);
  uint32_t step = (hash >> 16) | 1u;
  for (uint32_t i = 0; i < PROBE_COUNT; ++i) {
    uint32_t bit = (hash + i * step) % PRIME_BIT_COUNT;
    filter->words[bit >> 6] |= UINT64_C(1) << (bit & 63u);
  }
}

uint32_t query_modulo_prime(const BitFilter *filter, uint32_t key) {
  uint32_t hash = hash_mix32(key);
  uint32_t step = (hash >> 16) | 1u;
  for (uint32_t i = 0; i < PROBE_COUNT; ++i) {
    uint32_t bit = (hash + i * step) % PRIME_BIT_COUNT;
    if (((filter->words[bit >> 6] >> (bit & 63u)) & 1u) == 0)
      return 0;
  }
  return 1;
}

uint64_t make_block_mask(uint32_t hash) {
  return (UINT64_C(1) << ((hash >> 3) & 63u)) |
         (UINT64_C(1) << ((hash >> 9) & 63u)) |
         (UINT64_C(1) << ((hash >> 15) & 63u)) |
         (UINT64_C(1) << ((hash >> 21) & 63u));
}

void insert_single_word(BitFilter *filter, uint32_t key) {
  uint32_t hash = hash_mix32(key);
  filter->words[hash & (WORD_COUNT - 1u)] |= make_block_mask(hash);
}

uint32_t query_single_word(const BitFilter *filter, uint32_t key) {
  uint32_t hash = hash_mix32(key);
  uint64_t mask = make_block_mask(hash);
  return (filter->words[hash & (WORD_COUNT - 1u)] & mask) == mask;
}

void insert_byte_cells(ByteFilter *filter, uint32_t key) {
  uint32_t hash = hash_mix32(key);
  uint32_t step = (hash >> 16) | 1u;
  for (uint32_t i = 0; i < PROBE_COUNT; ++i)
    filter->bytes[(hash + i * step) & (BIT_COUNT - 1u)] = 1;
}

uint32_t query_byte_cells(const ByteFilter *filter, uint32_t key) {
  uint32_t hash = hash_mix32(key);
  uint32_t step = (hash >> 16) | 1u;
  uint32_t found = 1;
  for (uint32_t i = 0; i < PROBE_COUNT; ++i)
    found &= filter->bytes[(hash + i * step) & (BIT_COUNT - 1u)];
  return found;
}

void insert_saturating_counters(CountingFilter *filter, uint32_t key) {
  uint32_t hash = hash_mix32(key);
  uint32_t step = (hash >> 16) | 1u;
  for (uint32_t i = 0; i < PROBE_COUNT; ++i) {
    uint32_t index = (hash + i * step) & (BIT_COUNT - 1u);
    if (filter->counters[index] != UINT8_MAX)
      filter->counters[index] = (uint8_t)(filter->counters[index] + 1u);
  }
}

uint32_t query_counters(const CountingFilter *filter, uint32_t key) {
  uint32_t hash = hash_mix32(key);
  uint32_t step = (hash >> 16) | 1u;
  for (uint32_t i = 0; i < PROBE_COUNT; ++i) {
    if (filter->counters[(hash + i * step) & (BIT_COUNT - 1u)] == 0)
      return 0;
  }
  return 1;
}

// Only previously inserted keys may be removed, or false negatives can appear.
void remove_saturating_counters(CountingFilter *filter, uint32_t key) {
  uint32_t hash = hash_mix32(key);
  uint32_t step = (hash >> 16) | 1u;
  for (uint32_t i = 0; i < PROBE_COUNT; ++i) {
    uint32_t index = (hash + i * step) & (BIT_COUNT - 1u);
    if (filter->counters[index] != 0 && filter->counters[index] != UINT8_MAX)
      filter->counters[index] = (uint8_t)(filter->counters[index] - 1u);
  }
}

void union_word_loop(BitFilter *target, const BitFilter *source) {
  for (size_t i = 0; i < WORD_COUNT; ++i)
    target->words[i] |= source->words[i];
}

uint32_t count_set_bits(const BitFilter *filter) {
  uint32_t total = 0;
  for (size_t i = 0; i < WORD_COUNT; ++i) {
    for (uint64_t word = filter->words[i]; word != 0; word &= word - 1u)
      ++total;
  }
  return total;
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];
  uint32_t keys[64];
  for (uint32_t i = 0; i < 64u; ++i)
    keys[i] = seed + i * 2654435761u;

  BitFilter masked = {{0}};
  BitFilter other = {{0}};
  BitFilter prime = {{0}};
  BitFilter blocked = {{0}};
  ByteFilter bytes = {{0}};
  CountingFilter counting = {{0}};

  for (size_t i = 0; i < 32; ++i) {
    insert_masked_index(&masked, keys[i]);
    insert_masked_index(&other, keys[i + 16]);
    insert_modulo_prime(&prime, keys[i]);
    insert_single_word(&blocked, keys[i]);
    insert_byte_cells(&bytes, keys[i]);
    insert_saturating_counters(&counting, keys[i]);
  }
  for (size_t i = 0; i < 8; ++i)
    remove_saturating_counters(&counting, keys[i]);
  union_word_loop(&masked, &other);

  uint32_t result = count_set_bits(&masked);
  for (size_t i = 0; i < 64; ++i) {
    result += query_early_exit(&masked, keys[i]);
    result += 3u * query_branchless(&other, keys[i]);
    result += 5u * query_modulo_prime(&prime, keys[i]);
    result += 7u * query_single_word(&blocked, keys[i]);
    result += 11u * query_byte_cells(&bytes, keys[i]);
    result += 13u * query_counters(&counting, keys[i]);
  }
  return (int)(result & 0x7fu) + (argv[0][0] == 0);
}