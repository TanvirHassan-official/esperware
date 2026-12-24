#include <stddef.h>
#include <stdint.h>

// Variants contrast flag arrays vs bitsets, prefix boosts, case folding, and fixed-point scaling.
static const uint32_t JW_SCALE = 1000000u;

typedef struct {
  size_t matches;
  size_t transpositions;
} JwCounts;

size_t jw_match_window(size_t len1, size_t len2) {
  size_t mx = (len1 > len2) ? len1 : len2;
  return (mx >= 2) ? (mx / 2 - 1) : 0u;
}

JwCounts jw_count_matches_flags(const uint8_t *s1, size_t len1,
                                const uint8_t *s2, size_t len2,
                                uint8_t *f1, uint8_t *f2) {
  JwCounts out = {0, 0};
  for (size_t i = 0; i < len1; ++i)
    f1[i] = 0;
  for (size_t j = 0; j < len2; ++j)
    f2[j] = 0;
  size_t win = jw_match_window(len1, len2);
  for (size_t i = 0; i < len1; ++i) {
    size_t start = (i > win) ? (i - win) : 0u;
    size_t end = (i + win + 1 < len2) ? (i + win + 1) : len2;
    for (size_t j = start; j < end; ++j) {
      if (!f2[j] && s1[i] == s2[j]) {
        f1[i] = 1;
        f2[j] = 1;
        ++out.matches;
        break;
      }
    }
  }
  size_t k = 0;
  for (size_t i = 0; i < len1; ++i) {
    if (!f1[i])
      continue;
    while (k < len2 && !f2[k])
      ++k;
    if (k < len2 && s1[i] != s2[k])
      ++out.transpositions;
    ++k;
  }
  out.transpositions /= 2;
  return out;
}

uint32_t jw_score_from_counts(JwCounts c, size_t len1, size_t len2) {
  if (c.matches == 0)
    return 0;
  uint64_t m = c.matches;
  uint64_t t1 = (m * JW_SCALE) / len1;
  uint64_t t2 = (m * JW_SCALE) / len2;
  uint64_t t3 = ((m - c.transpositions) * JW_SCALE) / m;
  return (uint32_t)((t1 + t2 + t3) / 3u);
}

uint32_t jw_jaro_flat_flags(const uint8_t *s1, size_t len1,
                            const uint8_t *s2, size_t len2,
                            uint8_t *f1, uint8_t *f2) {
  if (len1 == 0 && len2 == 0)
    return JW_SCALE;
  if (len1 == 0 || len2 == 0)
    return 0;
  JwCounts c = jw_count_matches_flags(s1, len1, s2, len2, f1, f2);
  return jw_score_from_counts(c, len1, len2);
}

uint32_t jw_jaro_bitset(const uint8_t *s1, size_t len1,
                        const uint8_t *s2, size_t len2) {
  if (len1 == 0 && len2 == 0)
    return JW_SCALE;
  if (len1 == 0 || len2 == 0 || len1 > 64 || len2 > 64)
    return 0;
  uint64_t m1 = 0, m2 = 0;
  size_t matches = 0;
  size_t win = jw_match_window(len1, len2);
  for (size_t i = 0; i < len1; ++i) {
    size_t start = (i > win) ? (i - win) : 0u;
    size_t end = (i + win + 1 < len2) ? (i + win + 1) : len2;
    for (size_t j = start; j < end; ++j) {
      if ((m2 & (1ULL << j)) == 0 && s1[i] == s2[j]) {
        m1 |= (1ULL << i);
        m2 |= (1ULL << j);
        ++matches;
        break;
      }
    }
  }
  if (matches == 0)
    return 0;
  size_t trans = 0, k = 0;
  for (size_t i = 0; i < len1; ++i) {
    if ((m1 & (1ULL << i)) == 0)
      continue;
    while (k < len2 && (m2 & (1ULL << k)) == 0)
      ++k;
    if (k < len2 && s1[i] != s2[k])
      ++trans;
    ++k;
  }
  JwCounts c = {matches, trans / 2};
  return jw_score_from_counts(c, len1, len2);
}

size_t jw_common_prefix(const uint8_t *s1, size_t len1,
                        const uint8_t *s2, size_t len2, size_t max_p) {
  size_t limit = (len1 < len2) ? len1 : len2;
  if (limit > max_p)
    limit = max_p;
  size_t p = 0;
  while (p < limit && s1[p] == s2[p])
    ++p;
  return p;
}

