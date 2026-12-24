#include <stddef.h>
#include <stdint.h>

// Variants contrast Shift-And vs Shift-Or, pointer walks, wildcards, and fuzzy edit masks.
void bitap_build_mask_and(const uint8_t *pat, size_t m, uint64_t mask[256]) {
  for (size_t i = 0; i < 256; ++i)
    mask[i] = 0;
  for (size_t i = 0; i < m; ++i)
    mask[pat[i]] |= (1ULL << i);
}

void bitap_build_mask_or(const uint8_t *pat, size_t m, uint64_t mask[256]) {
  for (size_t i = 0; i < 256; ++i)
    mask[i] = UINT64_MAX;
  for (size_t i = 0; i < m; ++i)
    mask[pat[i]] &= ~(1ULL << i);
}

size_t bitap_find_shift_and(const uint8_t *text, size_t n,
                            const uint8_t *pat, size_t m) {
  if (m == 0)
    return 0;
  if (m > 64)
    return n;
  uint64_t mask[256];
  bitap_build_mask_and(pat, m, mask);
  uint64_t state = 0;
  uint64_t match_bit = 1ULL << (m - 1);
  for (size_t i = 0; i < n; ++i) {
    state = ((state << 1) | 1ULL) & mask[text[i]];
    if ((state & match_bit) != 0)
      return i + 1 - m;
  }
  return n;
}

size_t bitap_find_shift_or(const uint8_t *text, size_t n,
                           const uint8_t *pat, size_t m) {
  if (m == 0)
    return 0;
  if (m > 64)
    return n;
  uint64_t mask[256];
  bitap_build_mask_or(pat, m, mask);
  uint64_t state = UINT64_MAX;
  uint64_t match_bit = 1ULL << (m - 1);
  for (size_t i = 0; i < n; ++i) {
    state = (state << 1) | mask[text[i]];
    if ((state & match_bit) == 0)
      return i + 1 - m;
  }
  return n;
}

size_t bitap_count_shift_or(const uint8_t *text, size_t n,
                            const uint8_t *pat, size_t m) {
  if (m == 0 || m > 64)
    return 0;
  uint64_t mask[256];
  bitap_build_mask_or(pat, m, mask);
  uint64_t state = UINT64_MAX;
  uint64_t match_bit = 1ULL << (m - 1);
  size_t count = 0;
  for (size_t i = 0; i < n; ++i) {
    state = (state << 1) | mask[text[i]];
    if ((state & match_bit) == 0)
      ++count;
  }
  return count;
}

size_t bitap_find_shift_or_ptr(const uint8_t *text, size_t n,
                               const uint8_t *pat, size_t m) {
  if (m == 0)
    return 0;
  if (m > 64)
    return n;
  uint64_t mask[256];
  bitap_build_mask_or(pat, m, mask);
  uint64_t state = UINT64_MAX;
  uint64_t match_bit = 1ULL << (m - 1);
  const uint8_t *end = text + n;
  for (const uint8_t *p = text; p != end; ++p) {
    state = (state << 1) | mask[*p];
    if ((state & match_bit) == 0)
      return (size_t)(p - text) + 1 - m;
  }
  return n;
}

size_t bitap_find_case_folded(const uint8_t *text, size_t n,
                              const uint8_t *pat, size_t m) {
  if (m == 0)
    return 0;
  if (m > 64)
    return n;
  uint64_t mask[256];
  for (size_t i = 0; i < 256; ++i)
    mask[i] = UINT64_MAX;
  for (size_t i = 0; i < m; ++i) {
    uint8_t ch = pat[i];
    if (ch >= 'A' && ch <= 'Z')
      ch = (uint8_t)(ch + ('a' - 'A'));
    mask[ch] &= ~(1ULL << i);
    if (ch >= 'a' && ch <= 'z')
      mask[(uint8_t)(ch - ('a' - 'A'))] &= ~(1ULL << i);
  }
  uint64_t state = UINT64_MAX;
  uint64_t match_bit = 1ULL << (m - 1);
  for (size_t i = 0; i < n; ++i) {
    state = (state << 1) | mask[text[i]];
    if ((state & match_bit) == 0)
      return i + 1 - m;
  }
  return n;
}

size_t bitap_find_wildcard_q(const uint8_t *text, size_t n,
                             const uint8_t *pat, size_t m) {
  if (m == 0)
    return 0;
  if (m > 64)
    return n;
  uint64_t mask[256];
  for (size_t i = 0; i < 256; ++i)
    mask[i] = UINT64_MAX;
  for (size_t i = 0; i < m; ++i) {
    uint64_t bit = ~(1ULL << i);
    if (pat[i] == '?') {
      for (size_t c = 0; c < 256; ++c)
        mask[c] &= bit;
    } else {
      mask[pat[i]] &= bit;
    }
  }
  uint64_t state = UINT64_MAX;
  uint64_t match_bit = 1ULL << (m - 1);
  for (size_t i = 0; i < n; ++i) {
    state = (state << 1) | mask[text[i]];
    if ((state & match_bit) == 0)
      return i + 1 - m;
  }
  return n;
}

