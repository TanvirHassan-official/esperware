#include <stddef.h>
#include <stdint.h>

// Variants contrast backtracking, greedy star bookmarks, DP layouts, bitsets, and escapes.
int wc_match_recursive(const uint8_t *text, size_t n,
                       const uint8_t *pat, size_t m) {
  if (m == 0)
    return n == 0;
  if (pat[0] == '*') {
    if (wc_match_recursive(text, n, pat + 1, m - 1))
      return 1;
    if (n > 0 && wc_match_recursive(text + 1, n - 1, pat, m))
      return 1;
    return 0;
  }
  if (n > 0 && (pat[0] == '?' || pat[0] == text[0]))
    return wc_match_recursive(text + 1, n - 1, pat + 1, m - 1);
  return 0;
}

int wc_match_two_pointer(const uint8_t *text, size_t n,
                         const uint8_t *pat, size_t m) {
  size_t ti = 0, pi = 0;
  size_t star_p = m;
  size_t star_t = 0;
  while (ti < n) {
    if (pi < m && (pat[pi] == '?' || pat[pi] == text[ti])) {
      ++ti;
      ++pi;
    } else if (pi < m && pat[pi] == '*') {
      star_p = pi++;
      star_t = ti;
    } else if (star_p < m) {
      pi = star_p + 1;
      ti = ++star_t;
    } else {
      return 0;
    }
  }
  while (pi < m && pat[pi] == '*')
    ++pi;
  return pi == m;
}

size_t wc_collapse_stars(const uint8_t *pat, size_t m, uint8_t *out) {
  size_t k = 0;
  for (size_t i = 0; i < m; ++i) {
    if (pat[i] == '*' && k > 0 && out[k - 1] == '*')
      continue;
    out[k++] = pat[i];
  }
  return k;
}

int wc_match_collapsed(const uint8_t *text, size_t n,
                       const uint8_t *pat, size_t m) {
  uint8_t buf[64];
  if (m > 64)
    return 0;
  size_t cm = wc_collapse_stars(pat, m, buf);
  return wc_match_two_pointer(text, n, buf, cm);
}

int wc_match_dp_table(const uint8_t *text, size_t n,
                      const uint8_t *pat, size_t m, uint8_t *dp) {
  size_t cols = m + 1;
  for (size_t i = 0; i <= n; ++i) {
    for (size_t j = 0; j <= m; ++j)
      dp[i * cols + j] = 0;
  }
  dp[0] = 1;
  for (size_t j = 1; j <= m; ++j) {
    if (pat[j - 1] == '*')
      dp[j] = dp[j - 1];
  }
  for (size_t i = 1; i <= n; ++i) {
    for (size_t j = 1; j <= m; ++j) {
      if (pat[j - 1] == '*')
        dp[i * cols + j] = (uint8_t)(dp[(i - 1) * cols + j] | dp[i * cols + j - 1]);
      else if (pat[j - 1] == '?' || pat[j - 1] == text[i - 1])
        dp[i * cols + j] = dp[(i - 1) * cols + j - 1];
    }
  }
  return dp[n * cols + m];
}

int wc_match_dp_rolling(const uint8_t *text, size_t n,
                        const uint8_t *pat, size_t m) {
  uint8_t row[65];
  if (m > 64)
    return 0;
  row[0] = 1;
  for (size_t j = 1; j <= m; ++j)
    row[j] = (pat[j - 1] == '*') ? row[j - 1] : 0u;
  for (size_t i = 1; i <= n; ++i) {
    uint8_t diag = row[0];
    row[0] = 0;
    for (size_t j = 1; j <= m; ++j) {
      uint8_t old = row[j];
      if (pat[j - 1] == '*')
        row[j] = (uint8_t)(row[j] | row[j - 1]);
      else if (pat[j - 1] == '?' || pat[j - 1] == text[i - 1])
        row[j] = diag;
      else
        row[j] = 0;
      diag = old;
    }
  }
  return row[m];
}

int wc_match_dp_bitset(const uint8_t *text, size_t n,
                       const uint8_t *pat, size_t m) {
  if (m >= 64)
    return 0;
  uint64_t states = 1ULL;
  for (size_t j = 0; j < m && pat[j] == '*'; ++j)
    states |= (1ULL << (j + 1));
  for (size_t i = 0; i < n; ++i) {
    uint64_t next = 0;
    uint8_t ch = text[i];
    for (size_t j = 0; j < m; ++j) {
      if ((states & (1ULL << j)) != 0) {
        if (pat[j] == '*')
          next |= (1ULL << j) | (1ULL << (j + 1));
        else if (pat[j] == '?' || pat[j] == ch)
          next |= (1ULL << (j + 1));
      }
    }
    if ((states & (1ULL << m)) != 0 && m > 0 && pat[m - 1] == '*')
      next |= (1ULL << m);
    for (size_t j = 0; j < m; ++j) {
      if ((next & (1ULL << j)) != 0 && pat[j] == '*')
        next |= (1ULL << (j + 1));
    }
    states = next;
  }
  return (states & (1ULL << m)) != 0;
}

