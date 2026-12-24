#include <stddef.h>
#include <stdint.h>

// Variants contrast bad-char vs good-suffix rules, border construction, and Galil bounds.
void bm_build_bad_char_last(const uint8_t *pat, size_t m, int32_t last[256]) {
  for (size_t i = 0; i < 256; ++i)
    last[i] = -1;
  for (size_t i = 0; i < m; ++i)
    last[pat[i]] = (int32_t)i;
}

void bm_build_bad_char_dist(const uint8_t *pat, size_t m, size_t dist[256]) {
  for (size_t i = 0; i < 256; ++i)
    dist[i] = m;
  for (size_t i = 0; i + 1 < m; ++i)
    dist[pat[i]] = m - 1 - i;
}

void bm_build_good_suffix_direct(const uint8_t *pat, size_t m, size_t *shift) {
  if (m == 0)
    return;
  for (size_t i = 0; i < m; ++i)
    shift[i] = m;
  for (size_t i = m - 1; i > 0; --i) {
    size_t suff_len = m - i;
    for (size_t k = 1; k <= i; ++k) {
      size_t s = i - k;
      size_t ok = 1;
      for (size_t t = 0; t < suff_len; ++t) {
        if (pat[s + t] != pat[i + t]) {
          ok = 0;
          break;
        }
      }
      if (ok && (s == 0 || pat[s - 1] != pat[i - 1])) {
        shift[i - 1] = k;
        break;
      }
    }
  }
  shift[m - 1] = 1;
}

void bm_build_good_suffix_border(const uint8_t *pat, size_t m,
                                 size_t *bpos, size_t *shift) {
  for (size_t i = 0; i <= m; ++i) {
    shift[i] = 0;
    bpos[i] = 0;
  }
  size_t i = m;
  size_t j = m + 1;
  bpos[i] = j;
  while (i > 0) {
    while (j <= m && pat[i - 1] != pat[j - 1]) {
      if (shift[j] == 0)
        shift[j] = j - i;
      j = bpos[j];
    }
    --i;
    --j;
    bpos[i] = j;
  }
  j = bpos[0];
  for (i = 0; i <= m; ++i) {
    if (shift[i] == 0)
      shift[i] = j;
    if (i == j)
      j = bpos[j];
  }
}

size_t bm_find_bad_char_only(const uint8_t *text, size_t n,
                             const uint8_t *pat, size_t m) {
  if (m == 0)
    return 0;
  if (m > n)
    return n;
  int32_t last[256];
  bm_build_bad_char_last(pat, m, last);
  size_t s = 0;
  while (s <= n - m) {
    int32_t j = (int32_t)m - 1;
    while (j >= 0 && pat[(size_t)j] == text[s + (size_t)j])
      --j;
    if (j < 0)
      return s;
    int32_t step = j - last[text[s + (size_t)j]];
    s += (size_t)(step > 1 ? step : 1);
  }
  return n;
}

size_t bm_find_good_suffix_only(const uint8_t *text, size_t n,
                                const uint8_t *pat, size_t m,
                                size_t *bpos, size_t *gs) {
  if (m == 0)
    return 0;
  if (m > n)
    return n;
  bm_build_good_suffix_border(pat, m, bpos, gs);
  size_t s = 0;
  while (s <= n - m) {
    size_t j = m;
    while (j > 0 && pat[j - 1] == text[s + j - 1])
      --j;
    if (j == 0)
      return s;
    s += gs[j];
  }
  return n;
}

size_t bm_find_combined_first(const uint8_t *text, size_t n,
                              const uint8_t *pat, size_t m,
                              size_t *bpos, size_t *gs) {
  if (m == 0)
    return 0;
  if (m > n)
    return n;
  int32_t last[256];
  bm_build_bad_char_last(pat, m, last);
  bm_build_good_suffix_border(pat, m, bpos, gs);
  size_t s = 0;
  while (s <= n - m) {
    size_t j = m;
    while (j > 0 && pat[j - 1] == text[s + j - 1])
      --j;
    if (j == 0)
      return s;
    int32_t bc = (int32_t)(j - 1) - last[text[s + j - 1]];
    size_t bc_step = (size_t)(bc > 1 ? bc : 1);
    size_t gs_step = gs[j];
    s += (bc_step > gs_step) ? bc_step : gs_step;
  }
  return n;
}

size_t bm_count_combined_overlap(const uint8_t *text, size_t n,
                                 const uint8_t *pat, size_t m,
                                 size_t *bpos, size_t *gs) {
  if (m == 0 || m > n)
    return 0;
  int32_t last[256];
  bm_build_bad_char_last(pat, m, last);
  bm_build_good_suffix_border(pat, m, bpos, gs);
  size_t count = 0;
  size_t s = 0;
  while (s <= n - m) {
    size_t j = m;
    while (j > 0 && pat[j - 1] == text[s + j - 1])
      --j;
    if (j == 0) {
      ++count;
      s += gs[0];
    } else {
      int32_t bc = (int32_t)(j - 1) - last[text[s + j - 1]];
      size_t bc_step = (size_t)(bc > 1 ? bc : 1);
      s += (bc_step > gs[j]) ? bc_step : gs[j];
    }
  }
  return count;
}

