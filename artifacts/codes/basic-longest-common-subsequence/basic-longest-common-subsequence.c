#include <stddef.h>
#include <stdint.h>

// Variants contrast 2D table, rolling rows, diagonal scalar, branchless select,
// bit-parallel word DP, banded window, memoization, and reconstruction.
static uint32_t max_u32_branchless(uint32_t a, uint32_t b) {
  uint32_t mask = 0u - (uint32_t)(b > a);
  return a ^ ((a ^ b) & mask);
}

static uint32_t popcount_u64(uint64_t x) {
  uint32_t c = 0u;
  while (x != 0u) {
    x &= x - 1u;
    ++c;
  }
  return c;
}

uint32_t lcs_table_2d_index(const uint8_t *a, size_t m, const uint8_t *b,
                            size_t n) {
  uint32_t dp[65 * 65];
  size_t stride = n + 1u;
  for (size_t j = 0; j <= n; ++j)
    dp[j] = 0u;
  for (size_t i = 0; i < m; ++i) {
    dp[(i + 1u) * stride] = 0u;
    uint8_t ca = a[i];
    for (size_t j = 0; j < n; ++j) {
      if (ca == b[j]) {
        dp[(i + 1u) * stride + j + 1u] = dp[i * stride + j] + 1u;
      } else {
        uint32_t up = dp[i * stride + j + 1u];
        uint32_t left = dp[(i + 1u) * stride + j];
        dp[(i + 1u) * stride + j + 1u] = up > left ? up : left;
      }
    }
  }
  return dp[m * stride + n];
}

uint32_t lcs_table_2d_pointer(const uint8_t *a, size_t m, const uint8_t *b,
                              size_t n) {
  uint32_t dp[65 * 65];
  size_t stride = n + 1u;
  for (size_t j = 0; j <= n; ++j)
    dp[j] = 0u;
  for (size_t i = 0; i < m; ++i) {
    const uint32_t *prev = dp + i * stride;
    uint32_t *curr = dp + (i + 1u) * stride;
    *curr = 0u;
    uint8_t ca = a[i];
    for (size_t j = 0; j < n; ++j) {
      if (ca == b[j]) {
        curr[j + 1u] = prev[j] + 1u;
      } else {
        curr[j + 1u] = prev[j + 1u] > curr[j] ? prev[j + 1u] : curr[j];
      }
    }
  }
  return dp[m * stride + n];
}

uint32_t lcs_two_row_rolling(const uint8_t *a, size_t m, const uint8_t *b,
                             size_t n) {
  uint32_t buf_a[65];
  uint32_t buf_b[65];
  uint32_t *prev = buf_a;
  uint32_t *curr = buf_b;
  for (size_t j = 0; j <= n; ++j)
    prev[j] = 0u;
  for (size_t i = 0; i < m; ++i) {
    curr[0] = 0u;
    uint8_t ca = a[i];
    for (size_t j = 0; j < n; ++j) {
      if (ca == b[j])
        curr[j + 1u] = prev[j] + 1u;
      else
        curr[j + 1u] = prev[j + 1u] > curr[j] ? prev[j + 1u] : curr[j];
    }
    uint32_t *tmp = prev;
    prev = curr;
    curr = tmp;
  }
  return prev[n];
}

uint32_t lcs_single_row_diag(const uint8_t *a, size_t m, const uint8_t *b,
                             size_t n) {
  uint32_t dp[65];
  for (size_t j = 0; j <= n; ++j)
    dp[j] = 0u;
  for (size_t i = 0; i < m; ++i) {
    uint32_t prev_diag = 0u;
    uint8_t ca = a[i];
    for (size_t j = 0; j < n; ++j) {
      uint32_t saved = dp[j + 1u];
      if (ca == b[j]) {
        dp[j + 1u] = prev_diag + 1u;
      } else if (dp[j] > saved) {
        dp[j + 1u] = dp[j];
      }
      prev_diag = saved;
    }
  }
  return dp[n];
}

