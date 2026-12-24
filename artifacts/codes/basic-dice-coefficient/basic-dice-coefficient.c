#include <stddef.h>
#include <stdint.h>

// Variants contrast naive bigram match, sort-merge, hash set/bag, bitsets, and n-gram sizes.
static const uint32_t DICE_SCALE = 1000000u;

void dice_sort_u16(uint16_t *arr, size_t n) {
  for (size_t i = 1; i < n; ++i) {
    uint16_t key = arr[i];
    size_t j = i;
    while (j > 0 && arr[j - 1] > key) {
      arr[j] = arr[j - 1];
      --j;
    }
    arr[j] = key;
  }
}

void dice_sort_u32(uint32_t *arr, size_t n) {
  for (size_t i = 1; i < n; ++i) {
    uint32_t key = arr[i];
    size_t j = i;
    while (j > 0 && arr[j - 1] > key) {
      arr[j] = arr[j - 1];
      --j;
    }
    arr[j] = key;
  }
}

uint32_t dice_bigram_naive(const uint8_t *a, size_t na,
                           const uint8_t *b, size_t nb) {
  if (na < 2 || nb < 2)
    return (na == nb) ? DICE_SCALE : 0u;
  uint8_t used[64];
  size_t ba = na - 1, bb = nb - 1;
  if (bb > 64)
    return 0;
  for (size_t j = 0; j < bb; ++j)
    used[j] = 0;
  size_t hits = 0;
  for (size_t i = 0; i < ba; ++i) {
    for (size_t j = 0; j < bb; ++j) {
      if (!used[j] && a[i] == b[j] && a[i + 1] == b[j + 1]) {
        used[j] = 1;
        ++hits;
        break;
      }
    }
  }
  return (uint32_t)((2u * hits * (uint64_t)DICE_SCALE) / (ba + bb));
}

uint32_t dice_bigram_sort_merge(const uint8_t *a, size_t na,
                                const uint8_t *b, size_t nb) {
  if (na < 2 || nb < 2)
    return (na == nb) ? DICE_SCALE : 0u;
  size_t ba = na - 1, bb = nb - 1;
  if (ba > 64 || bb > 64)
    return 0;
  uint16_t ga[64], gb[64];
  for (size_t i = 0; i < ba; ++i)
    ga[i] = (uint16_t)(((uint16_t)a[i] << 8) | a[i + 1]);
  for (size_t j = 0; j < bb; ++j)
    gb[j] = (uint16_t)(((uint16_t)b[j] << 8) | b[j + 1]);
  dice_sort_u16(ga, ba);
  dice_sort_u16(gb, bb);
  size_t i = 0, j = 0, hits = 0;
  while (i < ba && j < bb) {
    if (ga[i] == gb[j]) {
      ++hits;
      ++i;
      ++j;
    } else if (ga[i] < gb[j]) {
      ++i;
    } else {
      ++j;
    }
  }
  return (uint32_t)((2u * hits * (uint64_t)DICE_SCALE) / (ba + bb));
}

uint32_t dice_bigram_hash_bag(const uint8_t *a, size_t na,
                              const uint8_t *b, size_t nb) {
  if (na < 2 || nb < 2)
    return (na == nb) ? DICE_SCALE : 0u;
  const size_t cap = 128;
  uint32_t keys[128];
  uint16_t counts[128];
  for (size_t i = 0; i < cap; ++i) {
    keys[i] = UINT32_MAX;
    counts[i] = 0;
  }
  for (size_t i = 0; i + 1 < na; ++i) {
    uint32_t k = ((uint32_t)a[i] << 8) | a[i + 1];
    size_t idx = (k * 2654435761u) & (cap - 1);
    while (keys[idx] != UINT32_MAX && keys[idx] != k)
      idx = (idx + 1) & (cap - 1);
    keys[idx] = k;
    counts[idx] = (uint16_t)(counts[idx] + 1u);
  }
  size_t hits = 0;
  for (size_t j = 0; j + 1 < nb; ++j) {
    uint32_t k = ((uint32_t)b[j] << 8) | b[j + 1];
    size_t idx = (k * 2654435761u) & (cap - 1);
    while (keys[idx] != UINT32_MAX && keys[idx] != k)
      idx = (idx + 1) & (cap - 1);
    if (keys[idx] == k && counts[idx] > 0) {
      counts[idx] = (uint16_t)(counts[idx] - 1u);
      ++hits;
    }
  }
  return (uint32_t)((2u * hits * (uint64_t)DICE_SCALE) / ((na - 1) + (nb - 1)));
}

