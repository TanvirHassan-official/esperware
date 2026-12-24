#include <stddef.h>
#include <stdint.h>

// Variants contrast direct SCS DP vs LCS identity, rolling rows, scalar diag,
// branchless min, column-major, banded window, memoization, reconstruction.
static uint32_t min_u32(uint32_t a, uint32_t b) { return a < b ? a : b; }

static uint32_t min_u32_branchless(uint32_t a, uint32_t b) {
  uint32_t mask = 0u - (uint32_t)(b < a);
  return a ^ ((a ^ b) & mask);
}

uint32_t scs_direct_table_2d(const uint8_t *a, size_t m, const uint8_t *b,
                             size_t n) {
  uint32_t dp[49 * 49];
  size_t stride = n + 1u;
  for (size_t j = 0; j <= n; ++j)
    dp[j] = (uint32_t)j;
  for (size_t i = 1u; i <= m; ++i) {
    dp[i * stride] = (uint32_t)i;
    uint8_t ca = a[i - 1u];
    for (size_t j = 1u; j <= n; ++j) {
      if (ca == b[j - 1u]) {
        dp[i * stride + j] = dp[(i - 1u) * stride + (j - 1u)] + 1u;
      } else {
        uint32_t up = dp[(i - 1u) * stride + j];
        uint32_t left = dp[i * stride + (j - 1u)];
        dp[i * stride + j] = min_u32(up, left) + 1u;
      }
    }
  }
  return dp[m * stride + n];
}

uint32_t scs_direct_pointer_walk(const uint8_t *a, size_t m, const uint8_t *b,
                                 size_t n) {
  uint32_t dp[49 * 49];
  size_t stride = n + 1u;
  for (size_t j = 0; j <= n; ++j)
    dp[j] = (uint32_t)j;
  for (size_t i = 0; i < m; ++i) {
    const uint32_t *prev = dp + i * stride;
    uint32_t *curr = dp + (i + 1u) * stride;
    *curr = (uint32_t)(i + 1u);
    uint8_t ca = a[i];
    const uint8_t *bp = b;
    for (size_t j = 0; j < n; ++j) {
      uint32_t diag = prev[j];
      uint32_t up = prev[j + 1u];
      uint32_t left = curr[j];
      uint32_t best = (ca == *bp++) ? diag : min_u32(up, left);
      curr[j + 1u] = best + 1u;
    }
  }
  return dp[m * stride + n];
}

uint32_t scs_two_row_rolling(const uint8_t *a, size_t m, const uint8_t *b,
                             size_t n) {
  uint32_t buf_a[49];
  uint32_t buf_b[49];
  uint32_t *prev = buf_a;
  uint32_t *curr = buf_b;
  for (size_t j = 0; j <= n; ++j)
    prev[j] = (uint32_t)j;
  for (size_t i = 0; i < m; ++i) {
    curr[0] = (uint32_t)(i + 1u);
    uint8_t ca = a[i];
    for (size_t j = 0; j < n; ++j) {
      if (ca == b[j])
        curr[j + 1u] = prev[j] + 1u;
      else
        curr[j + 1u] = min_u32(prev[j + 1u], curr[j]) + 1u;
    }
    uint32_t *tmp = prev;
    prev = curr;
    curr = tmp;
  }
  return prev[n];
}

uint32_t scs_single_row_diag(const uint8_t *a, size_t m, const uint8_t *b,
                             size_t n) {
  uint32_t dp[49];
  for (size_t j = 0; j <= n; ++j)
    dp[j] = (uint32_t)j;
  for (size_t i = 0; i < m; ++i) {
    uint32_t diag = dp[0];
    dp[0] = (uint32_t)(i + 1u);
    uint8_t ca = a[i];
    for (size_t j = 0; j < n; ++j) {
      uint32_t up = dp[j + 1u];
      uint32_t next = (ca == b[j]) ? (diag + 1u) : (min_u32(up, dp[j]) + 1u);
      diag = up;
      dp[j + 1u] = next;
    }
  }
  return dp[n];
}

