#include <stddef.h>
#include <stdint.h>

// Variants contrast modular, wrapping, Mersenne-31, XOR, and double rolling hashes.
uint64_t rk_hash_mod_prime(const uint8_t *s, size_t len, uint64_t base,
                           uint64_t mod) {
  uint64_t h = 0;
  for (size_t i = 0; i < len; ++i)
    h = (h * base + s[i]) % mod;
  return h;
}

uint64_t rk_hash_wrapping_u64(const uint8_t *s, size_t len, uint64_t base) {
  uint64_t h = 0;
  for (size_t i = 0; i < len; ++i)
    h = h * base + s[i];
  return h;
}

uint32_t rk_mersenne31_fold(uint64_t x) {
  const uint32_t mod = 0x7fffffffu;
  uint64_t s = (x & mod) + (x >> 31);
  s = (s & mod) + (s >> 31);
  return (s == mod) ? 0u : (uint32_t)s;
}

uint32_t rk_hash_mersenne31(const uint8_t *s, size_t len, uint32_t base) {
  uint32_t h = 0;
  for (size_t i = 0; i < len; ++i)
    h = rk_mersenne31_fold((uint64_t)h * base + s[i]);
  return h;
}

size_t rk_find_first_mod(const uint8_t *text, size_t n,
                         const uint8_t *pat, size_t m) {
  if (m == 0)
    return 0;
  if (m > n)
    return n;
  const uint64_t base = 257u;
  const uint64_t mod = 1000000007u;
  uint64_t pow_b = 1;
  for (size_t i = 1; i < m; ++i)
    pow_b = (pow_b * base) % mod;
  uint64_t ph = rk_hash_mod_prime(pat, m, base, mod);
  uint64_t th = rk_hash_mod_prime(text, m, base, mod);
  for (size_t i = 0; i <= n - m; ++i) {
    if (th == ph) {
      size_t j = 0;
      while (j < m && text[i + j] == pat[j])
        ++j;
      if (j == m)
        return i;
    }
    if (i < n - m) {
      uint64_t lead = ((uint64_t)text[i] * pow_b) % mod;
      th = (th + mod - lead) % mod;
      th = (th * base + text[i + m]) % mod;
    }
  }
  return n;
}

size_t rk_find_first_wrap(const uint8_t *text, size_t n,
                          const uint8_t *pat, size_t m) {
  if (m == 0)
    return 0;
  if (m > n)
    return n;
  const uint64_t base = 1315423911u;
  uint64_t pow_b = 1;
  for (size_t i = 1; i < m; ++i)
    pow_b *= base;
  uint64_t ph = rk_hash_wrapping_u64(pat, m, base);
  uint64_t th = rk_hash_wrapping_u64(text, m, base);
  for (size_t i = 0; i <= n - m; ++i) {
    if (th == ph) {
      size_t j = 0;
      while (j < m && text[i + j] == pat[j])
        ++j;
      if (j == m)
        return i;
    }
    if (i < n - m)
      th = (th - (uint64_t)text[i] * pow_b) * base + text[i + m];
  }
  return n;
}

size_t rk_find_first_mersenne(const uint8_t *text, size_t n,
                              const uint8_t *pat, size_t m) {
  if (m == 0)
    return 0;
  if (m > n)
    return n;
  const uint32_t base = 257u;
  const uint32_t mod = 0x7fffffffu;
  uint32_t pow_b = 1;
  for (size_t i = 1; i < m; ++i)
    pow_b = rk_mersenne31_fold((uint64_t)pow_b * base);
  uint32_t ph = rk_hash_mersenne31(pat, m, base);
  uint32_t th = rk_hash_mersenne31(text, m, base);
  for (size_t i = 0; i <= n - m; ++i) {
    if (th == ph) {
      size_t j = 0;
      while (j < m && text[i + j] == pat[j])
        ++j;
      if (j == m)
        return i;
    }
    if (i < n - m) {
      uint32_t lead = rk_mersenne31_fold((uint64_t)text[i] * pow_b);
      uint32_t rem = (th >= lead) ? (th - lead) : (th + mod - lead);
      th = rk_mersenne31_fold((uint64_t)rem * base + text[i + m]);
    }
  }
  return n;
}

