#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { BITSET_WORDS = 4, BITSET_BITS = 256 };

struct bitset {
  uint64_t words[BITSET_WORDS];
};

// Bit indices are below BITSET_BITS; ranges are half-open with first <= last.
void bitset_set(struct bitset *set, size_t index) {
  size_t word = index / 64;
  uint64_t mask = UINT64_C(1) << (index % 64);
  set->words[word] |= mask;
}

void bitset_clear(struct bitset *set, size_t index) {
  size_t word = index / 64;
  uint64_t mask = UINT64_C(1) << (index % 64);
  set->words[word] &= ~mask;
}

void bitset_toggle(struct bitset *set, size_t index) {
  size_t word = index / 64;
  uint64_t mask = UINT64_C(1) << (index % 64);
  set->words[word] ^= mask;
}

bool bitset_test(const struct bitset *set, size_t index) {
  uint64_t word = set->words[index / 64];
  return ((word >> (index % 64)) & 1u) != 0;
}

void bitset_assign_branch(struct bitset *set, size_t index, bool value) {
  uint64_t mask = UINT64_C(1) << (index % 64);
  if (value)
    set->words[index / 64] |= mask;
  else
    set->words[index / 64] &= ~mask;
}

void bitset_assign_branchless(struct bitset *set, size_t index, bool value) {
  uint64_t mask = UINT64_C(1) << (index % 64);
  uint64_t fill = UINT64_C(0) - (uint64_t)value;
  uint64_t *word = &set->words[index / 64];
  *word = (*word & ~mask) | (fill & mask);
}

void bitset_set_range_per_bit(struct bitset *set, size_t first, size_t last) {
  for (size_t i = first; i < last; ++i)
    set->words[i / 64] |= UINT64_C(1) << (i % 64);
}

void bitset_set_range_per_word(struct bitset *set, size_t first, size_t last) {
  for (size_t w = 0; w < BITSET_WORDS; ++w) {
    size_t low = w * 64;
    size_t high = low + 64;
    size_t begin = first > low ? first : low;
    size_t end = last < high ? last : high;
    if (begin < end) {
      uint64_t mask = ~UINT64_C(0) >> (64 - (end - begin));
      set->words[w] |= mask << (begin - low);
    }
  }
}

void bitset_union_words(struct bitset *target, const struct bitset *source) {
  for (size_t w = 0; w < BITSET_WORDS; ++w)
    target->words[w] |= source->words[w];
}

bool bitset_is_subset_early_exit(const struct bitset *subset,
                                 const struct bitset *superset) {
  for (size_t w = 0; w < BITSET_WORDS; ++w) {
    if ((subset->words[w] & ~superset->words[w]) != 0)
      return false;
  }
  return true;
}

uint32_t bitset_count_bit_scan(const struct bitset *set) {
  uint32_t count = 0;
  for (size_t w = 0; w < BITSET_WORDS; ++w) {
    for (uint32_t bit = 0; bit < 64; ++bit)
      count += (uint32_t)((set->words[w] >> bit) & 1u);
  }
  return count;
}

uint32_t bitset_count_clear_lowest(const struct bitset *set) {
  uint32_t count = 0;
  for (size_t w = 0; w < BITSET_WORDS; ++w) {
    for (uint64_t bits = set->words[w]; bits != 0; bits &= bits - 1)
      ++count;
  }
  return count;
}

uint32_t bitset_count_parallel(const struct bitset *set) {
  uint32_t count = 0;
  for (size_t w = 0; w < BITSET_WORDS; ++w) {
    uint64_t x = set->words[w];
    x -= (x >> 1) & UINT64_C(0x5555555555555555);
    x = (x & UINT64_C(0x3333333333333333)) +
        ((x >> 2) & UINT64_C(0x3333333333333333));
    x = (x + (x >> 4)) & UINT64_C(0x0f0f0f0f0f0f0f0f);
    count += (uint32_t)((x * UINT64_C(0x0101010101010101)) >> 56);
  }
  return count;
}

size_t bitset_find_first(const struct bitset *set) {
  for (size_t w = 0; w < BITSET_WORDS; ++w) {
    uint64_t bits = set->words[w];
    if (bits != 0) {
      size_t bit = 0;
      while (((bits >> bit) & 1u) == 0)
        ++bit;
      return w * 64 + bit;
    }
  }
  return BITSET_BITS;
}

bool constant_mask_contains_prime(uint32_t value) {
  const uint32_t primes_below_32 = UINT32_C(0xA08A28AC);
  return value < 32 && ((primes_below_32 >> value) & 1u) != 0;
}

int main(int argc, char **argv) {
  size_t seed = (size_t)argc + (unsigned char)argv[0][0];
  struct bitset left = {{0}};
  struct bitset right = {{0}};
  for (size_t i = 0; i < 64; ++i) {
    bitset_set(&left, (i * 7 + seed) % BITSET_BITS);
    bitset_set(&right, (i * 13 + seed) % BITSET_BITS);
  }

  bitset_clear(&left, seed % BITSET_BITS);
  bitset_toggle(&right, (seed * 3) % BITSET_BITS);
  bitset_assign_branch(&left, (seed * 5) % BITSET_BITS, (seed & 1u) != 0);
  bitset_assign_branchless(&right, (seed * 11) % BITSET_BITS, (seed & 2u) != 0);
  bitset_set_range_per_bit(&left, seed % 64, 100 + seed % 128);
  bitset_set_range_per_word(&right, seed % 96, 128 + seed % 96);

  uint32_t result = (uint32_t)bitset_is_subset_early_exit(&left, &right);
  bitset_union_words(&left, &right);
  result += (uint32_t)bitset_test(&left, (seed * 17) % BITSET_BITS);
  result += bitset_count_bit_scan(&left);
  result += bitset_count_clear_lowest(&right);
  result += bitset_count_parallel(&left);
  result += (uint32_t)bitset_find_first(&right);
  result += (uint32_t)constant_mask_contains_prime((uint32_t)(seed % 40));

  return (int)(result & 0x7fu) + (argv[0][0] == 0);
}