uint32_t lcs_branchless_update(const uint8_t *a, size_t m, const uint8_t *b,
                               size_t n) {
  uint32_t dp[65];
  for (size_t j = 0; j <= n; ++j)
    dp[j] = 0u;
  for (size_t i = 0; i < m; ++i) {
    uint32_t prev_diag = 0u;
    uint8_t ca = a[i];
    for (size_t j = 0; j < n; ++j) {
      uint32_t up = dp[j + 1u];
      uint32_t eq = (uint32_t)(ca == b[j]);
      uint32_t diag_val = prev_diag + 1u;
      uint32_t miss_val = max_u32_branchless(up, dp[j]);
      uint32_t mask = 0u - eq;
      dp[j + 1u] = miss_val ^ ((miss_val ^ diag_val) & mask);
      prev_diag = up;
    }
  }
  return dp[n];
}

uint32_t lcs_col_major_outer(const uint8_t *a, size_t m, const uint8_t *b,
                             size_t n) {
  uint32_t col[65];
  for (size_t i = 0; i <= m; ++i)
    col[i] = 0u;
  for (size_t j = 0; j < n; ++j) {
    uint32_t prev_diag = 0u;
    uint8_t cb = b[j];
    for (size_t i = 0; i < m; ++i) {
      uint32_t saved = col[i + 1u];
      if (a[i] == cb)
        col[i + 1u] = prev_diag + 1u;
      else if (col[i] > saved)
        col[i + 1u] = col[i];
      prev_diag = saved;
    }
  }
  return col[m];
}

// Crochemore-Iliopoulos-Pinzon: bit j of v is 1 iff dp[i][j+1] == dp[i][j].
uint32_t lcs_bit_parallel_64(const uint8_t *a, size_t m, const uint8_t *b,
                             size_t n) {
  uint64_t peq[256];
  for (size_t c = 0; c < 256u; ++c)
    peq[c] = 0u;
  for (size_t j = 0; j < n; ++j)
    peq[b[j]] |= (uint64_t)1u << j;
  uint64_t mask = n == 64u ? ~UINT64_C(0) : (((uint64_t)1u << n) - 1u);
  uint64_t v = mask;
  for (size_t i = 0; i < m; ++i) {
    uint64_t u = v & peq[a[i]];
    v = ((v + u) | (v - u)) & mask;
  }
  return popcount_u64((~v) & mask);
}

uint32_t lcs_reconstruct_hash(const uint8_t *a, size_t m, const uint8_t *b,
                              size_t n) {
  uint32_t dp[65 * 65];
  size_t stride = n + 1u;
  for (size_t j = 0; j <= n; ++j)
    dp[j] = 0u;
  for (size_t i = 0; i < m; ++i) {
    dp[(i + 1u) * stride] = 0u;
    for (size_t j = 0; j < n; ++j) {
      if (a[i] == b[j])
        dp[(i + 1u) * stride + j + 1u] = dp[i * stride + j] + 1u;
      else
        dp[(i + 1u) * stride + j + 1u] =
            max_u32_branchless(dp[i * stride + j + 1u],
                               dp[(i + 1u) * stride + j]);
    }
  }
  uint32_t hash = 2166136261u;
  size_t i = m;
  size_t j = n;
  while (i > 0u && j > 0u) {
    if (a[i - 1u] == b[j - 1u]) {
      hash = (hash ^ a[i - 1u]) * 16777619u;
      --i;
      --j;
    } else if (dp[(i - 1u) * stride + j] >= dp[i * stride + (j - 1u)]) {
      --i;
    } else {
      --j;
    }
  }
  return dp[m * stride + n] ^ hash;
}

static uint32_t lcs_memo_step(const uint8_t *a, size_t i, const uint8_t *b,
                              size_t j, size_t stride, uint32_t *memo) {
  if (i == 0u || j == 0u)
    return 0u;
  uint32_t *cell = &memo[i * stride + j];
  if (*cell != UINT32_MAX)
    return *cell;
  uint32_t res;
  if (a[i - 1u] == b[j - 1u]) {
    res = lcs_memo_step(a, i - 1u, b, j - 1u, stride, memo) + 1u;
  } else {
    uint32_t up = lcs_memo_step(a, i - 1u, b, j, stride, memo);
    uint32_t left = lcs_memo_step(a, i, b, j - 1u, stride, memo);
    res = up > left ? up : left;
  }
  *cell = res;
  return res;
}