uint32_t jw_winkler_scaled(const uint8_t *s1, size_t len1,
                           const uint8_t *s2, size_t len2,
                           uint32_t p_permille) {
  uint32_t jaro = jw_jaro_bitset(s1, len1, s2, len2);
  size_t pref = jw_common_prefix(s1, len1, s2, len2, 4);
  if (p_permille > 250u)
    p_permille = 250u;
  uint64_t boost = ((uint64_t)pref * p_permille * (JW_SCALE - jaro)) / 1000u;
  uint64_t res = (uint64_t)jaro + boost;
  return (res > JW_SCALE) ? JW_SCALE : (uint32_t)res;
}

uint32_t jw_winkler_threshold(const uint8_t *s1, size_t len1,
                              const uint8_t *s2, size_t len2,
                              uint32_t threshold) {
  uint32_t jaro = jw_jaro_bitset(s1, len1, s2, len2);
  if (jaro < threshold)
    return jaro;
  size_t pref = jw_common_prefix(s1, len1, s2, len2, 4);
  uint64_t boost = ((uint64_t)pref * 100u * (JW_SCALE - jaro)) / 1000u;
  return (uint32_t)((uint64_t)jaro + boost);
}

uint32_t jw_winkler_case_folded(const uint8_t *s1, size_t len1,
                                const uint8_t *s2, size_t len2) {
  uint8_t a[64], b[64];
  if (len1 > 64 || len2 > 64)
    return 0;
  for (size_t i = 0; i < len1; ++i) {
    uint8_t c = s1[i];
    if (c >= 'A' && c <= 'Z') c = (uint8_t)(c + ('a' - 'A'));
    a[i] = c;
  }
  for (size_t i = 0; i < len2; ++i) {
    uint8_t c = s2[i];
    if (c >= 'A' && c <= 'Z') c = (uint8_t)(c + ('a' - 'A'));
    b[i] = c;
  }
  return jw_winkler_scaled(a, len1, b, len2, 100u);
}

uint32_t jw_jaro_distance(const uint8_t *s1, size_t len1,
                          const uint8_t *s2, size_t len2) {
  return JW_SCALE - jw_jaro_bitset(s1, len1, s2, len2);
}

size_t jw_best_candidate(const uint8_t *query, size_t qlen,
                         const uint8_t *cands, size_t count, size_t stride) {
  size_t best_idx = 0;
  uint32_t best_score = 0;
  for (size_t i = 0; i < count; ++i) {
    uint32_t s = jw_winkler_scaled(query, qlen, cands + i * stride, stride, 100u);
    if (s > best_score) {
      best_score = s;
      best_idx = i;
    }
  }
  return best_idx;
}

int main(int argc, char **argv) {
  uint8_t s1[16];
  uint8_t s2[16];
  uint8_t f1[16];
  uint8_t f2[16];
  uint8_t cands[4 * 16];
  unsigned seed = (unsigned)argc + (unsigned)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 16; ++i) {
    s1[i] = (uint8_t)('a' + ((i * 3u + seed) & 7u));
    s2[i] = (i < 4) ? s1[i] : (uint8_t)('a' + ((i * 5u + seed) & 7u));
    if (i == 0)
      s2[i] = (uint8_t)(s2[i] - ('a' - 'A'));
  }
  for (size_t k = 0; k < 4; ++k) {
    for (size_t i = 0; i < 16; ++i)
      cands[k * 16 + i] = (uint8_t)('a' + ((i + k * 2u + seed) & 7u));
  }

  uint64_t acc = 0;
  acc += jw_match_window(16, 16);
  acc += jw_jaro_flat_flags(s1, 16, s2, 16, f1, f2);
  acc += jw_jaro_bitset(s1, 16, s2, 16);
  acc += jw_common_prefix(s1, 16, s2, 16, 4);
  acc += jw_winkler_scaled(s1, 16, s2, 16, 100u);
  acc += jw_winkler_threshold(s1, 16, s2, 16, 700000u);
  acc += jw_winkler_case_folded(s1, 16, s2, 16);
  acc += jw_jaro_distance(s1, 16, s2, 16);
  acc += jw_best_candidate(s1, 16, cands, 4, 16);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
