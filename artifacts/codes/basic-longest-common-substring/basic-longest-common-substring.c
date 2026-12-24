#include <stddef.h>
#include <stdint.h>

// Variants contrast 2D table vs rolling rows, branchless reset, diagonal scan,
// column-major, k-mismatch window, rolling-hash binary search, memoization.
uint32_t lcsub_table_2d_index(const uint8_t *a, size_t m, const uint8_t *b,
                              size_t n) {
  uint32_t dp[49 * 49];
  size_t stride = n + 1u;
  uint32_t best = 0u;
  for (size_t j = 0; j <= n; ++j)
    dp[j] = 0u;
  for (size_t i = 0; i < m; ++i) {
    dp[(i + 1u) * stride] = 0u;
    uint8_t ca = a[i];
    for (size_t j = 0; j < n; ++j) {
      if (ca == b[j]) {
        uint32_t len = dp[i * stride + j] + 1u;
        dp[(i + 1u) * stride + j + 1u] = len;
        if (len > best)
          best = len;
      } else {
        dp[(i + 1u) * stride + j + 1u] = 0u;
      }
    }
  }
  return best;
}

uint32_t lcsub_table_2d_pointer(const uint8_t *a, size_t m, const uint8_t *b,
                                size_t n) {
  uint32_t dp[49 * 49];
  size_t stride = n + 1u;
  uint32_t best = 0u;
  for (size_t j = 0; j <= n; ++j)
    dp[j] = 0u;
  for (size_t i = 0; i < m; ++i) {
    const uint32_t *prev = dp + i * stride;
    uint32_t *curr = dp + (i + 1u) * stride;
    *curr++ = 0u;
    uint8_t ca = a[i];
    const uint8_t *bp = b;
    for (size_t j = 0; j < n; ++j) {
      uint32_t len = (ca == *bp++) ? (*prev + 1u) : 0u;
      *curr++ = len;
      ++prev;
      if (len > best)
        best = len;
    }
  }
  return best;
}

uint32_t lcsub_rolling_two_row(const uint8_t *a, size_t m, const uint8_t *b,
                               size_t n) {
  uint32_t buf_a[49];
  uint32_t buf_b[49];
  uint32_t *prev = buf_a;
  uint32_t *curr = buf_b;
  uint32_t best = 0u;
  for (size_t j = 0; j <= n; ++j)
    prev[j] = 0u;
  for (size_t i = 0; i < m; ++i) {
    curr[0] = 0u;
    uint8_t ca = a[i];
    for (size_t j = 0; j < n; ++j) {
      uint32_t len = (ca == b[j]) ? (prev[j] + 1u) : 0u;
      curr[j + 1u] = len;
      if (len > best)
        best = len;
    }
    uint32_t *tmp = prev;
    prev = curr;
    curr = tmp;
  }
  return best;
}

uint32_t lcsub_single_row_reverse(const uint8_t *a, size_t m, const uint8_t *b,
                                  size_t n) {
  uint32_t dp[49];
  uint32_t best = 0u;
  for (size_t j = 0; j <= n; ++j)
    dp[j] = 0u;
  for (size_t i = 0; i < m; ++i) {
    uint8_t ca = a[i];
    for (size_t j = n; j > 0u; --j) {
      if (ca == b[j - 1u]) {
        uint32_t len = dp[j - 1u] + 1u;
        dp[j] = len;
        if (len > best)
          best = len;
      } else {
        dp[j] = 0u;
      }
    }
  }
  return best;
}

uint32_t lcsub_branchless_update(const uint8_t *a, size_t m, const uint8_t *b,
                                 size_t n) {
  uint32_t dp[49];
  uint32_t best = 0u;
  for (size_t j = 0; j <= n; ++j)
    dp[j] = 0u;
  for (size_t i = 0; i < m; ++i) {
    uint8_t ca = a[i];
    for (size_t j = n; j > 0u; --j) {
      uint32_t eq = (uint32_t)(ca == b[j - 1u]);
      uint32_t len = eq * (dp[j - 1u] + 1u);
      dp[j] = len;
      uint32_t gt = (uint32_t)(len > best);
      best += gt * (len - best);
    }
  }
  return best;
}

