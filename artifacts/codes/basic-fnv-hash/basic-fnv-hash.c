#include <stddef.h>
#include <stdint.h>

// Contrasts FNV-1 vs FNV-1a order, mul vs shift-add, pointer walk, unrolling, and folding.
uint32_t fnv1_hash32(const uint8_t *data, size_t len) {
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < len; ++i) {
    h *= 16777619u;
    h ^= (uint32_t)data[i];
  }
  return h;
}

uint32_t fnv1a_hash32(const uint8_t *data, size_t len) {
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < len; ++i) {
    h ^= (uint32_t)data[i];
    h *= 16777619u;
  }
  return h;
}

uint64_t fnv1_hash64(const uint8_t *data, size_t len) {
  uint64_t h = 14695981039346656037ull;
  for (size_t i = 0; i < len; ++i) {
    h *= 1099511628211ull;
    h ^= (uint64_t)data[i];
  }
  return h;
}

uint64_t fnv1a_hash64(const uint8_t *data, size_t len) {
  uint64_t h = 14695981039346656037ull;
  for (size_t i = 0; i < len; ++i) {
    h ^= (uint64_t)data[i];
    h *= 1099511628211ull;
  }
  return h;
}

uint32_t fnv1a_hash32_shift_add(const uint8_t *data, size_t len) {
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < len; ++i) {
    h ^= (uint32_t)data[i];
    h += (h << 1u) + (h << 4u) + (h << 7u) + (h << 8u) + (h << 24u);
  }
  return h;
}

uint32_t fnv1a_hash32_ptr_walk(const uint8_t *data, size_t len) {
  uint32_t h = 2166136261u;
  const uint8_t *end = data + len;
  for (const uint8_t *p = data; p != end; ++p) {
    h ^= (uint32_t)(*p);
    h *= 16777619u;
  }
  return h;
}

uint32_t fnv1a_hash32_unrolled4(const uint8_t *data, size_t len) {
  uint32_t h = 2166136261u;
  size_t i = 0;
  for (; i + 4u <= len; i += 4u) {
    h = (h ^ (uint32_t)data[i]) * 16777619u;
    h = (h ^ (uint32_t)data[i + 1u]) * 16777619u;
    h = (h ^ (uint32_t)data[i + 2u]) * 16777619u;
    h = (h ^ (uint32_t)data[i + 3u]) * 16777619u;
  }
  for (; i < len; ++i)
    h = (h ^ (uint32_t)data[i]) * 16777619u;
  return h;
}

uint32_t fnv1a_hash32_words(const uint32_t *words, size_t count) {
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < count; ++i) {
    uint32_t w = words[i];
    h = (h ^ (w & 0xffu)) * 16777619u;
    h = (h ^ ((w >> 8u) & 0xffu)) * 16777619u;
    h = (h ^ ((w >> 16u) & 0xffu)) * 16777619u;
    h = (h ^ (w >> 24u)) * 16777619u;
  }
  return h;
}

uint32_t fnv1a_hash32_avalanche(const uint8_t *data, size_t len) {
  uint32_t h = fnv1a_hash32(data, len);
  h += h << 13u;
  h ^= h >> 7u;
  h += h << 3u;
  h ^= h >> 17u;
  h += h << 5u;
  return h;
}

uint32_t fnv1a_fold_to_bits(uint32_t hash, uint32_t bits) {
  uint32_t mask = (1u << bits) - 1u;
  return (hash >> bits) ^ (hash & mask);
}

uint32_t fnv1a_hash32_seeded(uint32_t state, const uint8_t *data, size_t len) {
  for (size_t i = 0; i < len; ++i) {
    state ^= (uint32_t)data[i];
    state *= 16777619u;
  }
  return state;
}

int main(int argc, char **argv) {
  uint8_t buf[64];
  uint32_t words[16];
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 64u; ++i)
    buf[i] = (uint8_t)((seed + (uint32_t)i * 13u) & 0xffu);
  for (size_t i = 0; i < 16u; ++i) {
    size_t b = i * 4u;
    words[i] = (uint32_t)buf[b] | ((uint32_t)buf[b + 1u] << 8u) |
               ((uint32_t)buf[b + 2u] << 16u) | ((uint32_t)buf[b + 3u] << 24u);
  }
  uint32_t h1 = fnv1_hash32(buf, 64u);
  uint32_t h2 = fnv1a_hash32(buf, 64u);
  uint64_t h3 = fnv1_hash64(buf, 64u);
  uint64_t h4 = fnv1a_hash64(buf, 64u);
  uint32_t h5 = fnv1a_hash32_shift_add(buf, 64u);
  uint32_t h6 = fnv1a_hash32_ptr_walk(buf, 64u);
  uint32_t h7 = fnv1a_hash32_unrolled4(buf, 64u);
  uint32_t h8 = fnv1a_hash32_words(words, 16u);
  uint32_t h9 = fnv1a_hash32_avalanche(buf, 64u);
  uint32_t h10 = fnv1a_fold_to_bits(h2, 12u);
  uint32_t h11 = fnv1a_hash32_seeded(h2, buf, 16u);
  uint32_t sum = h1 ^ h2 ^ (uint32_t)(h3 ^ (h3 >> 32u)) ^
                 (uint32_t)(h4 ^ (h4 >> 32u)) ^ h5 ^ h6 ^ h7 ^ h8 ^ h9 ^ h10 ^
                 h11 ^ (uint32_t)(argv[0][0] == 0);
  return (int)(sum & 0x7fu);
}
