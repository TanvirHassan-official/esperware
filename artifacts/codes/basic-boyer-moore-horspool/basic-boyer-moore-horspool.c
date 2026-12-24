#include <stddef.h>
#include <stdint.h>

// Variants contrast table width, scan direction, match counting, and Quick/Tuned shifts.
void bmh_build_shift_u8(const uint8_t *pat, size_t m, uint8_t table[256]) {
  uint8_t def = (uint8_t)(m > 255u ? 255u : m);
  for (size_t i = 0; i < 256; ++i)
    table[i] = def;
  if (m <= 1)
    return;
  for (size_t i = 0; i + 1 < m; ++i)
    table[pat[i]] = (uint8_t)(m - 1 - i);
}

void bmh_build_shift_size(const uint8_t *pat, size_t m, size_t table[256]) {
  for (size_t i = 0; i < 256; ++i)
    table[i] = m;
  if (m <= 1)
    return;
  for (size_t i = 0; i + 1 < m; ++i)
    table[pat[i]] = m - 1 - i;
}

size_t bmh_find_first_index(const uint8_t *text, size_t n,
                            const uint8_t *pat, size_t m) {
  if (m == 0)
    return 0;
  if (m > n)
    return n;
  size_t shift[256];
  bmh_build_shift_size(pat, m, shift);
  size_t pos = 0;
  while (pos <= n - m) {
    size_t j = m;
    while (j > 0 && text[pos + j - 1] == pat[j - 1])
      --j;
    if (j == 0)
      return pos;
    pos += shift[text[pos + m - 1]];
  }
  return n;
}

size_t bmh_find_first_pointer(const uint8_t *text, size_t n,
                              const uint8_t *pat, size_t m) {
  if (m == 0)
    return 0;
  if (m > n)
    return n;
  size_t shift[256];
  bmh_build_shift_size(pat, m, shift);
  const uint8_t *p = text;
  const uint8_t *limit = text + (n - m);
  while (p <= limit) {
    size_t j = m - 1;
    while (p[j] == pat[j]) {
      if (j == 0)
        return (size_t)(p - text);
      --j;
    }
    p += shift[p[m - 1]];
  }
  return n;
}

size_t bmh_find_first_u8_table(const uint8_t *text, size_t n,
                               const uint8_t *pat, size_t m) {
  if (m == 0)
    return 0;
  if (m > n || m > 255)
    return n;
  uint8_t shift[256];
  bmh_build_shift_u8(pat, m, shift);
  size_t pos = 0;
  while (pos <= n - m) {
    size_t j = m;
    while (j > 0 && text[pos + j - 1] == pat[j - 1])
      --j;
    if (j == 0)
      return pos;
    pos += shift[text[pos + m - 1]];
  }
  return n;
}

size_t bmh_find_last_index(const uint8_t *text, size_t n,
                           const uint8_t *pat, size_t m) {
  if (m == 0)
    return 0;
  if (m > n)
    return n;
  size_t shift[256];
  for (size_t i = 0; i < 256; ++i)
    shift[i] = m;
  for (size_t i = m - 1; i > 0; --i)
    shift[pat[i]] = i;
  size_t rem = n - m;
  for (;;) {
    size_t j = 0;
    while (j < m && text[rem + j] == pat[j])
      ++j;
    if (j == m)
      return rem;
    size_t step = shift[text[rem]];
    if (step > rem)
      break;
    rem -= step;
  }
  return n;
}

size_t bmh_count_overlapping(const uint8_t *text, size_t n,
                             const uint8_t *pat, size_t m) {
  if (m == 0 || m > n)
    return 0;
  size_t shift[256];
  bmh_build_shift_size(pat, m, shift);
  size_t count = 0;
  size_t pos = 0;
  while (pos <= n - m) {
    size_t j = m;
    while (j > 0 && text[pos + j - 1] == pat[j - 1])
      --j;
    if (j == 0)
      ++count;
    pos += shift[text[pos + m - 1]];
  }
  return count;
}

size_t bmh_count_nonoverlapping(const uint8_t *text, size_t n,
                                const uint8_t *pat, size_t m) {
  if (m == 0 || m > n)
    return 0;
  size_t shift[256];
  bmh_build_shift_size(pat, m, shift);
  size_t count = 0;
  size_t pos = 0;
  while (pos <= n - m) {
    size_t j = m;
    while (j > 0 && text[pos + j - 1] == pat[j - 1])
      --j;
    if (j == 0) {
      ++count;
      pos += m;
    } else {
      pos += shift[text[pos + m - 1]];
    }
  }
  return count;
}

