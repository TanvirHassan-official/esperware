#include <stddef.h>
#include <stdint.h>

// Contrasts naive mod, end-around carry, deferred mod, and 16/32/64 Fletcher.
uint16_t fletcher16_naive(const uint8_t *data, size_t len) {
  uint32_t s1 = 0u;
  uint32_t s2 = 0u;
  for (size_t i = 0; i < len; ++i) {
    s1 = (s1 + data[i]) % 255u;
    s2 = (s2 + s1) % 255u;
  }
  return (uint16_t)((s2 << 8u) | s1);
}

uint16_t fletcher16_ptr_walk(const uint8_t *data, size_t len) {
  uint32_t s1 = 0u;
  uint32_t s2 = 0u;
  const uint8_t *end = data + len;
  for (const uint8_t *p = data; p != end; ++p) {
    s1 = (s1 + *p) % 255u;
    s2 = (s2 + s1) % 255u;
  }
  return (uint16_t)((s2 << 8u) | s1);
}

uint16_t fletcher16_deferred(const uint8_t *data, size_t len) {
  uint32_t s1 = 0u;
  uint32_t s2 = 0u;
  while (len > 0u) {
    size_t chunk = len > 20u ? 20u : len;
    len -= chunk;
    for (size_t i = 0; i < chunk; ++i) {
      s1 += data[i];
      s2 += s1;
    }
    data += chunk;
    s1 %= 255u;
    s2 %= 255u;
  }
  return (uint16_t)((s2 << 8u) | s1);
}

uint16_t fletcher16_end_around(const uint8_t *data, size_t len) {
  uint32_t s1 = 0xffu;
  uint32_t s2 = 0xffu;
  while (len > 0u) {
    size_t chunk = len > 20u ? 20u : len;
    len -= chunk;
    for (size_t i = 0; i < chunk; ++i) {
      s1 += data[i];
      s2 += s1;
    }
    data += chunk;
    s1 = (s1 & 0xffu) + (s1 >> 8u);
    s2 = (s2 & 0xffu) + (s2 >> 8u);
  }
  s1 = (s1 & 0xffu) + (s1 >> 8u);
  s2 = (s2 & 0xffu) + (s2 >> 8u);
  if (s1 == 255u)
    s1 = 0u;
  if (s2 == 255u)
    s2 = 0u;
  return (uint16_t)((s2 << 8u) | s1);
}

uint16_t fletcher16_unrolled4(const uint8_t *data, size_t len) {
  uint32_t s1 = 0u;
  uint32_t s2 = 0u;
  size_t i = 0;
  for (; i + 4u <= len; i += 4u) {
    uint32_t d0 = data[i];
    uint32_t d1 = data[i + 1u];
    uint32_t d2 = data[i + 2u];
    uint32_t d3 = data[i + 3u];
    s2 = (s2 + 4u * s1 + 4u * d0 + 3u * d1 + 2u * d2 + d3) % 255u;
    s1 = (s1 + d0 + d1 + d2 + d3) % 255u;
  }
  for (; i < len; ++i) {
    s1 = (s1 + data[i]) % 255u;
    s2 = (s2 + s1) % 255u;
  }
  return (uint16_t)((s2 << 8u) | s1);
}

uint16_t fletcher16_check_bytes(uint16_t sum) {
  uint32_t s1 = sum & 0xffu;
  uint32_t s2 = (sum >> 8u) & 0xffu;
  uint32_t c0 = 255u - ((s1 + s2) % 255u);
  uint32_t c1 = 255u - ((s1 + c0) % 255u);
  return (uint16_t)(((c1 % 255u) << 8u) | (c0 % 255u));
}

uint32_t fletcher16_verify(const uint8_t *frame, size_t len) {
  return (uint32_t)(fletcher16_naive(frame, len) == 0u);
}

