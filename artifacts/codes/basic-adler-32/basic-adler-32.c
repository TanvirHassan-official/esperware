#include <stddef.h>
#include <stdint.h>

// Contrasts naive mod, deferred mod, unrolled, rolling, and combine Adler-32.
uint32_t adler32_naive_mod(const uint8_t *data, size_t len) {
  uint32_t s1 = 1u;
  uint32_t s2 = 0u;
  for (size_t i = 0; i < len; ++i) {
    s1 = (s1 + data[i]) % 65521u;
    s2 = (s2 + s1) % 65521u;
  }
  return (s2 << 16u) | s1;
}

uint32_t adler32_ptr_walk(const uint8_t *data, size_t len) {
  uint32_t s1 = 1u;
  uint32_t s2 = 0u;
  const uint8_t *end = data + len;
  for (const uint8_t *p = data; p != end; ++p) {
    s1 = (s1 + *p) % 65521u;
    s2 = (s2 + s1) % 65521u;
  }
  return (s2 << 16u) | s1;
}

uint32_t adler32_deferred_mod(const uint8_t *data, size_t len) {
  uint32_t s1 = 1u;
  uint32_t s2 = 0u;
  while (len > 0u) {
    size_t chunk = len > 5552u ? 5552u : len;
    len -= chunk;
    for (size_t i = 0; i < chunk; ++i) {
      s1 += data[i];
      s2 += s1;
    }
    data += chunk;
    s1 %= 65521u;
    s2 %= 65521u;
  }
  return (s2 << 16u) | s1;
}

uint32_t adler32_unrolled4(const uint8_t *data, size_t len) {
  uint32_t s1 = 1u;
  uint32_t s2 = 0u;
  size_t i = 0;
  for (; i + 4u <= len; i += 4u) {
    uint32_t d0 = data[i];
    uint32_t d1 = data[i + 1u];
    uint32_t d2 = data[i + 2u];
    uint32_t d3 = data[i + 3u];
    s2 += 4u * s1 + 4u * d0 + 3u * d1 + 2u * d2 + d3;
    s1 += d0 + d1 + d2 + d3;
    if ((i & 0xffcu) == 0xffcu) {
      s1 %= 65521u;
      s2 %= 65521u;
    }
  }
  for (; i < len; ++i) {
    s1 += data[i];
    s2 += s1;
  }
  s1 %= 65521u;
  s2 %= 65521u;
  return (s2 << 16u) | s1;
}

uint32_t adler32_sub_fold(const uint8_t *data, size_t len) {
  uint32_t s1 = 1u;
  uint32_t s2 = 0u;
  for (size_t i = 0; i < len; ++i) {
    s1 += data[i];
    if (s1 >= 65521u)
      s1 -= 65521u;
    s2 += s1;
    if (s2 >= 65521u)
      s2 -= 65521u;
  }
  return (s2 << 16u) | s1;
}

uint32_t adler32_chained(uint32_t prev, const uint8_t *data, size_t len) {
  uint32_t s1 = prev & 0xffffu;
  uint32_t s2 = (prev >> 16u) & 0xffffu;
  for (size_t i = 0; i < len; ++i) {
    s1 = (s1 + data[i]) % 65521u;
    s2 = (s2 + s1) % 65521u;
  }
  return (s2 << 16u) | s1;
}

uint32_t adler32_combine(uint32_t a1, uint32_t a2, size_t len2) {
  const uint32_t base = 65521u;
  uint32_t rem = (uint32_t)(len2 % base);
  uint32_t s1 = a1 & 0xffffu;
  uint32_t s2 = (uint32_t)(((uint64_t)rem * (uint64_t)s1) % base);
  s1 = s1 + (a2 & 0xffffu) + base - 1u;
  s2 = s2 + ((a1 >> 16u) & 0xffffu) + ((a2 >> 16u) & 0xffffu) + base - rem;
  if (s1 >= base)
    s1 -= base;
  if (s1 >= base)
    s1 -= base;
  if (s2 >= base)
    s2 -= base;
  if (s2 >= base)
    s2 -= base;
  return (s2 << 16u) | s1;
}

uint32_t adler32_roll(uint32_t prev, uint8_t out_b, uint8_t in_b, size_t win) {
  const uint32_t base = 65521u;
  uint32_t s1 = prev & 0xffffu;
  uint32_t s2 = (prev >> 16u) & 0xffffu;
  uint32_t w = (uint32_t)(win % base);
  s1 = (s1 + base - out_b + in_b) % base;
  s2 = (s2 + base - ((uint32_t)(((uint64_t)w * out_b) % base)) + s1 + base -
        1u) %
       base;
  return (s2 << 16u) | s1;
}

uint32_t adler32_split_even_odd(const uint8_t *data, size_t len) {
  uint32_t se = 0u;
  uint32_t so = 0u;
  uint32_t s1 = 1u;
  uint32_t s2 = 0u;
  for (size_t i = 0; i < len; ++i) {
    uint32_t weight = (uint32_t)((len - i) % 65521u);
    if ((i & 1u) == 0u) {
      se += data[i];
      s2 = (s2 + weight * data[i]) % 65521u;
    } else {
      so += data[i];
      s2 = (s2 + weight * data[i]) % 65521u;
    }
  }
  s1 = (s1 + se + so) % 65521u;
  s2 = (s2 + (uint32_t)(len % 65521u)) % 65521u;
  return (s2 << 16u) | s1;
}

uint32_t adler32_verify(const uint8_t *data, size_t len, uint32_t expected) {
  return (uint32_t)(adler32_deferred_mod(data, len) == expected);
}

uint32_t adler32_stride(const uint8_t *data, size_t len, size_t stride) {
  uint32_t s1 = 1u;
  uint32_t s2 = 0u;
  for (size_t i = 0; i < len; i += stride) {
    s1 = (s1 + data[i]) % 65521u;
    s2 = (s2 + s1) % 65521u;
  }
  return (s2 << 16u) | s1;
}

int main(int argc, char **argv) {
  uint8_t data[64];
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 64u; ++i)
    data[i] = (uint8_t)((seed + (uint32_t)i * 23u) & 0xffu);
  uint32_t a1 = adler32_naive_mod(data, 64u);
  uint32_t a2 = adler32_ptr_walk(data, 64u);
  uint32_t a3 = adler32_deferred_mod(data, 64u);
  uint32_t a4 = adler32_unrolled4(data, 64u);
  uint32_t a5 = adler32_sub_fold(data, 64u);
  uint32_t h1 = adler32_naive_mod(data, 32u);
  uint32_t h2 = adler32_naive_mod(data + 32u, 32u);
  uint32_t ac = adler32_chained(h1, data + 32u, 32u);
  uint32_t cb = adler32_combine(h1, h2, 32u);
  uint32_t rl = adler32_roll(h1, data[0], data[32], 32u);
  uint32_t eo = adler32_split_even_odd(data, 64u);
  uint32_t ok = adler32_verify(data, 64u, a1);
  uint32_t st = adler32_stride(data, 64u, 2u);
  uint32_t acc = a1 ^ a2 ^ a3 ^ a4 ^ a5 ^ ac ^ cb ^ rl ^ eo ^ ok ^ st;
  return (int)((acc ^ (acc >> 16u) ^ (uint32_t)(argv[0][0] == 0)) & 0x7fu);
}