uint32_t lcsub_diagonal_scan(const uint8_t *a, size_t m, const uint8_t *b,
                             size_t n) {
  uint32_t best = 0u;
  for (size_t start_i = 0; start_i < m; ++start_i) {
    uint32_t run = 0u;
    for (size_t i = start_i, j = 0; i < m && j < n; ++i, ++j) {
      run = (a[i] == b[j]) ? (run + 1u) : 0u;
      if (run > best)
        best = run;
    }
  }
  for (size_t start_j = 1u; start_j < n; ++start_j) {
    uint32_t run = 0u;
    for (size_t i = 0, j = start_j; i < m && j < n; ++i, ++j) {
      run = (a[i] == b[j]) ? (run + 1u) : 0u;
      if (run > best)
        best = run;
    }
  }
  return best;
}

uint32_t lcsub_col_major_outer(const uint8_t *a, size_t m, const uint8_t *b,
                               size_t n) {
  uint32_t col[49];
  uint32_t best = 0u;
  for (size_t i = 0; i <= m; ++i)
    col[i] = 0u;
  for (size_t j = 0; j < n; ++j) {
    uint8_t cb = b[j];
    for (size_t i = m; i > 0u; --i) {
      uint32_t len = (a[i - 1u] == cb) ? (col[i - 1u] + 1u) : 0u;
      col[i] = len;
      if (len > best)
        best = len;
    }
  }
  return best;
}

uint32_t lcsub_reconstruct_end_hash(const uint8_t *a, size_t m,
                                    const uint8_t *b, size_t n) {
  uint32_t dp[49];
  uint32_t best = 0u;
  size_t best_end = 0u;
  for (size_t j = 0; j <= n; ++j)
    dp[j] = 0u;
  for (size_t i = 0; i < m; ++i) {
    uint8_t ca = a[i];
    for (size_t j = n; j > 0u; --j) {
      uint32_t len = (ca == b[j - 1u]) ? (dp[j - 1u] + 1u) : 0u;
      dp[j] = len;
      if (len > best) {
        best = len;
        best_end = i + 1u;
      }
    }
  }
  uint32_t h = best;
  for (size_t k = best_end - best; k < best_end; ++k)
    h = h * 31u + a[k];
  return h;
}

uint32_t lcsub_k_mismatch_window(const uint8_t *a, size_t m, const uint8_t *b,
                                 size_t n, uint32_t max_mis) {
  uint32_t best = 0u;
  for (size_t si = 0; si < m; ++si) {
    size_t l = 0u;
    uint32_t mis = 0u;
    for (size_t r = 0; si + r < m && r < n; ++r) {
      if (a[si + r] != b[r])
        ++mis;
      while (mis > max_mis) {
        if (a[si + l] != b[l])
          --mis;
        ++l;
      }
      uint32_t len = (uint32_t)(r - l + 1u);
      if (len > best)
        best = len;
    }
  }
  for (size_t sj = 1u; sj < n; ++sj) {
    size_t l = 0u;
    uint32_t mis = 0u;
    for (size_t r = 0; r < m && sj + r < n; ++r) {
      if (a[r] != b[sj + r])
        ++mis;
      while (mis > max_mis) {
        if (a[l] != b[sj + l])
          --mis;
        ++l;
      }
      uint32_t len = (uint32_t)(r - l + 1u);
      if (len > best)
        best = len;
    }
  }
  return best;
}