uint32_t dice_bigram_hash_set(const uint8_t *a, size_t na,
                              const uint8_t *b, size_t nb) {
  if (na < 2 || nb < 2)
    return (na == nb) ? DICE_SCALE : 0u;
  const size_t cap = 128;
  uint32_t ka[128], kb[128];
  for (size_t i = 0; i < cap; ++i) {
    ka[i] = UINT32_MAX;
    kb[i] = UINT32_MAX;
  }
  size_t ua = 0, ub = 0, hits = 0;
  for (size_t i = 0; i + 1 < na; ++i) {
    uint32_t k = ((uint32_t)a[i] << 8) | a[i + 1];
    size_t idx = (k * 40503u) & (cap - 1);
    while (ka[idx] != UINT32_MAX && ka[idx] != k)
      idx = (idx + 1) & (cap - 1);
    if (ka[idx] == UINT32_MAX) {
      ka[idx] = k;
      ++ua;
    }
  }
  for (size_t j = 0; j + 1 < nb; ++j) {
    uint32_t k = ((uint32_t)b[j] << 8) | b[j + 1];
    size_t ib = (k * 40503u) & (cap - 1);
    while (kb[ib] != UINT32_MAX && kb[ib] != k)
      ib = (ib + 1) & (cap - 1);
    if (kb[ib] == UINT32_MAX) {
      kb[ib] = k;
      ++ub;
      size_t ia = (k * 40503u) & (cap - 1);
      while (ka[ia] != UINT32_MAX && ka[ia] != k)
        ia = (ia + 1) & (cap - 1);
      if (ka[ia] == k)
        ++hits;
    }
  }
  return (uint32_t)((2u * hits * (uint64_t)DICE_SCALE) / (ua + ub));
}

uint32_t dice_bigram_bitset16(const uint8_t *a, size_t na,
                              const uint8_t *b, size_t nb) {
  if (na < 2 || nb < 2)
    return (na == nb) ? DICE_SCALE : 0u;
  uint64_t ba[4] = {0, 0, 0, 0};
  uint64_t bb[4] = {0, 0, 0, 0};
  for (size_t i = 0; i + 1 < na; ++i) {
    unsigned code = (((unsigned)(a[i] - 'a') & 15u) << 4) |
                    ((unsigned)(a[i + 1] - 'a') & 15u);
    ba[code >> 6] |= (1ULL << (code & 63u));
  }
  for (size_t j = 0; j + 1 < nb; ++j) {
    unsigned code = (((unsigned)(b[j] - 'a') & 15u) << 4) |
                    ((unsigned)(b[j + 1] - 'a') & 15u);
    bb[code >> 6] |= (1ULL << (code & 63u));
  }
  size_t ua = 0, ub = 0, hits = 0;
  for (size_t w = 0; w < 4; ++w) {
    uint64_t x = ba[w], y = bb[w], z = x & y;
    while (x) { x &= x - 1; ++ua; }
    while (y) { y &= y - 1; ++ub; }
    while (z) { z &= z - 1; ++hits; }
  }
  return (uint32_t)((2u * hits * (uint64_t)DICE_SCALE) / (ua + ub));
}

uint32_t dice_trigram_sort_merge(const uint8_t *a, size_t na,
                                 const uint8_t *b, size_t nb) {
  if (na < 3 || nb < 3)
    return (na == nb) ? DICE_SCALE : 0u;
  size_t ta = na - 2, tb = nb - 2;
  if (ta > 64 || tb > 64)
    return 0;
  uint32_t ga[64], gb[64];
  for (size_t i = 0; i < ta; ++i)
    ga[i] = ((uint32_t)a[i] << 16) | ((uint32_t)a[i + 1] << 8) | a[i + 2];
  for (size_t j = 0; j < tb; ++j)
    gb[j] = ((uint32_t)b[j] << 16) | ((uint32_t)b[j + 1] << 8) | b[j + 2];
  dice_sort_u32(ga, ta);
  dice_sort_u32(gb, tb);
  size_t i = 0, j = 0, hits = 0;
  while (i < ta && j < tb) {
    if (ga[i] == gb[j]) {
      ++hits;
      ++i;
      ++j;
    } else if (ga[i] < gb[j]) {
      ++i;
    } else {
      ++j;
    }
  }
  return (uint32_t)((2u * hits * (uint64_t)DICE_SCALE) / (ta + tb));
}