int wc_match_prefix_suffix(const uint8_t *text, size_t n,
                           const uint8_t *pat, size_t m) {
  size_t l = 0;
  while (l < n && l < m && pat[l] != '*') {
    if (pat[l] != '?' && pat[l] != text[l])
      return 0;
    ++l;
  }
  size_t rn = n - l, rm = m - l;
  while (rn > 0 && rm > 0 && pat[l + rm - 1] != '*') {
    if (pat[l + rm - 1] != '?' && pat[l + rm - 1] != text[l + rn - 1])
      return 0;
    --rn;
    --rm;
  }
  return wc_match_two_pointer(text + l, rn, pat + l, rm);
}

int wc_match_case_folded(const uint8_t *text, size_t n,
                         const uint8_t *pat, size_t m) {
  size_t ti = 0, pi = 0, star_p = m, star_t = 0;
  while (ti < n) {
    uint8_t tc = text[ti];
    if (tc >= 'A' && tc <= 'Z') tc = (uint8_t)(tc + ('a' - 'A'));
    uint8_t pc = (pi < m) ? pat[pi] : 0u;
    if (pc >= 'A' && pc <= 'Z') pc = (uint8_t)(pc + ('a' - 'A'));
    if (pi < m && (pc == '?' || pc == tc)) {
      ++ti;
      ++pi;
    } else if (pi < m && pc == '*') {
      star_p = pi++;
      star_t = ti;
    } else if (star_p < m) {
      pi = star_p + 1;
      ti = ++star_t;
    } else {
      return 0;
    }
  }
  while (pi < m && pat[pi] == '*')
    ++pi;
  return pi == m;
}

int wc_match_explicit_stack(const uint8_t *text, size_t n,
                            const uint8_t *pat, size_t m) {
  uint8_t st_t[128];
  uint8_t st_p[128];
  size_t sp = 0;
  st_t[sp] = 0;
  st_p[sp] = 0;
  ++sp;
  while (sp > 0) {
    --sp;
    size_t ti = st_t[sp];
    size_t pi = st_p[sp];
    if (pi == m) {
      if (ti == n)
        return 1;
      continue;
    }
    if (pat[pi] == '*') {
      if (ti < n && sp < 128) {
        st_t[sp] = (uint8_t)(ti + 1);
        st_p[sp] = (uint8_t)pi;
        ++sp;
      }
      if (sp < 128) {
        st_t[sp] = (uint8_t)ti;
        st_p[sp] = (uint8_t)(pi + 1);
        ++sp;
      }
    } else if (ti < n && (pat[pi] == '?' || pat[pi] == text[ti])) {
      if (sp < 128) {
        st_t[sp] = (uint8_t)(ti + 1);
        st_p[sp] = (uint8_t)(pi + 1);
        ++sp;
      }
    }
  }
  return 0;
}

size_t wc_find_first_window(const uint8_t *text, size_t n,
                            const uint8_t *pat, size_t m) {
  for (size_t i = 0; i <= n; ++i) {
    for (size_t j = i; j <= n; ++j) {
      if (wc_match_two_pointer(text + i, j - i, pat, m))
        return i;
    }
  }
  return n + 1;
}

int wc_match_escaped(const uint8_t *text, size_t n,
                     const uint8_t *pat, size_t m) {
  size_t ti = 0, pi = 0, star_p = m, star_t = 0;
  while (ti < n) {
    if (pi < m && pat[pi] == '\\' && pi + 1 < m) {
      if (text[ti] == pat[pi + 1]) {
        ++ti;
        pi += 2;
        continue;
      }
    } else if (pi < m && pat[pi] == '*') {
      star_p = pi++;
      star_t = ti;
      continue;
    } else if (pi < m && (pat[pi] == '?' || pat[pi] == text[ti])) {
      ++ti;
      ++pi;
      continue;
    }
    if (star_p < m) {
      pi = star_p + 1;
      ti = ++star_t;
    } else {
      return 0;
    }
  }
  while (pi < m && pat[pi] == '*')
    ++pi;
  return pi == m;
}

int main(int argc, char **argv) {
  uint8_t text[24];
  uint8_t pat[10];
  uint8_t pat_esc[12];
  uint8_t dp[25 * 11];
  unsigned seed = (unsigned)argc + (unsigned)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 24; ++i)
    text[i] = (uint8_t)('a' + ((i * 3u + seed) & 7u));
  for (size_t i = 0; i < 10; ++i)
    pat[i] = text[i];
  pat[2] = '?';
  pat[4] = '*';
  pat[5] = '*';
  pat[6] = text[15];
  pat[7] = '*';
  pat[8] = text[22];
  pat[9] = text[23];
  for (size_t i = 0; i < 10; ++i)
    pat_esc[i] = pat[i];
  pat_esc[10] = '\\';
  pat_esc[11] = '*';
  text[23] = '*';

  int acc = 0;
  acc += wc_match_recursive(text, 16, pat, 6);
  acc += wc_match_two_pointer(text, 24, pat, 10);
  acc += wc_match_collapsed(text, 24, pat, 10);
  acc += wc_match_dp_table(text, 24, pat, 10, dp);
  acc += wc_match_dp_rolling(text, 24, pat, 10);
  acc += wc_match_dp_bitset(text, 24, pat, 10);
  acc += wc_match_prefix_suffix(text, 24, pat, 10);
  acc += wc_match_case_folded(text, 24, pat, 10);
  acc += wc_match_explicit_stack(text, 24, pat, 10);
  acc += (int)wc_find_first_window(text, 24, pat, 10);
  acc += wc_match_escaped(text, 24, pat_esc, 12);
  return (int)((unsigned)acc & 0x7fu) + (argv[0][0] == 0);
}
