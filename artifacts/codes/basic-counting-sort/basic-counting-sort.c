#include <stddef.h>
#include <stdint.h>

// Histogram-and-prefix-sum lowering vs. direct bucket expansion vs. a comparison sort.
void counting_sort_stable(const uint8_t *in, uint8_t *out, size_t count) {
  size_t counts[256] = {0};
  for (size_t i = 0; i < count; ++i)
    ++counts[in[i]];
  size_t total = 0;
  for (size_t k = 0; k < 256; ++k) {
    size_t c = counts[k];
    counts[k] = total;
    total += c;
  }
  for (size_t i = 0; i < count; ++i)
    out[counts[in[i]]++] = in[i];
}

void counting_sort_expand(const uint8_t *in, uint8_t *out, size_t count) {
  size_t counts[256] = {0};
  for (size_t i = 0; i < count; ++i)
    ++counts[in[i]];
  size_t pos = 0;
  for (size_t k = 0; k < 256; ++k)
    for (size_t j = 0; j < counts[k]; ++j)
      out[pos++] = (uint8_t)k;
}

void counting_sort_reverse_stable(const uint8_t *in, uint8_t *out,
                                  size_t count) {
  size_t counts[256] = {0};
  for (size_t i = 0; i < count; ++i)
    ++counts[in[i]];
  size_t total = 0;
  for (size_t k = 0; k < 256; ++k) {
    total += counts[k];
    counts[k] = total;
  }
  for (size_t i = count; i > 0; --i)
    out[--counts[in[i - 1]]] = in[i - 1];
}

void insertion_sort_bytes(const uint8_t *in, uint8_t *out, size_t count) {
  for (size_t i = 0; i < count; ++i) {
    uint8_t value = in[i];
    size_t j = i;
    while (j > 0 && out[j - 1] > value) {
      out[j] = out[j - 1];
      --j;
    }
    out[j] = value;
  }
}

uint32_t checksum_bytes(const uint8_t *data, size_t count) {
  uint32_t hash = 2166136261u;
  for (size_t i = 0; i < count; ++i)
    hash = (hash ^ data[i]) * 16777619u;
  return hash;
}

int main(int argc, char **argv) {
  uint8_t input[64];
  uint8_t out_stable[64];
  uint8_t out_expand[64];
  uint8_t out_reverse[64];
  uint8_t out_insertion[64];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 64; ++i) {
    seed = seed * 1664525u + 1013904223u;
    input[i] = (uint8_t)(seed >> 24);
  }
  counting_sort_stable(input, out_stable, 64);
  counting_sort_expand(input, out_expand, 64);
  counting_sort_reverse_stable(input, out_reverse, 64);
  insertion_sort_bytes(input, out_insertion, 64);
  uint32_t sum = checksum_bytes(out_stable, 64) ^
                 checksum_bytes(out_expand, 64) +
                     checksum_bytes(out_reverse, 64) +
                 checksum_bytes(out_insertion, 64);
  return (int)(sum & 0x7fu) + (argv[0][0] == 0);
}