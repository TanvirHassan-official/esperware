#include <stddef.h>
#include <stdint.h>

// Variants contrast LPS/next-table construction, search loops, matching modes, and DFA lowering.
void kmp_build_lps_while(const uint8_t *pat, size_t m, size_t *lps) {
  if (m == 0)
    return;
  lps[0] = 0;
  size_t j = 0;
  for (size_t i = 1; i < m; ++i) {
    while (j > 0 && pat[i] != pat[j])
      j = lps[j - 1];
    if (pat[i] == pat[j])
      ++j;
    lps[i] = j;
  }
}

void kmp_build_lps_strict(const uint8_t *pat, size_t m, size_t *lps) {
  if (m == 0)
    return;
  lps[0] = 0;
  size_t j = 0;
  for (size_t i = 1; i < m; ++i) {
    while (j > 0 && pat[i] != pat[j])
      j = lps[j - 1];
    if (pat[i] == pat[j])
      ++j;
    if (i + 1 < m && pat[i + 1] == pat[j])
      lps[i] = j > 0 ? lps[j - 1] : 0;
    else
      lps[i] = j;
  }
}

void kmp_build_next_sentinel(const uint8_t *pat, size_t m, int32_t *next) {
  if (m == 0)
    return;
  next[0] = -1;
  int32_t j = -1;
  for (size_t i = 1; i < m; ++i) {
    while (j >= 0 && pat[i - 1] != pat[(size_t)j])
      j = next[(size_t)j];
    ++j;
    next[i] = (pat[i] == pat[(size_t)j]) ? next[(size_t)j] : j;
  }
}

size_t kmp_find_first_index(const uint8_t *text, size_t n,
                            const uint8_t *pat, size_t m,
                            const size_t *lps) {
  if (m == 0)
    return 0;
  size_t j = 0;
  for (size_t i = 0; i < n; ++i) {
    while (j > 0 && text[i] != pat[j])
      j = lps[j - 1];
    if (text[i] == pat[j]) {
      ++j;
      if (j == m)
        return i + 1 - m;
    }
  }
  return n;
}

size_t kmp_find_first_pointer(const uint8_t *text, size_t n,
                              const uint8_t *pat, size_t m,
                              const size_t *lps) {
  if (m == 0)
    return 0;
  const uint8_t *end = text + n;
  size_t j = 0;
  for (const uint8_t *p = text; p != end; ++p) {
    while (j > 0 && *p != pat[j])
      j = lps[j - 1];
    if (*p == pat[j]) {
      ++j;
      if (j == m)
        return (size_t)(p - text) + 1 - m;
    }
  }
  return n;
}

size_t kmp_find_first_while(const uint8_t *text, size_t n,
                            const uint8_t *pat, size_t m,
                            const int32_t *next) {
  if (m == 0)
    return 0;
  size_t i = 0;
  int32_t j = 0;
  while (i < n) {
    if (j < 0 || text[i] == pat[(size_t)j]) {
      ++i;
      ++j;
      if ((size_t)j == m)
        return i - m;
    } else {
      j = next[(size_t)j];
    }
  }
  return n;
}

size_t kmp_count_overlapping(const uint8_t *text, size_t n,
                             const uint8_t *pat, size_t m,
                             const size_t *lps) {
  if (m == 0)
    return 0;
  size_t count = 0;
  size_t j = 0;
  for (size_t i = 0; i < n; ++i) {
    while (j > 0 && text[i] != pat[j])
      j = lps[j - 1];
    if (text[i] == pat[j]) {
      ++j;
      if (j == m) {
        ++count;
        j = lps[j - 1];
      }
    }
  }
  return count;
}

size_t kmp_count_nonoverlapping(const uint8_t *text, size_t n,
                                const uint8_t *pat, size_t m,
                                const size_t *lps) {
  if (m == 0)
    return 0;
  size_t count = 0;
  size_t j = 0;
  for (size_t i = 0; i < n; ++i) {
    while (j > 0 && text[i] != pat[j])
      j = lps[j - 1];
    if (text[i] == pat[j]) {
      ++j;
      if (j == m) {
        ++count;
        j = 0;
      }
    }
  }
  return count;
}

