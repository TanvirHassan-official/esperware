#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Data-dependent early exit contrasts with fixed-phase compare-exchange networks.
size_t odd_even_sort_early_exit(int32_t *values, size_t count) {
  size_t rounds = 0;
  bool swapped;
  do {
    swapped = false;
    for (size_t start = 0; start < 2; ++start) {
      for (size_t i = start; i + 1 < count; i += 2) {
        if (values[i] > values[i + 1]) {
          int32_t held = values[i];
          values[i] = values[i + 1];
          values[i + 1] = held;
          swapped = true;
        }
      }
    }
    ++rounds;
  } while (swapped);
  return rounds;
}

uint32_t odd_even_sort_branchless(uint32_t *values, size_t count) {
  for (size_t phase = 0; phase < count; ++phase) {
    for (size_t i = phase & 1u; i + 1 < count; i += 2) {
      uint32_t left = values[i];
      uint32_t right = values[i + 1];
      values[i] = left < right ? left : right;
      values[i + 1] = left < right ? right : left;
    }
  }
  return count > 0 ? values[count / 2] : 0u;
}

uint32_t odd_even_network_fixed8(const uint32_t *input) {
  uint32_t values[8];
  for (size_t i = 0; i < 8; ++i)
    values[i] = input[i];
  for (size_t phase = 0; phase < 8; ++phase) {
    for (size_t i = phase & 1u; i + 1 < 8; i += 2) {
      uint32_t left = values[i];
      uint32_t right = values[i + 1];
      values[i] = left < right ? left : right;
      values[i + 1] = left < right ? right : left;
    }
  }
  uint32_t hash = 0;
  for (size_t i = 0; i < 8; ++i)
    hash = hash * 31u + values[i];
  return hash;
}

int main(int argc, char **argv) {
  int32_t signed_values[64];
  uint32_t unsigned_values[64];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 64; ++i) {
    uint32_t mixed = ((uint32_t)i * 37u + seed) % 101u;
    signed_values[i] = (int32_t)mixed - 50;
    unsigned_values[i] = mixed;
  }
  uint32_t network = odd_even_network_fixed8(unsigned_values);
  size_t rounds = odd_even_sort_early_exit(signed_values, 64);
  uint32_t median = odd_even_sort_branchless(unsigned_values, 64);
  size_t probe = (size_t)argc % 64u;
  uint32_t result = network + (uint32_t)rounds + median +
                    (uint32_t)signed_values[probe] + unsigned_values[probe];
  return (int)(result & 0x7fu) + (argv[0][0] == 0);
}