uint32_t scs_branchless_min_update(const uint8_t *a, size_t m, const uint8_t *b,
                                   size_t n) {
  uint32_t dp[49];
  for (size_t j = 0; j <= n; ++j)
    dp[j] = (uint32_t)j;
  for (size_t i = 0; i < m; ++i) {
    uint32_t diag = dp[0];
    dp[0] = (uint32_t)(i + 1u);
    uint8_t ca = a[i];
    for (size_t j = 0; j < n; ++j) {
      uint32_t up = dp[j + 1u];
      uint32_t mval = min_u32_branchless(up, dp[j]);
      uint32_t eq_mask = 0u - (uint32_t)(ca == b[j]);
      uint32_t next = (mval ^ ((mval ^ diag) & eq_mask)) + 1u;
      diag = up;
      dp[j + 1u] = next;
    }
  }
  return dp[n];
}

uint32_t scs_via_lcs_identity(const uint8_t *a, size_t m, const uint8_t *b,
                              size_t n) {
  uint32_t dp[49];
  for (size_t j = 0; j <= n; ++j)
    dp[j] = 0u;
  for (size_t i = 0; i < m; ++i) {
    uint32_t diag = 0u;
    uint8_t ca = a[i];
    for (size_t j = 0; j < n; ++j) {
      uint32_t up = dp[j + 1u];
      uint32_t best = up > dp[j] ? up : dp[j];
      if (ca == b[j])
        best = diag + 1u;
      diag = up;
      dp[j + 1u] = best;
    }
  }
  return (uint32_t)(m + n) - dp[n];
}

uint32_t scs_col_major_outer(const uint8_t *a, size_t m, const uint8_t *b,
                             size_t n) {
  uint32_t col[49];
  for (size_t i = 0; i <= m; ++i)
    col[i] = (uint32_t)i;
  for (size_t j = 0; j < n; ++j) {
    uint32_t diag = col[0];
    col[0] = (uint32_t)(j + 1u);
    uint8_t cb = b[j];
    for (size_t i = 0; i < m; ++i) {
      uint32_t left = col[i + 1u];
      uint32_t next =
          (a[i] == cb) ? (diag + 1u) : (min_u32(left, col[i]) + 1u);
      diag = left;
      col[i + 1u] = next;
    }
  }
  return col[m];
}

uint32_t scs_banded_window(const uint8_t *a, size_t m, const uint8_t *b,
                           size_t n, size_t band) {
  const uint32_t inf = 1000000u;
  uint32_t dp[49 * 49];
  size_t stride = n + 1u;
  for (size_t i = 0; i <= m; ++i) {
    for (size_t j = 0; j <= n; ++j)
      dp[i * stride + j] = inf;
  }
  dp[0] = 0u;
  for (size_t j = 1u; j <= n && j <= band; ++j)
    dp[j] = (uint32_t)j;
  for (size_t i = 1u; i <= m; ++i) {
    if (i <= band)
      dp[i * stride] = (uint32_t)i;
    size_t lo = i > band ? i - band : 1u;
    size_t hi = i + band < n ? i + band : n;
    uint8_t ca = a[i - 1u];
    for (size_t j = lo; j <= hi; ++j) {
      if (ca == b[j - 1u])
        dp[i * stride + j] = dp[(i - 1u) * stride + (j - 1u)] + 1u;
      else
        dp[i * stride + j] =
            min_u32(dp[(i - 1u) * stride + j], dp[i * stride + (j - 1u)]) + 1u;
    }
  }
  return dp[m * stride + n];
}

uint32_t scs_reconstruct_hash(const uint8_t *a, size_t m, const uint8_t *b,
                              size_t n) {
  uint32_t dp[49 * 49];
  size_t stride = n + 1u;
  for (size_t j = 0; j <= n; ++j)
    dp[j] = (uint32_t)j;
  for (size_t i = 1u; i <= m; ++i) {
    dp[i * stride] = (uint32_t)i;
    for (size_t j = 1u; j <= n; ++j) {
      if (a[i - 1u] == b[j - 1u])
        dp[i * stride + j] = dp[(i - 1u) * stride + (j - 1u)] + 1u;
      else
        dp[i * stride + j] =
            min_u32(dp[(i - 1u) * stride + j], dp[i * stride + (j - 1u)]) + 1u;
    }
  }
  uint8_t rev[96];
  size_t len = 0u;
  size_t i = m;
  size_t j = n;
  while (i > 0u && j > 0u) {
    if (a[i - 1u] == b[j - 1u]) {
      rev[len++] = a[i - 1u];
      --i;
      --j;
    } else if (dp[(i - 1u) * stride + j] <= dp[i * stride + (j - 1u)]) {
      rev[len++] = a[i - 1u];
      --i;
    } else {
      rev[len++] = b[j - 1u];
      --j;
    }
  }
  while (i > 0u)
    rev[len++] = a[--i];
  while (j > 0u)
    rev[len++] = b[--j];
  uint32_t h = (uint32_t)len;
  for (size_t k = len; k > 0u; --k)
    h = h * 31u + rev[k - 1u];
  return h;
}

