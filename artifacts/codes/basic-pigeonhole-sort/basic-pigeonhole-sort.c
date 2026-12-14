#include <stddef.h>
#include <stdint.h>

// Counting-pass lowering contrasts: direct holes, offset holes, and sorted-check scan.
uint32_t pigeonhole_counts_direct(const uint8_t *values, size_t count) {
  uint32_t holes[16] = {0};
  for (size_t i = 0; i < count; ++i)
    holes[values[i] & 15u]++;
  uint32_t checksum = 0;
  for (uint32_t k = 0; k < 16; ++k)
    checksum += holes[k] * (k + 1u);
  return checksum;
}

uint32_t pigeonhole_sort_offset(const uint8_t *values, size_t count,
                                uint8_t *out) {
  uint8_t min = values[0];
  uint8_t max = values[0];
  for (size_t i = 1; i < count; ++i) {
    if (values[i] < min)
      min = values[i];
    if (values[i] > max)
      max = values[i];
  }
  uint32_t holes[32] = {0};
  uint32_t range = (uint32_t)max - (uint32_t)min + 1u;
  if (range > 32u)
    return 0;
  for (size_t i = 0; i < count; ++i)
    holes[(uint32_t)values[i] - (uint32_t)min]++;
  size_t pos = 0;
  for (uint32_t k = 0; k < range; ++k) {
    for (uint32_t n = holes[k]; n > 0; --n)
      out[pos++] = (uint8_t)(min + k);
  }
  return (uint32_t)pos;
}

uint32_t pigeonhole_sort_prefix(const uint8_t *values, size_t count,
                                uint8_t *out) {
  uint32_t starts[16] = {0};
  for (size_t i = 0; i < count; ++i)
    starts[(values[i] & 15u)]++;
  uint32_t running = 0;
  for (size_t k = 0; k < 16; ++k) {
    uint32_t n = starts[k];
    starts[k] = running;
    running += n;
  }
  for (size_t i = 0; i < count; ++i) {
    uint8_t v = (uint8_t)(values[i] & 15u);
    out[starts[v]++] = v;
  }
  return running;
}

uint32_t is_sorted_weighted(const uint8_t *values, size_t count) {
  uint32_t ok = 1;
  uint32_t weighted = 0;
  for (size_t i = 0; i < count; ++i) {
    if (i > 0 && values[i - 1] > values[i])
      ok = 0;
    weighted += (uint32_t)values[i] * (uint32_t)(i + 1u);
  }
  return ok * 1000u + (weighted & 0xffu);
}

int main(int argc, char **argv) {
  uint8_t values[64];
  uint8_t sorted_offset[64];
  uint8_t sorted_prefix[64];
  uint32_t seed = (uint32_t)argc;
  if (argv[0][0])
    seed += (unsigned char)argv[0][0];
  for (size_t i = 0; i < 64; ++i) {
    seed = seed * 1103515245u + 12345u;
    values[i] = (uint8_t)(20u + ((seed >> 16) % 24u));
  }
  uint32_t direct = pigeonhole_counts_direct(values, 64);
  uint32_t offset_n = pigeonhole_sort_offset(values, 64, sorted_offset);
  uint32_t prefix_n = pigeonhole_sort_prefix(values, 64, sorted_prefix);
  uint32_t check_offset = is_sorted_weighted(sorted_offset, offset_n);
  uint32_t check_prefix = is_sorted_weighted(sorted_prefix, prefix_n);
  return (int)((direct + offset_n + prefix_n + check_offset + check_prefix) &
               0x7fu) +
         (argv[0][0] == 0);
}