uint32_t dice_ngram_fnv(const uint8_t *a, size_t na,
                        const uint8_t *b, size_t nb, size_t gram) {
  if (gram == 0 || na < gram || nb < gram)
    return 0;
  size_t ca = na - gram + 1, cb = nb - gram + 1;
  if (ca > 64 || cb > 64)
    return 0;
  uint32_t ha[64], hb[64];
  for (size_t i = 0; i < ca; ++i) {
    uint32_t h = 2166136261u;
    for (size_t k = 0; k < gram; ++k)
      h = (h ^ a[i + k]) * 16777619u;
    ha[i] = h;
  }
  for (size_t j = 0; j < cb; ++j) {
    uint32_t h = 2166136261u;
    for (size_t k = 0; k < gram; ++k)
      h = (h ^ b[j + k]) * 16777619u;
    hb[j] = h;
  }
  dice_sort_u32(ha, ca);
  dice_sort_u32(hb, cb);
  size_t i = 0, j = 0, hits = 0;
  while (i < ca && j < cb) {
    if (ha[i] == hb[j]) {
      ++hits;
      ++i;
      ++j;
    } else if (ha[i] < hb[j]) {
      ++i;
    } else {
      ++j;
    }
  }
  return (uint32_t)((2u * hits * (uint64_t)DICE_SCALE) / (ca + cb));
}

uint32_t dice_bigram_case_folded(const uint8_t *a, size_t na,
                                 const uint8_t *b, size_t nb) {
  uint8_t la[64], lb[64];
  if (na > 64 || nb > 64)
    return 0;
  for (size_t i = 0; i < na; ++i) {
    uint8_t c = a[i];
    if (c >= 'A' && c <= 'Z') c = (uint8_t)(c + ('a' - 'A'));
    la[i] = c;
  }
  for (size_t j = 0; j < nb; ++j) {
    uint8_t c = b[j];
    if (c >= 'A' && c <= 'Z') c = (uint8_t)(c + ('a' - 'A'));
    lb[j] = c;
  }
  return dice_bigram_sort_merge(la, na, lb, nb);
}

uint32_t dice_bigram_skip_space(const uint8_t *a, size_t na,
                                const uint8_t *b, size_t nb) {
  uint8_t fa[64], fb[64];
  size_t la = 0, lb = 0;
  for (size_t i = 0; i < na && la < 64; ++i) {
    if (a[i] != ' ')
      fa[la++] = a[i];
  }
  for (size_t j = 0; j < nb && lb < 64; ++j) {
    if (b[j] != ' ')
      fb[lb++] = b[j];
  }
  return dice_bigram_sort_merge(fa, la, fb, lb);
}

uint32_t dice_to_jaccard(uint32_t dice) {
  uint64_t denom = 2u * (uint64_t)DICE_SCALE - dice;
  if (denom == 0)
    return 0;
  return (uint32_t)(((uint64_t)dice * DICE_SCALE) / denom);
}

size_t dice_best_candidate(const uint8_t *query, size_t qlen,
                           const uint8_t *cands, size_t count, size_t stride) {
  size_t best_idx = 0;
  uint32_t best = 0;
  for (size_t i = 0; i < count; ++i) {
    uint32_t s = dice_bigram_sort_merge(query, qlen, cands + i * stride, stride);
    if (s > best) {
      best = s;
      best_idx = i;
    }
  }
  return best_idx;
}

int main(int argc, char **argv) {
  uint8_t a[24];
  uint8_t b[24];
  uint8_t cands[4 * 16];
  unsigned seed = (unsigned)argc + (unsigned)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 24; ++i) {
    a[i] = (uint8_t)('a' + ((i * 3u + seed) & 7u));
    b[i] = (uint8_t)('a' + ((i * 5u + seed) & 7u));
    if (i == 7)
      b[i] = ' ';
    if (i == 10)
      b[i] = (uint8_t)(b[i] - ('a' - 'A'));
  }
  for (size_t k = 0; k < 4; ++k) {
    for (size_t i = 0; i < 16; ++i)
      cands[k * 16 + i] = (uint8_t)('a' + ((i + k + seed) & 7u));
  }

  uint32_t d = dice_bigram_sort_merge(a, 24, b, 24);
  uint64_t acc = d;
  acc += dice_bigram_naive(a, 24, b, 24);
  acc += dice_bigram_hash_bag(a, 24, b, 24);
  acc += dice_bigram_hash_set(a, 24, b, 24);
  acc += dice_bigram_bitset16(a, 24, b, 24);
  acc += dice_trigram_sort_merge(a, 24, b, 24);
  acc += dice_ngram_fnv(a, 24, b, 24, 4);
  acc += dice_bigram_case_folded(a, 24, b, 24);
  acc += dice_bigram_skip_space(a, 24, b, 24);
  acc += dice_to_jaccard(d);
  acc += dice_best_candidate(a, 16, cands, 4, 16);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