size_t rk_find_first_xor(const uint8_t *text, size_t n,
                         const uint8_t *pat, size_t m) {
  if (m == 0)
    return 0;
  if (m > n)
    return n;
  uint8_t px = 0;
  uint8_t tx = 0;
  for (size_t i = 0; i < m; ++i) {
    px ^= pat[i];
    tx ^= text[i];
  }
  for (size_t i = 0; i <= n - m; ++i) {
    if (tx == px) {
      size_t j = 0;
      while (j < m && text[i + j] == pat[j])
        ++j;
      if (j == m)
        return i;
    }
    if (i < n - m)
      tx ^= (uint8_t)(text[i] ^ text[i + m]);
  }
  return n;
}

size_t rk_count_matches_mod(const uint8_t *text, size_t n,
                            const uint8_t *pat, size_t m) {
  if (m == 0 || m > n)
    return 0;
  const uint64_t base = 257u;
  const uint64_t mod = 1000000007u;
  uint64_t pow_b = 1;
  for (size_t i = 1; i < m; ++i)
    pow_b = (pow_b * base) % mod;
  uint64_t ph = rk_hash_mod_prime(pat, m, base, mod);
  uint64_t th = rk_hash_mod_prime(text, m, base, mod);
  size_t count = 0;
  for (size_t i = 0; i <= n - m; ++i) {
    if (th == ph) {
      size_t j = 0;
      while (j < m && text[i + j] == pat[j])
        ++j;
      if (j == m)
        ++count;
    }
    if (i < n - m) {
      uint64_t lead = ((uint64_t)text[i] * pow_b) % mod;
      th = (th + mod - lead) % mod;
      th = (th * base + text[i + m]) % mod;
    }
  }
  return count;
}

size_t rk_count_nonoverlap_mod(const uint8_t *text, size_t n,
                               const uint8_t *pat, size_t m) {
  if (m == 0 || m > n)
    return 0;
  const uint64_t base = 257u;
  const uint64_t mod = 1000000007u;
  uint64_t pow_b = 1;
  for (size_t i = 1; i < m; ++i)
    pow_b = (pow_b * base) % mod;
  uint64_t ph = rk_hash_mod_prime(pat, m, base, mod);
  uint64_t th = rk_hash_mod_prime(text, m, base, mod);
  size_t count = 0;
  size_t i = 0;
  while (i <= n - m) {
    size_t matched = 0;
    if (th == ph) {
      size_t j = 0;
      while (j < m && text[i + j] == pat[j])
        ++j;
      matched = (j == m);
    }
    if (matched) {
      ++count;
      i += m;
      if (i <= n - m)
        th = rk_hash_mod_prime(text + i, m, base, mod);
    } else if (i < n - m) {
      uint64_t lead = ((uint64_t)text[i] * pow_b) % mod;
      th = (th + mod - lead) % mod;
      th = (th * base + text[i + m]) % mod;
      ++i;
    } else {
      break;
    }
  }
  return count;
}

size_t rk_count_double_hash(const uint8_t *text, size_t n,
                            const uint8_t *pat, size_t m) {
  if (m == 0 || m > n)
    return 0;
  const uint64_t b1 = 257u, m1 = 1000000007u;
  const uint64_t b2 = 313u, m2 = 1000000009u;
  uint64_t p1 = 1, p2 = 1;
  for (size_t i = 1; i < m; ++i) {
    p1 = (p1 * b1) % m1;
    p2 = (p2 * b2) % m2;
  }
  uint64_t ph1 = rk_hash_mod_prime(pat, m, b1, m1);
  uint64_t ph2 = rk_hash_mod_prime(pat, m, b2, m2);
  uint64_t th1 = rk_hash_mod_prime(text, m, b1, m1);
  uint64_t th2 = rk_hash_mod_prime(text, m, b2, m2);
  size_t count = 0;
  for (size_t i = 0; i <= n - m; ++i) {
    if (th1 == ph1 && th2 == ph2)
      ++count;
    if (i < n - m) {
      th1 = ((th1 + m1 - ((uint64_t)text[i] * p1) % m1) * b1 + text[i + m]) % m1;
      th2 = ((th2 + m2 - ((uint64_t)text[i] * p2) % m2) * b2 + text[i + m]) % m2;
    }
  }
  return count;
}