size_t kmp_find_last_index(const uint8_t *text, size_t n,
                           const uint8_t *pat, size_t m,
                           const size_t *lps) {
  if (m == 0)
    return 0;
  size_t last = n;
  size_t j = 0;
  for (size_t i = 0; i < n; ++i) {
    while (j > 0 && text[i] != pat[j])
      j = lps[j - 1];
    if (text[i] == pat[j]) {
      ++j;
      if (j == m) {
        last = i + 1 - m;
        j = lps[j - 1];
      }
    }
  }
  return last;
}

size_t kmp_find_case_folded(const uint8_t *text, size_t n,
                            const uint8_t *pat, size_t m,
                            const size_t *lps) {
  if (m == 0)
    return 0;
  size_t j = 0;
  for (size_t i = 0; i < n; ++i) {
    uint8_t tc = text[i];
    if (tc >= 'A' && tc <= 'Z')
      tc = (uint8_t)(tc + ('a' - 'A'));
    while (j > 0 && tc != pat[j])
      j = lps[j - 1];
    if (tc == pat[j]) {
      ++j;
      if (j == m)
        return i + 1 - m;
    }
  }
  return n;
}

size_t kmp_shortest_period(const uint8_t *pat, size_t m, size_t *lps) {
  if (m == 0)
    return 0;
  kmp_build_lps_while(pat, m, lps);
  size_t p = m - lps[m - 1];
  return (m % p == 0) ? p : m;
}

size_t kmp_automaton_count(const uint8_t *text, size_t n,
                           const uint8_t *pat, size_t m,
                           uint8_t *dfa, size_t alpha) {
  if (m == 0 || alpha == 0)
    return 0;
  for (size_t c = 0; c < alpha; ++c)
    dfa[c] = (c == (size_t)(pat[0] - 'a')) ? 1u : 0u;
  size_t x = 0;
  for (size_t j = 1; j < m; ++j) {
    for (size_t c = 0; c < alpha; ++c)
      dfa[j * alpha + c] = dfa[x * alpha + c];
    size_t pc = (size_t)(pat[j] - 'a') % alpha;
    dfa[j * alpha + pc] = (uint8_t)(j + 1);
    x = dfa[x * alpha + pc];
  }
  size_t state = 0;
  size_t count = 0;
  for (size_t i = 0; i < n; ++i) {
    uint8_t ch = text[i];
    if (ch >= 'A' && ch <= 'Z')
      ch = (uint8_t)(ch + ('a' - 'A'));
    size_t c = (ch >= 'a' && ch < (uint8_t)('a' + alpha))
                   ? (size_t)(ch - 'a')
                   : 0u;
    state = dfa[state * alpha + c];
    if (state == m) {
      ++count;
      state = x;
    }
  }
  return count;
}

int main(int argc, char **argv) {
  uint8_t text[64];
  uint8_t pat[4];
  size_t lps[4];
  size_t lps_strict[4];
  int32_t next[4];
  uint8_t dfa[4 * 8];
  unsigned seed = (unsigned)argc + (unsigned)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 64; ++i) {
    uint8_t ch = (uint8_t)('a' + ((i * 3u + seed) & 7u));
    if ((i & 7u) == 0u)
      ch = (uint8_t)(ch - ('a' - 'A'));
    text[i] = ch;
  }
  for (size_t i = 0; i < 4; ++i)
    pat[i] = (uint8_t)('a' + ((i + seed) & 3u));
  text[20] = pat[0];
  text[21] = pat[1];
  text[22] = pat[2];
  text[23] = pat[3];

  kmp_build_lps_while(pat, 4, lps);
  kmp_build_lps_strict(pat, 4, lps_strict);
  kmp_build_next_sentinel(pat, 4, next);

  size_t acc = 0;
  acc += kmp_find_first_index(text, 64, pat, 4, lps);
  acc += kmp_find_first_pointer(text, 64, pat, 4, lps_strict);
  acc += kmp_find_first_while(text, 64, pat, 4, next);
  acc += kmp_count_overlapping(text, 64, pat, 4, lps);
  acc += kmp_count_nonoverlapping(text, 64, pat, 4, lps);
  acc += kmp_find_last_index(text, 64, pat, 4, lps);
  acc += kmp_find_case_folded(text, 64, pat, 4, lps);
  acc += kmp_shortest_period(pat, 4, lps);
  acc += kmp_automaton_count(text, 64, pat, 4, dfa, 8);
  acc += lps[3] + lps_strict[3] + (size_t)(next[3] + 1);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
