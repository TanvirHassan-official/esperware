#include <stddef.h>
#include <stdint.h>

// Contrasts index, pointer, reverse, unrolled, and multi-lane Pearson hashing.
void pearson_init_table(uint8_t table[256], uint32_t seed) {
  for (size_t i = 0; i < 256u; ++i)
    table[i] = (uint8_t)i;
  uint32_t s = seed | 1u;
  for (size_t i = 255u; i > 0u; --i) {
    s = s * 1664525u + 1013904223u;
    size_t j = (size_t)(s >> 16u) % (i + 1u);
    uint8_t tmp = table[i];
    table[i] = table[j];
    table[j] = tmp;
  }
}

uint8_t pearson_hash8_index(const uint8_t *data, size_t len,
                            const uint8_t table[256]) {
  uint8_t h = 0u;
  for (size_t i = 0; i < len; ++i)
    h = table[h ^ data[i]];
  return h;
}

uint8_t pearson_hash8_ptr_walk(const uint8_t *data, size_t len,
                               const uint8_t table[256]) {
  uint8_t h = 0u;
  const uint8_t *end = data + len;
  for (const uint8_t *p = data; p != end; ++p)
    h = table[h ^ *p];
  return h;
}

uint8_t pearson_hash8_unrolled4(const uint8_t *data, size_t len,
                                const uint8_t table[256]) {
  uint8_t h = 0u;
  size_t i = 0;
  for (; i + 4u <= len; i += 4u) {
    h = table[h ^ data[i]];
    h = table[h ^ data[i + 1u]];
    h = table[h ^ data[i + 2u]];
    h = table[h ^ data[i + 3u]];
  }
  for (; i < len; ++i)
    h = table[h ^ data[i]];
  return h;
}

uint16_t pearson_hash16_dual(const uint8_t *data, size_t len,
                             const uint8_t table[256]) {
  if (len == 0u)
    return 0u;
  uint8_t h0 = table[data[0]];
  uint8_t h1 = table[(data[0] + 1u) & 0xffu];
  for (size_t i = 1u; i < len; ++i) {
    h0 = table[h0 ^ data[i]];
    h1 = table[h1 ^ data[i]];
  }
  return (uint16_t)(((uint16_t)h0 << 8u) | (uint16_t)h1);
}

uint32_t pearson_hash32_lanes(const uint8_t *data, size_t len,
                              const uint8_t table[256]) {
  uint32_t out = 0u;
  if (len == 0u)
    return 0u;
  for (uint32_t lane = 0u; lane < 4u; ++lane) {
    uint8_t h = table[(data[0] + lane) & 0xffu];
    for (size_t i = 1u; i < len; ++i)
      h = table[h ^ data[i]];
    out = (out << 8u) | (uint32_t)h;
  }
  return out;
}

uint64_t pearson_hash64_lanes(const uint8_t *data, size_t len,
                              const uint8_t table[256]) {
  uint64_t out = 0u;
  if (len == 0u)
    return 0u;
  for (uint32_t lane = 0u; lane < 8u; ++lane) {
    uint8_t h = table[(data[0] + lane) & 0xffu];
    for (size_t i = 1u; i < len; ++i)
      h = table[h ^ data[i]];
    out = (out << 8u) | (uint64_t)h;
  }
  return out;
}

uint8_t pearson_hash8_chained(uint8_t prev, const uint8_t *data, size_t len,
                              const uint8_t table[256]) {
  for (size_t i = 0; i < len; ++i)
    prev = table[prev ^ data[i]];
  return prev;
}

uint8_t pearson_hash8_casefold(const uint8_t *data, size_t len,
                               const uint8_t table[256]) {
  uint8_t h = 0u;
  for (size_t i = 0; i < len; ++i) {
    uint8_t c = data[i];
    uint8_t is_upper = (uint8_t)(c >= 'A' && c <= 'Z');
    c = (uint8_t)(c | (is_upper << 5u));
    h = table[h ^ c];
  }
  return h;
}

uint8_t pearson_hash8_reverse(const uint8_t *data, size_t len,
                              const uint8_t table[256]) {
  uint8_t h = 0u;
  while (len > 0u)
    h = table[h ^ data[--len]];
  return h;
}

uint32_t pearson_table_bijective(const uint8_t table[256]) {
  uint64_t seen[4] = {0u, 0u, 0u, 0u};
  for (size_t i = 0; i < 256u; ++i) {
    uint32_t v = table[i];
    uint64_t bit = 1ull << (v & 63u);
    if ((seen[v >> 6u] & bit) != 0u)
      return 0u;
    seen[v >> 6u] |= bit;
  }
  return 1u;
}

int main(int argc, char **argv) {
  uint8_t table[256];
  uint8_t data[64];
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];
  pearson_init_table(table, seed);
  for (size_t i = 0; i < 64u; ++i)
    data[i] = (uint8_t)((seed + (uint32_t)i * 7u) & 0x7fu);
  uint8_t h1 = pearson_hash8_index(data, 64u, table);
  uint8_t h2 = pearson_hash8_ptr_walk(data, 64u, table);
  uint8_t h3 = pearson_hash8_unrolled4(data, 64u, table);
  uint16_t h4 = pearson_hash16_dual(data, 64u, table);
  uint32_t h5 = pearson_hash32_lanes(data, 64u, table);
  uint64_t h6 = pearson_hash64_lanes(data, 64u, table);
  uint8_t h7 = pearson_hash8_chained(h1, data, 16u, table);
  uint8_t h8 = pearson_hash8_casefold(data, 64u, table);
  uint8_t h9 = pearson_hash8_reverse(data, 64u, table);
  uint32_t bij = pearson_table_bijective(table);
  uint32_t sum = (uint32_t)(h1 ^ h2 ^ h3 ^ h7 ^ h8 ^ h9) ^ (uint32_t)h4 ^ h5 ^
                 (uint32_t)(h6 ^ (h6 >> 32u)) ^ bij ^
                 (uint32_t)(argv[0][0] == 0);
  return (int)(sum & 0x7fu);
}