size_t rk_count_multi_equal_len(const uint8_t *text, size_t n,
                                const uint8_t *pats, size_t pat_count,
                                size_t m) {
  if (m == 0 || m > n || pat_count == 0 || pat_count > 16)
    return 0;
  const uint64_t base = 257u;
  const uint64_t mod = 1000000007u;
  uint64_t phs[16];
  for (size_t k = 0; k < pat_count; ++k)
    phs[k] = rk_hash_mod_prime(pats + k * m, m, base, mod);
  uint64_t pow_b = 1;
  for (size_t i = 1; i < m; ++i)
    pow_b = (pow_b * base) % mod;
  uint64_t th = rk_hash_mod_prime(text, m, base, mod);
  size_t count = 0;
  for (size_t i = 0; i <= n - m; ++i) {
    for (size_t k = 0; k < pat_count; ++k) {
      if (th == phs[k]) {
        const uint8_t *p = pats + k * m;
        size_t j = 0;
        while (j < m && text[i + j] == p[j])
          ++j;
        if (j == m)
          ++count;
      }
    }
    if (i < n - m) {
      uint64_t lead = ((uint64_t)text[i] * pow_b) % mod;
      th = (th + mod - lead) % mod;
      th = (th * base + text[i + m]) % mod;
    }
  }
  return count;
}

size_t rk_find_case_folded(const uint8_t *text, size_t n,
                           const uint8_t *pat, size_t m) {
  if (m == 0)
    return 0;
  if (m > n)
    return n;
  const uint64_t base = 131u;
  uint64_t pow_b = 1;
  for (size_t i = 1; i < m; ++i)
    pow_b *= base;
  uint64_t ph = 0, th = 0;
  for (size_t i = 0; i < m; ++i) {
    uint8_t pc = pat[i];
    uint8_t tc = text[i];
    if (pc >= 'A' && pc <= 'Z') pc = (uint8_t)(pc + ('a' - 'A'));
    if (tc >= 'A' && tc <= 'Z') tc = (uint8_t)(tc + ('a' - 'A'));
    ph = ph * base + pc;
    th = th * base + tc;
  }
  for (size_t i = 0; i <= n - m; ++i) {
    if (th == ph) {
      size_t j = 0;
      while (j < m) {
        uint8_t tc = text[i + j], pc = pat[j];
        if (tc >= 'A' && tc <= 'Z') tc = (uint8_t)(tc + ('a' - 'A'));
        if (pc >= 'A' && pc <= 'Z') pc = (uint8_t)(pc + ('a' - 'A'));
        if (tc != pc) break;
        ++j;
      }
      if (j == m)
        return i;
    }
    if (i < n - m) {
      uint8_t old_c = text[i], new_c = text[i + m];
      if (old_c >= 'A' && old_c <= 'Z') old_c = (uint8_t)(old_c + ('a' - 'A'));
      if (new_c >= 'A' && new_c <= 'Z') new_c = (uint8_t)(new_c + ('a' - 'A'));
      th = (th - (uint64_t)old_c * pow_b) * base + new_c;
    }
  }
  return n;
}

int main(int argc, char **argv) {
  uint8_t text[64];
  uint8_t pat[4];
  uint8_t pats[12];
  unsigned seed = (unsigned)argc + (unsigned)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 64; ++i) {
    uint8_t ch = (uint8_t)('a' + ((i * 5u + seed) & 7u));
    if ((i & 7u) == 0u)
      ch = (uint8_t)(ch - ('a' - 'A'));
    text[i] = ch;
  }
  for (size_t i = 0; i < 4; ++i)
    pat[i] = (uint8_t)('a' + ((i + seed) & 7u));
  text[24] = pat[0];
  text[25] = pat[1];
  text[26] = pat[2];
  text[27] = pat[3];
  for (size_t k = 0; k < 3; ++k) {
    for (size_t i = 0; i < 4; ++i)
      pats[k * 4 + i] = (uint8_t)('a' + ((k * 2u + i + seed) & 7u));
  }

  size_t acc = 0;
  acc += rk_find_first_mod(text, 64, pat, 4);
  acc += rk_find_first_wrap(text, 64, pat, 4);
  acc += rk_find_first_mersenne(text, 64, pat, 4);
  acc += rk_find_first_xor(text, 64, pat, 4);
  acc += rk_count_matches_mod(text, 64, pat, 4);
  acc += rk_count_nonoverlap_mod(text, 64, pat, 4);
  acc += rk_count_double_hash(text, 64, pat, 4);
  acc += rk_count_multi_equal_len(text, 64, pats, 3, 4);
  acc += rk_find_case_folded(text, 64, pat, 4);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
