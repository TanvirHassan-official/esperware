#include <stddef.h>
#include <stdint.h>

// Variants contrast inclusive vs exclusive, pointer walk, unrolling,
// Hillis-Steele and Blelloch scans, Fenwick tree, difference inverse, XOR.
uint64_t prefix_inclusive_index(const uint32_t *values, size_t count) {
  uint64_t out[64];
  uint64_t acc = 0u;
  for (size_t i = 0; i < count; ++i) {
    acc += values[i];
    out[i] = acc;
  }
  uint64_t mix = 0u;
  for (size_t i = 0; i < count; ++i)
    mix ^= out[i] + (uint64_t)i;
  return mix;
}

uint64_t prefix_exclusive_index(const uint32_t *values, size_t count) {
  uint64_t out[65];
  out[0] = 0u;
  for (size_t i = 0; i < count; ++i)
    out[i + 1u] = out[i] + values[i];
  return out[count] ^ out[count / 2u];
}

uint64_t prefix_inplace_pointer(const uint32_t *values, size_t count) {
  uint64_t buf[64];
  for (size_t i = 0; i < count; ++i)
    buf[i] = values[i];
  if (count > 1u) {
    uint64_t *p = buf + 1u;
    uint64_t *end = buf + count;
    while (p != end) {
      *p += *(p - 1u);
      ++p;
    }
  }
  uint64_t sum = 0u;
  for (size_t i = 0; i < count; ++i)
    sum += buf[i];
  return sum;
}

uint64_t prefix_unroll4(const uint32_t *values, size_t count) {
  uint64_t out[64];
  uint64_t acc = 0u;
  size_t i = 0;
  for (; i + 3u < count; i += 4u) {
    uint64_t a = acc + values[i];
    uint64_t b = a + values[i + 1u];
    uint64_t c = b + values[i + 2u];
    uint64_t d = c + values[i + 3u];
    out[i] = a;
    out[i + 1u] = b;
    out[i + 2u] = c;
    out[i + 3u] = d;
    acc = d;
  }
  for (; i < count; ++i) {
    acc += values[i];
    out[i] = acc;
  }
  uint64_t mix = 0u;
  for (size_t k = 0; k < count; ++k)
    mix = mix * 31u + out[k];
  return mix;
}

uint64_t prefix_suffix_reverse(const uint32_t *values, size_t count) {
  uint64_t suf[64];
  uint64_t acc = 0u;
  for (size_t i = count; i > 0u; --i) {
    acc += values[i - 1u];
    suf[i - 1u] = acc;
  }
  uint64_t mix = 0u;
  for (size_t i = 0; i < count; ++i)
    mix ^= suf[i] << (i & 7u);
  return mix;
}

uint64_t prefix_hillis_steele_scan(const uint32_t *values, size_t count) {
  uint64_t buf_a[64];
  uint64_t buf_b[64];
  uint64_t *src = buf_a;
  uint64_t *dst = buf_b;
  for (size_t i = 0; i < count; ++i)
    src[i] = values[i];
  for (size_t step = 1u; step < count; step <<= 1u) {
    for (size_t i = 0; i < count; ++i) {
      if (i >= step)
        dst[i] = src[i] + src[i - step];
      else
        dst[i] = src[i];
    }
    uint64_t *tmp = src;
    src = dst;
    dst = tmp;
  }
  uint64_t mix = 0u;
  for (size_t i = 0; i < count; ++i)
    mix += src[i];
  return mix;
}

uint64_t prefix_blelloch_upsweep_downsweep(const uint32_t *values,
                                           size_t count) {
  uint64_t buf[64];
  size_t n = 1u;
  while (n < count && n < 64u)
    n <<= 1u;
  for (size_t i = 0; i < n; ++i)
    buf[i] = i < count ? values[i] : 0u;
  for (size_t stride = 1u; stride < n; stride <<= 1u) {
    size_t step = stride << 1u;
    for (size_t i = step - 1u; i < n; i += step)
      buf[i] += buf[i - stride];
  }
  uint64_t total = buf[n - 1u];
  buf[n - 1u] = 0u;
  for (size_t stride = n >> 1u; stride > 0u; stride >>= 1u) {
    size_t step = stride << 1u;
    for (size_t i = step - 1u; i < n; i += step) {
      uint64_t left = buf[i - stride];
      buf[i - stride] = buf[i];
      buf[i] += left;
    }
  }
  uint64_t mix = total;
  for (size_t i = 0; i < count; ++i)
    mix ^= buf[i] * 17u + (uint64_t)i;
  return mix;
}