size_t bm_count_combined_nonoverlap(const uint8_t *text, size_t n,
                                    const uint8_t *pat, size_t m,
                                    size_t *bpos, size_t *gs) {
  if (m == 0 || m > n)
    return 0;
  int32_t last[256];
  bm_build_bad_char_last(pat, m, last);
  bm_build_good_suffix_border(pat, m, bpos, gs);
  size_t count = 0;
  size_t s = 0;
  while (s <= n - m) {
    size_t j = m;
    while (j > 0 && pat[j - 1] == text[s + j - 1])
      --j;
    if (j == 0) {
      ++count;
      s += m;
    } else {
      int32_t bc = (int32_t)(j - 1) - last[text[s + j - 1]];
      size_t bc_step = (size_t)(bc > 1 ? bc : 1);
      s += (bc_step > gs[j]) ? bc_step : gs[j];
    }
  }
  return count;
}

size_t bm_find_galil_first(const uint8_t *text, size_t n,
                           const uint8_t *pat, size_t m,
                           size_t *bpos, size_t *gs) {
  if (m == 0)
    return 0;
  if (m > n)
    return n;
  int32_t last[256];
  bm_build_bad_char_last(pat, m, last);
  bm_build_good_suffix_border(pat, m, bpos, gs);
  size_t s = 0;
  size_t bound = 0;
  while (s <= n - m) {
    size_t j = m;
    while (j > bound && pat[j - 1] == text[s + j - 1])
      --j;
    if (j == bound)
      return s;
    int32_t bc = (int32_t)(j - 1) - last[text[s + j - 1]];
    size_t bc_step = (size_t)(bc > 1 ? bc : 1);
    size_t step = (bc_step > gs[j]) ? bc_step : gs[j];
    bound = (step >= m) ? 0 : m - step;
    if (step == bc_step && bc_step > gs[j])
      bound = 0;
    s += step;
  }
  return n;
}

size_t bm_find_last_reverse(const uint8_t *text, size_t n,
                            const uint8_t *pat, size_t m) {
  if (m == 0)
    return 0;
  if (m > n)
    return n;
  size_t first[256];
  for (size_t i = 0; i < 256; ++i)
    first[i] = m;
  for (size_t i = m; i > 0; --i)
    first[pat[i - 1]] = i - 1;
  size_t s = n - m;
  for (;;) {
    size_t j = 0;
    while (j < m && pat[j] == text[s + j])
      ++j;
    if (j == m)
      return s;
    size_t f = first[text[s + j]];
    size_t step = (f > j) ? (f - j) : 1u;
    if (step > s)
      break;
    s -= step;
  }
  return n;
}

size_t bm_find_case_folded(const uint8_t *text, size_t n,
                           const uint8_t *pat, size_t m) {
  if (m == 0)
    return 0;
  if (m > n)
    return n;
  int32_t last[256];
  for (size_t i = 0; i < 256; ++i)
    last[i] = -1;
  for (size_t i = 0; i < m; ++i) {
    uint8_t pc = pat[i];
    if (pc >= 'A' && pc <= 'Z')
      pc = (uint8_t)(pc + ('a' - 'A'));
    last[pc] = (int32_t)i;
  }
  size_t s = 0;
  while (s <= n - m) {
    size_t j = m;
    while (j > 0) {
      uint8_t tc = text[s + j - 1];
      uint8_t pc = pat[j - 1];
      if (tc >= 'A' && tc <= 'Z')
        tc = (uint8_t)(tc + ('a' - 'A'));
      if (pc >= 'A' && pc <= 'Z')
        pc = (uint8_t)(pc + ('a' - 'A'));
      if (tc != pc)
        break;
      --j;
    }
    if (j == 0)
      return s;
    uint8_t bad = text[s + j - 1];
    if (bad >= 'A' && bad <= 'Z')
      bad = (uint8_t)(bad + ('a' - 'A'));
    int32_t step = (int32_t)(j - 1) - last[bad];
    s += (size_t)(step > 1 ? step : 1);
  }
  return n;
}

int main(int argc, char **argv) {
  uint8_t text[64];
  uint8_t pat[6];
  int32_t last[256];
  size_t dist[256];
  size_t gs_direct[6];
  size_t bpos[7];
  size_t gs[7];
  unsigned seed = (unsigned)argc + (unsigned)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 64; ++i)
    text[i] = (uint8_t)('a' + ((i * 7u + seed) & 7u));
  for (size_t i = 0; i < 6; ++i)
    pat[i] = (uint8_t)('a' + ((i * 3u + seed) & 7u));
  text[28] = pat[0];
  text[29] = pat[1];
  text[30] = pat[2];
  text[31] = pat[3];
  text[32] = pat[4];
  text[33] = pat[5];

  bm_build_bad_char_last(pat, 6, last);
  bm_build_bad_char_dist(pat, 6, dist);
  bm_build_good_suffix_direct(pat, 6, gs_direct);

  size_t acc = (size_t)(last[pat[0]] + 1) + dist[pat[0]] + gs_direct[4];
  acc += bm_find_bad_char_only(text, 64, pat, 6);
  acc += bm_find_good_suffix_only(text, 64, pat, 6, bpos, gs);
  acc += bm_find_combined_first(text, 64, pat, 6, bpos, gs);
  acc += bm_count_combined_overlap(text, 64, pat, 6, bpos, gs);
  acc += bm_count_combined_nonoverlap(text, 64, pat, 6, bpos, gs);
  acc += bm_find_galil_first(text, 64, pat, 6, bpos, gs);
  acc += bm_find_last_reverse(text, 64, pat, 6);
  acc += bm_find_case_folded(text, 64, pat, 6);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