static int has_common_substr_len(const uint8_t *a, size_t m, const uint8_t *b,
                                 size_t n, size_t len) {
  if (len == 0u)
    return 1;
  if (len > m || len > n)
    return 0;
  const uint32_t base = 131u;
  uint32_t hashes[49];
  uint32_t pow_b = 1u;
  for (size_t i = 1u; i < len; ++i)
    pow_b *= base;
  uint32_t h = 0u;
  for (size_t i = 0; i < len; ++i)
    h = h * base + a[i];
  size_t acnt = m - len + 1u;
  hashes[0] = h;
  for (size_t i = 1u; i < acnt; ++i) {
    h = (h - a[i - 1u] * pow_b) * base + a[i + len - 1u];
    hashes[i] = h;
  }
  uint32_t hb = 0u;
  for (size_t i = 0; i < len; ++i)
    hb = hb * base + b[i];
  size_t bcnt = n - len + 1u;
  for (size_t j = 0; j < bcnt; ++j) {
    if (j > 0u)
      hb = (hb - b[j - 1u] * pow_b) * base + b[j + len - 1u];
    for (size_t i = 0; i < acnt; ++i) {
      if (hashes[i] == hb) {
        size_t k = 0;
        while (k < len && a[i + k] == b[j + k])
          ++k;
        if (k == len)
          return 1;
      }
    }
  }
  return 0;
}

uint32_t lcsub_rolling_hash_bsearch(const uint8_t *a, size_t m,
                                    const uint8_t *b, size_t n) {
  size_t lo = 0u;
  size_t hi = m < n ? m : n;
  while (lo < hi) {
    size_t mid = lo + (hi - lo + 1u) / 2u;
    if (has_common_substr_len(a, m, b, n, mid))
      lo = mid;
    else
      hi = mid - 1u;
  }
  return (uint32_t)lo;
}

static uint32_t lcsub_memo_step(const uint8_t *a, const uint8_t *b, size_t i,
                                size_t j, size_t stride, uint32_t *memo) {
  if (i == 0u || j == 0u)
    return 0u;
  uint32_t *cell = &memo[i * stride + j];
  if (*cell != UINT32_MAX)
    return *cell;
  if (a[i - 1u] == b[j - 1u])
    *cell = lcsub_memo_step(a, b, i - 1u, j - 1u, stride, memo) + 1u;
  else
    *cell = 0u;
  return *cell;
}

uint32_t lcsub_memo_recursive(const uint8_t *a, size_t m, const uint8_t *b,
                              size_t n) {
  uint32_t memo[49 * 49];
  size_t stride = n + 1u;
  for (size_t k = 0; k < (m + 1u) * stride; ++k)
    memo[k] = UINT32_MAX;
  uint32_t best = 0u;
  for (size_t i = 1u; i <= m; ++i) {
    for (size_t j = 1u; j <= n; ++j) {
      uint32_t val = lcsub_memo_step(a, b, i, j, stride, memo);
      if (val > best)
        best = val;
    }
  }
  return best;
}

int main(int argc, char **argv) {
  uint8_t a[40];
  uint8_t b[40];
  uint32_t seed = (uint32_t)argc * 43u + (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 40u; ++i) {
    seed = seed * 1103515245u + 12345u;
    a[i] = (uint8_t)((seed >> 16u) & 3u);
    seed = seed * 1103515245u + 12345u;
    b[i] = (uint8_t)((seed >> 16u) & 3u);
  }
  uint32_t acc = 0u;
  acc += lcsub_table_2d_index(a, 40u, b, 40u);
  acc += lcsub_table_2d_pointer(a, 40u, b, 40u);
  acc += lcsub_rolling_two_row(a, 40u, b, 40u);
  acc += lcsub_single_row_reverse(a, 40u, b, 40u);
  acc += lcsub_branchless_update(a, 40u, b, 40u);
  acc += lcsub_diagonal_scan(a, 40u, b, 40u);
  acc += lcsub_col_major_outer(a, 40u, b, 40u);
  acc += lcsub_reconstruct_end_hash(a, 40u, b, 40u);
  acc += lcsub_k_mismatch_window(a, 40u, b, 40u, 1u);
  acc += lcsub_rolling_hash_bsearch(a, 40u, b, 40u);
  acc += lcsub_memo_recursive(a, 40u, b, 40u);
  return (int)((acc + (uint32_t)(argv[0][0] == 0)) & 0x7fu);
}