uint32_t fletcher32_naive(const uint16_t *words, size_t count) {
  uint32_t s1 = 0u;
  uint32_t s2 = 0u;
  for (size_t i = 0; i < count; ++i) {
    s1 = (s1 + words[i]) % 65535u;
    s2 = (s2 + s1) % 65535u;
  }
  return (s2 << 16u) | s1;
}

uint32_t fletcher32_end_around(const uint16_t *words, size_t count) {
  uint32_t s1 = 0xffffu;
  uint32_t s2 = 0xffffu;
  while (count > 0u) {
    size_t chunk = count > 359u ? 359u : count;
    count -= chunk;
    for (size_t i = 0; i < chunk; ++i) {
      s1 += words[i];
      s2 += s1;
    }
    words += chunk;
    s1 = (s1 & 0xffffu) + (s1 >> 16u);
    s2 = (s2 & 0xffffu) + (s2 >> 16u);
  }
  s1 = (s1 & 0xffffu) + (s1 >> 16u);
  s2 = (s2 & 0xffffu) + (s2 >> 16u);
  if (s1 == 65535u)
    s1 = 0u;
  if (s2 == 65535u)
    s2 = 0u;
  return (s2 << 16u) | s1;
}

uint32_t fletcher32_deferred(const uint16_t *words, size_t count) {
  uint32_t s1 = 0u;
  uint32_t s2 = 0u;
  while (count > 0u) {
    size_t chunk = count > 359u ? 359u : count;
    count -= chunk;
    for (size_t i = 0; i < chunk; ++i) {
      s1 += words[i];
      s2 += s1;
    }
    words += chunk;
    s1 %= 65535u;
    s2 %= 65535u;
  }
  return (s2 << 16u) | s1;
}

uint64_t fletcher64_naive(const uint32_t *words, size_t count) {
  uint64_t s1 = 0u;
  uint64_t s2 = 0u;
  for (size_t i = 0; i < count; ++i) {
    s1 = (s1 + words[i]) % 0xffffffffull;
    s2 = (s2 + s1) % 0xffffffffull;
  }
  return (s2 << 32u) | s1;
}

int main(int argc, char **argv) {
  uint8_t bytes[66];
  uint16_t words16[32];
  uint32_t words32[16];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0] * 5u;
  for (size_t i = 0; i < 64u; ++i)
    bytes[i] = (uint8_t)((seed + (uint32_t)i * 31u) & 0xffu);
  for (size_t i = 0; i < 32u; ++i)
    words16[i] = (uint16_t)((seed * 13u + (uint32_t)i * 257u) & 0xffffu);
  for (size_t i = 0; i < 16u; ++i)
    words32[i] = seed * 97u + (uint32_t)i * 65537u;
  uint16_t f1 = fletcher16_naive(bytes, 64u);
  uint16_t f2 = fletcher16_ptr_walk(bytes, 64u);
  uint16_t f3 = fletcher16_deferred(bytes, 64u);
  uint16_t f4 = fletcher16_end_around(bytes, 64u);
  uint16_t f5 = fletcher16_unrolled4(bytes, 64u);
  uint16_t cb = fletcher16_check_bytes(f1);
  bytes[64] = (uint8_t)(cb & 0xffu);
  bytes[65] = (uint8_t)((cb >> 8u) & 0xffu);
  uint32_t ok = fletcher16_verify(bytes, 66u);
  uint32_t g1 = fletcher32_naive(words16, 32u);
  uint32_t g2 = fletcher32_end_around(words16, 32u);
  uint32_t g3 = fletcher32_deferred(words16, 32u);
  uint64_t h1 = fletcher64_naive(words32, 16u);
  uint32_t acc = (uint32_t)(f1 ^ f2 ^ f3 ^ f4 ^ f5) ^ ok ^ g1 ^ g2 ^ g3 ^
                 (uint32_t)(h1 ^ (h1 >> 32u));
  return (int)((acc ^ (uint32_t)(argv[0][0] == 0)) & 0x7fu);
}