size_t bitap_find_digit_class(const uint8_t *text, size_t n,
                              const uint8_t *pat, size_t m) {
  if (m == 0)
    return 0;
  if (m > 64)
    return n;
  uint64_t mask[256];
  for (size_t i = 0; i < 256; ++i)
    mask[i] = UINT64_MAX;
  for (size_t i = 0; i < m; ++i) {
    uint64_t bit = ~(1ULL << i);
    if (pat[i] == '#') {
      for (size_t d = '0'; d <= '9'; ++d)
        mask[d] &= bit;
    } else {
      mask[pat[i]] &= bit;
    }
  }
  uint64_t state = UINT64_MAX;
  uint64_t match_bit = 1ULL << (m - 1);
  for (size_t i = 0; i < n; ++i) {
    state = (state << 1) | mask[text[i]];
    if ((state & match_bit) == 0)
      return i + 1 - m;
  }
  return n;
}

size_t bitap_find_fuzzy_sub(const uint8_t *text, size_t n,
                            const uint8_t *pat, size_t m, size_t k) {
  if (m == 0)
    return 0;
  if (m > 64 || k > 8)
    return n;
  uint64_t mask[256];
  bitap_build_mask_or(pat, m, mask);
  uint64_t r[9];
  for (size_t d = 0; d <= k; ++d)
    r[d] = UINT64_MAX;
  uint64_t match_bit = 1ULL << (m - 1);
  for (size_t i = 0; i < n; ++i) {
    uint64_t prev = r[0];
    uint64_t cm = mask[text[i]];
    r[0] = (r[0] << 1) | cm;
    for (size_t d = 1; d <= k; ++d) {
      uint64_t tmp = r[d];
      r[d] = ((r[d] << 1) | cm) & (prev << 1);
      prev = tmp;
    }
    if ((r[k] & match_bit) == 0)
      return (i + 1 >= m) ? (i + 1 - m) : 0;
  }
  return n;
}

size_t bitap_find_fuzzy_edit(const uint8_t *text, size_t n,
                             const uint8_t *pat, size_t m, size_t k) {
  if (m == 0)
    return 0;
  if (m > 64 || k > 8)
    return n;
  uint64_t mask[256];
  bitap_build_mask_or(pat, m, mask);
  uint64_t r[9];
  for (size_t d = 0; d <= k; ++d)
    r[d] = UINT64_MAX << d;
  uint64_t match_bit = 1ULL << (m - 1);
  for (size_t i = 0; i < n; ++i) {
    uint64_t prev_old = r[0];
    uint64_t cm = mask[text[i]];
    r[0] = (r[0] << 1) | cm;
    for (size_t d = 1; d <= k; ++d) {
      uint64_t cur_old = r[d];
      uint64_t exact = (cur_old << 1) | cm;
      uint64_t ins_sub = (prev_old << 1) & prev_old;
      uint64_t del = r[d - 1] << 1;
      r[d] = exact & ins_sub & del;
      prev_old = cur_old;
    }
    if ((r[k] & match_bit) == 0)
      return i;
  }
  return n;
}

size_t bitap_find_fuzzy_k1(const uint8_t *text, size_t n,
                           const uint8_t *pat, size_t m) {
  if (m == 0)
    return 0;
  if (m > 64)
    return n;
  uint64_t mask[256];
  bitap_build_mask_or(pat, m, mask);
  uint64_t r0 = UINT64_MAX;
  uint64_t r1 = UINT64_MAX << 1;
  uint64_t match_bit = 1ULL << (m - 1);
  for (size_t i = 0; i < n; ++i) {
    uint64_t old0 = r0;
    uint64_t cm = mask[text[i]];
    r0 = (r0 << 1) | cm;
    r1 = ((r1 << 1) | cm) & (old0 << 1) & old0 & (r0 << 1);
    if ((r1 & match_bit) == 0)
      return i;
  }
  return n;
}

int main(int argc, char **argv) {
  uint8_t text[64];
  uint8_t pat[6];
  uint8_t pat_q[6];
  uint8_t pat_d[6];
  unsigned seed = (unsigned)argc + (unsigned)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 64; ++i) {
    uint8_t ch = (uint8_t)('a' + ((i * 5u + seed) & 15u));
    if ((i & 7u) == 0u)
      ch = (uint8_t)(ch - ('a' - 'A'));
    text[i] = ch;
  }
  for (size_t i = 0; i < 6; ++i) {
    pat[i] = (uint8_t)('a' + ((i * 3u + seed) & 15u));
    pat_q[i] = pat[i];
    pat_d[i] = pat[i];
  }
  pat_q[2] = '?';
  pat_d[3] = '#';
  text[22] = pat[0];
  text[23] = pat[1];
  text[24] = pat[2];
  text[25] = '5';
  text[26] = pat[4];
  text[27] = pat[5];

  size_t acc = 0;
  acc += bitap_find_shift_and(text, 64, pat, 6);
  acc += bitap_find_shift_or(text, 64, pat, 6);
  acc += bitap_count_shift_or(text, 64, pat, 6);
  acc += bitap_find_shift_or_ptr(text, 64, pat, 6);
  acc += bitap_find_case_folded(text, 64, pat, 6);
  acc += bitap_find_wildcard_q(text, 64, pat_q, 6);
  acc += bitap_find_digit_class(text, 64, pat_d, 6);
  acc += bitap_find_fuzzy_sub(text, 64, pat, 6, 1);
  acc += bitap_find_fuzzy_edit(text, 64, pat, 6, 2);
  acc += bitap_find_fuzzy_k1(text, 64, pat, 6);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