uint64_t prefix_fenwick_build_query(const uint32_t *values, size_t count) {
  uint64_t bit[65];
  for (size_t i = 0; i <= count; ++i)
    bit[i] = 0u;
  for (size_t i = 0; i < count; ++i) {
    for (size_t idx = i + 1u; idx <= count; idx += idx & (0u - idx))
      bit[idx] += values[i];
  }
  uint64_t total = 0u;
  for (size_t q = 1u; q <= count; q += 3u) {
    uint64_t sum = 0u;
    for (size_t idx = q; idx > 0u; idx -= idx & (0u - idx))
      sum += bit[idx];
    total += sum;
  }
  return total;
}

uint64_t prefix_difference_roundtrip(const uint32_t *values, size_t count) {
  uint64_t diff[64];
  if (count == 0u)
    return 0u;
  diff[0] = values[0];
  for (size_t i = 1u; i < count; ++i)
    diff[i] = (uint64_t)values[i] - (uint64_t)values[i - 1u];
  uint64_t acc = 0u;
  uint64_t mix = 0u;
  for (size_t i = 0; i < count; ++i) {
    acc += diff[i];
    mix ^= acc + (uint64_t)(i * 7u);
  }
  return mix;
}

uint64_t prefix_range_queries_sum(const uint32_t *values, size_t count) {
  uint64_t pref[65];
  pref[0] = 0u;
  for (size_t i = 0; i < count; ++i)
    pref[i + 1u] = pref[i] + values[i];
  uint64_t total = 0u;
  for (size_t i = 0; i + 5u <= count; i += 2u) {
    size_t len = 1u + ((values[i] + i) % (count - i));
    total += pref[i + len] - pref[i];
  }
  return total;
}

uint64_t prefix_xor_scan(const uint32_t *values, size_t count) {
  uint32_t px[64];
  uint32_t acc = 0u;
  for (size_t i = 0; i < count; ++i) {
    acc ^= values[i];
    px[i] = acc;
  }
  uint64_t mix = 0u;
  for (size_t i = 0; i + 4u < count; ++i)
    mix += px[i + 4u] ^ px[i];
  return mix;
}

uint64_t prefix_segmented_reset(const uint32_t *values, size_t count) {
  uint64_t out[64];
  uint64_t acc = 0u;
  for (size_t i = 0; i < count; ++i) {
    uint32_t head = (values[i] & 7u) == 0u ? 1u : 0u;
    acc = head ? (uint64_t)values[i] : (acc + values[i]);
    out[i] = acc;
  }
  uint64_t mix = 0u;
  for (size_t i = 0; i < count; ++i)
    mix = (mix << 1u) ^ out[i];
  return mix;
}

int main(int argc, char **argv) {
  uint32_t values[64];
  uint32_t seed = (uint32_t)argc * 29u + (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 64u; ++i) {
    seed = seed * 1103515245u + 12345u;
    values[i] = (seed >> 16u) & 255u;
  }
  uint64_t acc = 0u;
  acc += prefix_inclusive_index(values, 64u);
  acc += prefix_exclusive_index(values, 64u);
  acc += prefix_inplace_pointer(values, 64u);
  acc += prefix_unroll4(values, 64u);
  acc += prefix_suffix_reverse(values, 64u);
  acc += prefix_hillis_steele_scan(values, 64u);
  acc += prefix_blelloch_upsweep_downsweep(values, 64u);
  acc += prefix_fenwick_build_query(values, 64u);
  acc += prefix_difference_roundtrip(values, 64u);
  acc += prefix_range_queries_sum(values, 64u);
  acc += prefix_xor_scan(values, 64u);
  acc += prefix_segmented_reset(values, 64u);
  return (int)((acc + (uint64_t)(argv[0][0] == 0)) & 0x7fu);
}