size_t bmh_find_sunday_quick(const uint8_t *text, size_t n,
                             const uint8_t *pat, size_t m) {
  if (m == 0)
    return 0;
  if (m > n)
    return n;
  size_t shift[256];
  for (size_t i = 0; i < 256; ++i)
    shift[i] = m + 1;
  for (size_t i = 0; i < m; ++i)
    shift[pat[i]] = m - i;
  size_t pos = 0;
  while (pos <= n - m) {
    size_t j = 0;
    while (j < m && text[pos + j] == pat[j])
      ++j;
    if (j == m)
      return pos;
    if (pos + m >= n)
      break;
    pos += shift[text[pos + m]];
  }
  return n;
}

size_t bmh_find_tuned_skip(const uint8_t *text, size_t n,
                           const uint8_t *pat, size_t m) {
  if (m == 0)
    return 0;
  if (m > n)
    return n;
  size_t shift[256];
  bmh_build_shift_size(pat, m, shift);
  uint8_t last = pat[m - 1];
  size_t md2 = shift[last];
  shift[last] = 0;
  size_t pos = 0;
  while (pos <= n - m) {
    size_t step = shift[text[pos + m - 1]];
    if (step != 0) {
      pos += step;
      continue;
    }
    size_t j = m - 1;
    while (j > 0 && text[pos + j - 1] == pat[j - 1])
      --j;
    if (j == 0)
      return pos;
    pos += md2;
  }
  return n;
}

size_t bmh_find_case_folded(const uint8_t *text, size_t n,
                            const uint8_t *pat, size_t m) {
  if (m == 0)
    return 0;
  if (m > n)
    return n;
  size_t shift[256];
  for (size_t i = 0; i < 256; ++i)
    shift[i] = m;
  for (size_t i = 0; i + 1 < m; ++i) {
    uint8_t ch = pat[i];
    if (ch >= 'A' && ch <= 'Z')
      ch = (uint8_t)(ch + ('a' - 'A'));
    shift[ch] = m - 1 - i;
  }
  size_t pos = 0;
  while (pos <= n - m) {
    size_t j = m;
    while (j > 0) {
      uint8_t tc = text[pos + j - 1];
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
      return pos;
    uint8_t lc = text[pos + m - 1];
    if (lc >= 'A' && lc <= 'Z')
      lc = (uint8_t)(lc + ('a' - 'A'));
    pos += shift[lc];
  }
  return n;
}

size_t bmh_find_unrolled2(const uint8_t *text, size_t n,
                          const uint8_t *pat, size_t m) {
  if (m == 0)
    return 0;
  if (m > n)
    return n;
  size_t shift[256];
  bmh_build_shift_size(pat, m, shift);
  size_t pos = 0;
  while (pos <= n - m) {
    size_t j = m;
    while (j >= 2 && text[pos + j - 1] == pat[j - 1] &&
           text[pos + j - 2] == pat[j - 2]) {
      j -= 2;
    }
    if (j == 1 && text[pos] == pat[0])
      --j;
    if (j == 0)
      return pos;
    pos += shift[text[pos + m - 1]];
  }
  return n;
}

int main(int argc, char **argv) {
  uint8_t text[64];
  uint8_t pat[5];
  uint8_t u8tab[256];
  size_t sztab[256];
  unsigned seed = (unsigned)argc + (unsigned)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 64; ++i)
    text[i] = (uint8_t)('a' + ((i * 5u + seed) & 15u));
  for (size_t i = 0; i < 5; ++i)
    pat[i] = (uint8_t)('a' + ((i * 3u + seed) & 15u));
  text[31] = pat[0];
  text[32] = pat[1];
  text[33] = pat[2];
  text[34] = pat[3];
  text[35] = pat[4];

  bmh_build_shift_u8(pat, 5, u8tab);
  bmh_build_shift_size(pat, 5, sztab);

  size_t acc = u8tab[pat[2]] + sztab[pat[2]];
  acc += bmh_find_first_index(text, 64, pat, 5);
  acc += bmh_find_first_pointer(text, 64, pat, 5);
  acc += bmh_find_first_u8_table(text, 64, pat, 5);
  acc += bmh_find_last_index(text, 64, pat, 5);
  acc += bmh_count_overlapping(text, 64, pat, 5);
  acc += bmh_count_nonoverlapping(text, 64, pat, 5);
  acc += bmh_find_sunday_quick(text, 64, pat, 5);
  acc += bmh_find_tuned_skip(text, 64, pat, 5);
  acc += bmh_find_case_folded(text, 64, pat, 5);
  acc += bmh_find_unrolled2(text, 64, pat, 5);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
