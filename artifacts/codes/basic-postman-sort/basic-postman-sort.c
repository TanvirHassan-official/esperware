#include <stddef.h>
#include <stdint.h>

// MSD bucket distribution (out-of-place, in-place, binary) vs LSD passes.
void postman_sort_msd_bytes(uint32_t *values, uint32_t *scratch, size_t count,
                            unsigned shift) {
  if (count < 2)
    return;
  size_t start[257] = {0};
  size_t next[256];
  for (size_t i = 0; i < count; ++i)
    ++start[((values[i] >> shift) & 0xffu) + 1];
  for (size_t b = 0; b < 256; ++b) {
    start[b + 1] += start[b];
    next[b] = start[b];
  }
  for (size_t i = 0; i < count; ++i)
    scratch[next[(values[i] >> shift) & 0xffu]++] = values[i];
  for (size_t i = 0; i < count; ++i)
    values[i] = scratch[i];
  if (shift == 0)
    return;
  for (size_t b = 0; b < 256; ++b)
    postman_sort_msd_bytes(values + start[b], scratch + start[b],
                           start[b + 1] - start[b], shift - 8);
}

void american_flag_sort_bytes(uint32_t *values, size_t count, unsigned shift) {
  if (count < 2)
    return;
  size_t start[257] = {0};
  size_t next[256];
  for (size_t i = 0; i < count; ++i)
    ++start[((values[i] >> shift) & 0xffu) + 1];
  for (size_t b = 0; b < 256; ++b) {
    start[b + 1] += start[b];
    next[b] = start[b];
  }
  for (size_t b = 0; b < 256; ++b) {
    while (next[b] < start[b + 1]) {
      uint32_t item = values[next[b]];
      size_t dest = (item >> shift) & 0xffu;
      if (dest == b) {
        ++next[b];
      } else {
        values[next[b]] = values[next[dest]];
        values[next[dest]] = item;
        ++next[dest];
      }
    }
  }
  if (shift == 0)
    return;
  for (size_t b = 0; b < 256; ++b)
    american_flag_sort_bytes(values + start[b], start[b + 1] - start[b],
                             shift - 8);
}

void radix_exchange_sort_bits(uint32_t *values, size_t count, unsigned bit) {
  if (count < 2)
    return;
  uint32_t mask = UINT32_C(1) << bit;
  size_t lo = 0;
  size_t hi = count;
  while (lo < hi) {
    if ((values[lo] & mask) == 0) {
      ++lo;
    } else {
      --hi;
      uint32_t tmp = values[lo];
      values[lo] = values[hi];
      values[hi] = tmp;
    }
  }
  if (bit == 0)
    return;
  radix_exchange_sort_bits(values, lo, bit - 1);
  radix_exchange_sort_bits(values + lo, count - lo, bit - 1);
}

void lsd_radix_sort_bytes(uint32_t *values, uint32_t *scratch, size_t count) {
  uint32_t *src = values;
  uint32_t *dst = scratch;
  for (unsigned shift = 0; shift < 32; shift += 8) {
    size_t offset[256] = {0};
    for (size_t i = 0; i < count; ++i)
      ++offset[(src[i] >> shift) & 0xffu];
    size_t running = 0;
    for (size_t b = 0; b < 256; ++b) {
      size_t bucket_size = offset[b];
      offset[b] = running;
      running += bucket_size;
    }
    for (size_t i = 0; i < count; ++i)
      dst[offset[(src[i] >> shift) & 0xffu]++] = src[i];
    uint32_t *swap = src;
    src = dst;
    dst = swap;
  }
}

int main(int argc, char **argv) {
  uint32_t a[64];
  uint32_t b[64];
  uint32_t c[64];
  uint32_t d[64];
  uint32_t scratch[64];
  uint32_t state = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 64; ++i) {
    state = state * 1664525u + 1013904223u;
    a[i] = state;
    b[i] = state;
    c[i] = state;
    d[i] = state;
  }
  postman_sort_msd_bytes(a, scratch, 64, 24);
  american_flag_sort_bytes(b, 64, 24);
  radix_exchange_sort_bits(c, 64, 31);
  lsd_radix_sort_bytes(d, scratch, 64);
  uint32_t sum = 0;
  for (size_t i = 0; i < 64; ++i) {
    sum = sum * 31u + a[i];
    sum = sum * 31u + b[i];
    sum = sum * 31u + c[i];
    sum = sum * 31u + d[i];
  }
  for (size_t i = 0; i + 1 < 64; ++i)
    sum += (a[i] > a[i + 1]) + (b[i] > b[i + 1]) + (c[i] > c[i + 1]) +
           (d[i] > d[i + 1]);
  return (int)(sum & 0x7fu) + (argv[0][0] == 0);
}