static uint32_t scs_memo_step(const uint8_t *a, const uint8_t *b, size_t i,
                              size_t j, size_t stride, uint32_t *memo) {
  if (i == 0u)
    return (uint32_t)j;
  if (j == 0u)
    return (uint32_t)i;
  uint32_t *cell = &memo[i * stride + j];
  if (*cell != UINT32_MAX)
    return *cell;
  if (a[i - 1u] == b[j - 1u]) {
    *cell = scs_memo_step(a, b, i - 1u, j - 1u, stride, memo) + 1u;
  } else {
    uint32_t take_a = scs_memo_step(a, b, i - 1u, j, stride, memo);
    uint32_t take_b = scs_memo_step(a, b, i, j - 1u, stride, memo);
    *cell = min_u32(take_a, take_b) + 1u;
  }
  return *cell;
}

uint32_t scs_memo_recursive(const uint8_t *a, size_t m, const uint8_t *b,
                            size_t n) {
  uint32_t memo[49 * 49];
  size_t stride = n + 1u;
  for (size_t k = 0; k < (m + 1u) * stride; ++k)
    memo[k] = UINT32_MAX;
  return scs_memo_step(a, b, m, n, stride, memo);
}

uint32_t scs_lex_min_reconstruct_hash(const uint8_t *a, size_t m,
                                      const uint8_t *b, size_t n) {
  uint32_t dp[49 * 49];
  size_t stride = n + 1u;
  for (size_t j = 0; j <= n; ++j)
    dp[j] = (uint32_t)j;
  for (size_t i = 1u; i <= m; ++i) {
    dp[i * stride] = (uint32_t)i;
    for (size_t j = 1u; j <= n; ++j) {
      if (a[i - 1u] == b[j - 1u])
        dp[i * stride + j] = dp[(i - 1u) * stride + (j - 1u)] + 1u;
      else
        dp[i * stride + j] =
            min_u32(dp[(i - 1u) * stride + j], dp[i * stride + (j - 1u)]) + 1u;
    }
  }
  uint8_t rev[96];
  size_t len = 0u;
  size_t i = m;
  size_t j = n;
  while (i > 0u && j > 0u) {
    if (a[i - 1u] == b[j - 1u]) {
      rev[len++] = a[--i];
      --j;
    } else {
      uint32_t up = dp[(i - 1u) * stride + j];
      uint32_t left = dp[i * stride + (j - 1u)];
      if (up < left || (up == left && a[i - 1u] <= b[j - 1u]))
        rev[len++] = a[--i];
      else
        rev[len++] = b[--j];
    }
  }
  while (i > 0u)
    rev[len++] = a[--i];
  while (j > 0u)
    rev[len++] = b[--j];
  uint32_t h = 2166136261u;
  for (size_t k = len; k > 0u; --k) {
    h ^= rev[k - 1u];
    h *= 16777619u;
  }
  return h;
}

int main(int argc, char **argv) {
  uint8_t a[36];
  uint8_t b[36];
  uint32_t seed = (uint32_t)argc * 53u + (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 36u; ++i) {
    seed = seed * 1103515245u + 12345u;
    a[i] = (uint8_t)((seed >> 16u) & 3u);
    seed = seed * 1103515245u + 12345u;
    b[i] = (uint8_t)((seed >> 16u) & 3u);
  }
  uint32_t acc = 0u;
  acc += scs_direct_table_2d(a, 36u, b, 36u);
  acc += scs_direct_pointer_walk(a, 36u, b, 36u);
  acc += scs_two_row_rolling(a, 36u, b, 36u);
  acc += scs_single_row_diag(a, 36u, b, 36u);
  acc += scs_branchless_min_update(a, 36u, b, 36u);
  acc += scs_via_lcs_identity(a, 36u, b, 36u);
  acc += scs_col_major_outer(a, 36u, b, 36u);
  acc += scs_banded_window(a, 36u, b, 36u, 8u);
  acc += scs_reconstruct_hash(a, 36u, b, 36u);
  acc += scs_memo_recursive(a, 36u, b, 36u);
  acc += scs_lex_min_reconstruct_hash(a, 36u, b, 36u);
  return (int)((acc + (uint32_t)(argv[0][0] == 0)) & 0x7fu);
}
