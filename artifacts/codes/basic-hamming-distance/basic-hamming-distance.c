#include <stddef.h>
#include <stdint.h>

// Variants contrast branch vs branchless byte loops, unrolling, bit popcount, and alignment search.
size_t hamming_bytes_branch(const uint8_t *a, const uint8_t *b, size_t len) {
  size_t dist = 0;
  for (size_t i = 0; i < len; ++i) {
    if (a[i] != b[i])
      ++dist;
  }
  return dist;
}

size_t hamming_bytes_branchless(const uint8_t *a, const uint8_t *b,
                                size_t len) {
  size_t dist = 0;
  for (size_t i = 0; i < len; ++i)
    dist += (size_t)(a[i] != b[i]);
  return dist;
}

size_t hamming_bytes_pointer(const uint8_t *a, const uint8_t *b, size_t len) {
  size_t dist = 0;
  const uint8_t *end = a + len;
  while (a != end) {
    dist += (size_t)(*a != *b);
    ++a;
    ++b;
  }
  return dist;
}

size_t hamming_bytes_unrolled4(const uint8_t *a, const uint8_t *b, size_t len) {
  size_t dist = 0;
  size_t i = 0;
  for (; i + 4 <= len; i += 4) {
    dist += (size_t)(a[i] != b[i]);
    dist += (size_t)(a[i + 1] != b[i + 1]);
    dist += (size_t)(a[i + 2] != b[i + 2]);
    dist += (size_t)(a[i + 3] != b[i + 3]);
  }
  for (; i < len; ++i)
    dist += (size_t)(a[i] != b[i]);
  return dist;
}

size_t hamming_bytes_early_exit(const uint8_t *a, const uint8_t *b,
                                size_t len, size_t max_d) {
  size_t dist = 0;
  for (size_t i = 0; i < len; ++i) {
    if (a[i] != b[i]) {
      ++dist;
      if (dist > max_d)
        return max_d + 1;
    }
  }
  return dist;
}

uint32_t hamming_bytes_weighted(const uint8_t *a, const uint8_t *b,
                                const uint8_t *weights, size_t len) {
  uint32_t total = 0;
  for (size_t i = 0; i < len; ++i) {
    if (a[i] != b[i])
      total += weights[i];
  }
  return total;
}

size_t hamming_bytes_case_folded(const uint8_t *a, const uint8_t *b,
                                 size_t len) {
  size_t dist = 0;
  for (size_t i = 0; i < len; ++i) {
    uint8_t ca = a[i];
    uint8_t cb = b[i];
    if (ca >= 'A' && ca <= 'Z') ca = (uint8_t)(ca + ('a' - 'A'));
    if (cb >= 'A' && cb <= 'Z') cb = (uint8_t)(cb + ('a' - 'A'));
    dist += (size_t)(ca != cb);
  }
  return dist;
}

size_t hamming_bits_kernighan(const uint8_t *a, const uint8_t *b, size_t len) {
  size_t dist = 0;
  for (size_t i = 0; i < len; ++i) {
    uint8_t x = (uint8_t)(a[i] ^ b[i]);
    while (x != 0) {
      x = (uint8_t)(x & (uint8_t)(x - 1u));
      ++dist;
    }
  }
  return dist;
}

size_t hamming_bits_swar(const uint8_t *a, const uint8_t *b, size_t len) {
  size_t dist = 0;
  for (size_t i = 0; i < len; ++i) {
    uint32_t x = (uint32_t)(a[i] ^ b[i]);
    x = x - ((x >> 1) & 0x55u);
    x = (x & 0x33u) + ((x >> 2) & 0x33u);
    x = (x + (x >> 4)) & 0x0fu;
    dist += x;
  }
  return dist;
}

size_t hamming_bits_nibble_lut(const uint8_t *a, const uint8_t *b, size_t len) {
  static const uint8_t lut[16] = {
      0, 1, 1, 2, 1, 2, 2, 3, 1, 2, 2, 3, 2, 3, 3, 4};
  size_t dist = 0;
  for (size_t i = 0; i < len; ++i) {
    uint8_t x = (uint8_t)(a[i] ^ b[i]);
    dist += lut[x & 0x0fu] + lut[x >> 4];
  }
  return dist;
}

size_t hamming_min_shift(const uint8_t *text, size_t n,
                         const uint8_t *pat, size_t m) {
  if (m > n)
    return m;
  size_t best = m;
  for (size_t s = 0; s <= n - m; ++s) {
    size_t d = 0;
    for (size_t i = 0; i < m; ++i)
      d += (size_t)(text[s + i] != pat[i]);
    if (d < best)
      best = d;
  }
  return best;
}

uint32_t hamming_similarity_permille(const uint8_t *a, const uint8_t *b,
                                     size_t len) {
  if (len == 0)
    return 1000u;
  size_t d = hamming_bytes_branchless(a, b, len);
  return (uint32_t)(((len - d) * 1000u) / len);
}

int main(int argc, char **argv) {
  uint8_t a[64];
  uint8_t b[64];
  uint8_t weights[64];
  unsigned seed = (unsigned)argc + (unsigned)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 64; ++i) {
    a[i] = (uint8_t)('a' + ((i * 5u + seed) & 15u));
    b[i] = (uint8_t)('a' + ((i * 3u + seed) & 15u));
    if ((i & 7u) == 0u)
      b[i] = (uint8_t)(b[i] - ('a' - 'A'));
    weights[i] = (uint8_t)(1u + (i & 3u));
  }

  size_t acc = 0;
  acc += hamming_bytes_branch(a, b, 64);
  acc += hamming_bytes_branchless(a, b, 64);
  acc += hamming_bytes_pointer(a, b, 64);
  acc += hamming_bytes_unrolled4(a, b, 64);
  acc += hamming_bytes_early_exit(a, b, 64, 12);
  acc += hamming_bytes_weighted(a, b, weights, 64);
  acc += hamming_bytes_case_folded(a, b, 64);
  acc += hamming_bits_kernighan(a, b, 64);
  acc += hamming_bits_swar(a, b, 64);
  acc += hamming_bits_nibble_lut(a, b, 64);
  acc += hamming_min_shift(a, 64, b, 8);
  acc += hamming_similarity_permille(a, b, 64);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