uint32_t lcs_memo_recursive(const uint8_t *a, size_t m, const uint8_t *b,
                            size_t n) {
  uint32_t memo[65 * 65];
  size_t stride = n + 1u;
  for (size_t i = 0; i < (m + 1u) * stride; ++i)
    memo[i] = UINT32_MAX;
  return lcs_memo_step(a, m, b, n, stride, memo);
}

uint32_t lcs_banded_window(const uint8_t *a, size_t m, const uint8_t *b,
                           size_t n, size_t band) {
  uint32_t prev[65];
  uint32_t curr[65];
  for (size_t j = 0; j <= n; ++j) {
    prev[j] = 0u;
    curr[j] = 0u;
  }
  for (size_t i = 0; i < m; ++i) {
    size_t lo = i > band ? i - band : 0u;
    size_t hi = i + band < n ? i + band + 1u : n;
    for (size_t j = lo; j < hi; ++j) {
      if (a[i] == b[j])
        curr[j + 1u] = prev[j] + 1u;
      else
        curr[j + 1u] = prev[j + 1u] > curr[j] ? prev[j + 1u] : curr[j];
    }
    for (size_t j = lo; j <= hi; ++j)
      prev[j] = curr[j];
  }
  return prev[n];
}

static void lcs_row_scores(const uint8_t *a, size_t m, const uint8_t *b,
                           size_t n, int rev, uint32_t *out) {
  for (size_t j = 0; j <= n; ++j)
    out[j] = 0u;
  for (size_t i = 0; i < m; ++i) {
    uint8_t ca = rev ? a[m - 1u - i] : a[i];
    uint32_t prev_diag = 0u;
    for (size_t j = 0; j < n; ++j) {
      uint8_t cb = rev ? b[n - 1u - j] : b[j];
      uint32_t saved = out[j + 1u];
      if (ca == cb)
        out[j + 1u] = prev_diag + 1u;
      else if (out[j] > saved)
        out[j + 1u] = out[j];
      prev_diag = saved;
    }
  }
}

uint32_t lcs_hirschberg_midpoint_split(const uint8_t *a, size_t m,
                                       const uint8_t *b, size_t n) {
  uint32_t left[65];
  uint32_t right[65];
  size_t mid = m / 2u;
  lcs_row_scores(a, mid, b, n, 0, left);
  lcs_row_scores(a + mid, m - mid, b, n, 1, right);
  uint32_t best = 0u;
  for (size_t j = 0; j <= n; ++j) {
    uint32_t total = left[j] + right[n - j];
    if (total > best)
      best = total;
  }
  return best;
}

int main(int argc, char **argv) {
  uint8_t a[48];
  uint8_t b[48];
  uint32_t seed = (uint32_t)argc * 29u + (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 48u; ++i) {
    seed = seed * 1103515245u + 12345u;
    a[i] = (uint8_t)('a' + ((seed >> 16u) % 7u));
    seed = seed * 1103515245u + 12345u;
    b[i] = (uint8_t)('a' + ((seed >> 16u) % 7u));
  }
  uint32_t acc = 0u;
  acc += lcs_table_2d_index(a, 48u, b, 48u);
  acc += lcs_table_2d_pointer(a, 48u, b, 48u);
  acc += lcs_two_row_rolling(a, 48u, b, 48u);
  acc += lcs_single_row_diag(a, 48u, b, 48u);
  acc += lcs_branchless_update(a, 48u, b, 48u);
  acc += lcs_col_major_outer(a, 48u, b, 48u);
  acc += lcs_bit_parallel_64(a, 48u, b, 48u);
  acc += lcs_reconstruct_hash(a, 48u, b, 48u);
  acc += lcs_memo_recursive(a, 48u, b, 48u);
  acc += lcs_banded_window(a, 48u, b, 48u, 12u);
  acc += lcs_hirschberg_midpoint_split(a, 48u, b, 48u);
  return (int)((acc + (uint32_t)(argv[0][0] == 0)) & 0x7fu);
}
