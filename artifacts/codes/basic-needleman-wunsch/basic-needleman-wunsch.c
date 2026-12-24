#include <stddef.h>
#include <stdint.h>

// Variants contrast 2D table vs rolling rows, scalar diag, branchless max3,
// banded window, Gotoh affine gap, 4x4 substitution, traceback, memo, split.
static int32_t max2_i32(int32_t a, int32_t b) { return a > b ? a : b; }

static int32_t max3_i32(int32_t a, int32_t b, int32_t c) {
  return max2_i32(max2_i32(a, b), c);
}

static int32_t max2_cmov(int32_t a, int32_t b) {
  int32_t diff = b - a;
  return a + (int32_t)(b > a) * diff;
}

int32_t nw_table_2d_index(const uint8_t *a, size_t m, const uint8_t *b,
                          size_t n, int32_t match, int32_t mismatch,
                          int32_t gap) {
  int32_t dp[49 * 49];
  size_t stride = n + 1u;
  dp[0] = 0;
  for (size_t j = 1u; j <= n; ++j)
    dp[j] = dp[j - 1u] + gap;
  for (size_t i = 1u; i <= m; ++i) {
    dp[i * stride] = dp[(i - 1u) * stride] + gap;
    uint8_t ca = a[i - 1u];
    for (size_t j = 1u; j <= n; ++j) {
      int32_t sub = ca == b[j - 1u] ? match : mismatch;
      dp[i * stride + j] =
          max3_i32(dp[(i - 1u) * stride + (j - 1u)] + sub,
                   dp[(i - 1u) * stride + j] + gap,
                   dp[i * stride + (j - 1u)] + gap);
    }
  }
  return dp[m * stride + n];
}

int32_t nw_table_2d_pointer(const uint8_t *a, size_t m, const uint8_t *b,
                            size_t n, int32_t match, int32_t mismatch,
                            int32_t gap) {
  int32_t dp[49 * 49];
  size_t stride = n + 1u;
  dp[0] = 0;
  for (size_t j = 1u; j <= n; ++j)
    dp[j] = dp[j - 1u] + gap;
  for (size_t i = 0; i < m; ++i) {
    const int32_t *prev = dp + i * stride;
    int32_t *curr = dp + (i + 1u) * stride;
    curr[0] = prev[0] + gap;
    uint8_t ca = a[i];
    const uint8_t *bp = b;
    for (size_t j = 0; j < n; ++j) {
      int32_t sub = ca == *bp++ ? match : mismatch;
      curr[j + 1u] = max3_i32(prev[j] + sub, prev[j + 1u] + gap, curr[j] + gap);
    }
  }
  return dp[m * stride + n];
}

int32_t nw_two_row_rolling(const uint8_t *a, size_t m, const uint8_t *b,
                           size_t n, int32_t match, int32_t mismatch,
                           int32_t gap) {
  int32_t buf_a[49];
  int32_t buf_b[49];
  int32_t *prev = buf_a;
  int32_t *curr = buf_b;
  prev[0] = 0;
  for (size_t j = 1u; j <= n; ++j)
    prev[j] = prev[j - 1u] + gap;
  for (size_t i = 0; i < m; ++i) {
    curr[0] = prev[0] + gap;
    uint8_t ca = a[i];
    for (size_t j = 0; j < n; ++j) {
      int32_t sub = ca == b[j] ? match : mismatch;
      curr[j + 1u] = max3_i32(prev[j] + sub, prev[j + 1u] + gap, curr[j] + gap);
    }
    int32_t *tmp = prev;
    prev = curr;
    curr = tmp;
  }
  return prev[n];
}

int32_t nw_single_row_diag(const uint8_t *a, size_t m, const uint8_t *b,
                           size_t n, int32_t match, int32_t mismatch,
                           int32_t gap) {
  int32_t dp[49];
  dp[0] = 0;
  for (size_t j = 1u; j <= n; ++j)
    dp[j] = dp[j - 1u] + gap;
  for (size_t i = 0; i < m; ++i) {
    int32_t diag = dp[0];
    dp[0] += gap;
    uint8_t ca = a[i];
    for (size_t j = 0; j < n; ++j) {
      int32_t up = dp[j + 1u];
      int32_t sub = ca == b[j] ? match : mismatch;
      int32_t next = max3_i32(diag + sub, up + gap, dp[j] + gap);
      diag = up;
      dp[j + 1u] = next;
    }
  }
  return dp[n];
}

int32_t nw_branchless_max3(const uint8_t *a, size_t m, const uint8_t *b,
                           size_t n, int32_t match, int32_t mismatch,
                           int32_t gap) {
  int32_t dp[49];
  dp[0] = 0;
  for (size_t j = 1u; j <= n; ++j)
    dp[j] = dp[j - 1u] + gap;
  for (size_t i = 0; i < m; ++i) {
    int32_t diag = dp[0];
    dp[0] += gap;
    uint8_t ca = a[i];
    for (size_t j = 0; j < n; ++j) {
      int32_t up = dp[j + 1u];
      int32_t eq = (int32_t)(ca == b[j]);
      int32_t sub = mismatch + eq * (match - mismatch);
      int32_t next = max2_cmov(max2_cmov(diag + sub, up + gap), dp[j] + gap);
      diag = up;
      dp[j + 1u] = next;
    }
  }
  return dp[n];
}

int32_t nw_col_major_outer(const uint8_t *a, size_t m, const uint8_t *b,
                           size_t n, int32_t match, int32_t mismatch,
                           int32_t gap) {
  int32_t col[49];
  col[0] = 0;
  for (size_t i = 1u; i <= m; ++i)
    col[i] = col[i - 1u] + gap;
  for (size_t j = 0; j < n; ++j) {
    int32_t diag = col[0];
    col[0] += gap;
    uint8_t cb = b[j];
    for (size_t i = 0; i < m; ++i) {
      int32_t left = col[i + 1u];
      int32_t sub = a[i] == cb ? match : mismatch;
      int32_t next = max3_i32(diag + sub, left + gap, col[i] + gap);
      diag = left;
      col[i + 1u] = next;
    }
  }
  return col[m];
}

int32_t nw_banded_window(const uint8_t *a, size_t m, const uint8_t *b, size_t n,
                         int32_t match, int32_t mismatch, int32_t gap,
                         size_t band) {
  const int32_t neg_inf = -1000000;
  int32_t dp[49 * 49];
  size_t stride = n + 1u;
  for (size_t k = 0; k < (m + 1u) * stride; ++k)
    dp[k] = neg_inf;
  dp[0] = 0;
  for (size_t j = 1u; j <= n && j <= band; ++j)
    dp[j] = dp[j - 1u] + gap;
  for (size_t i = 1u; i <= m; ++i) {
    if (i <= band)
      dp[i * stride] = dp[(i - 1u) * stride] + gap;
    size_t lo = i > band ? i - band : 1u;
    size_t hi = i + band < n ? i + band : n;
    uint8_t ca = a[i - 1u];
    for (size_t j = lo; j <= hi; ++j) {
      int32_t sub = ca == b[j - 1u] ? match : mismatch;
      dp[i * stride + j] =
          max3_i32(dp[(i - 1u) * stride + (j - 1u)] + sub,
                   dp[(i - 1u) * stride + j] + gap,
                   dp[i * stride + (j - 1u)] + gap);
    }
  }
  return dp[m * stride + n];
}

int32_t nw_gotoh_affine_gap(const uint8_t *a, size_t m, const uint8_t *b,
                            size_t n, int32_t match, int32_t mismatch,
                            int32_t gap_open, int32_t gap_ext) {
  const int32_t neg_inf = -1000000;
  int32_t m_row[49];
  int32_t e_row[49];
  int32_t f_row[49];
  m_row[0] = 0;
  e_row[0] = neg_inf;
  f_row[0] = neg_inf;
  for (size_t j = 1u; j <= n; ++j) {
    m_row[j] = neg_inf;
    e_row[j] = gap_open + (int32_t)j * gap_ext;
    f_row[j] = neg_inf;
  }
  for (size_t i = 0; i < m; ++i) {
    int32_t prev_m_diag = m_row[0];
    int32_t prev_e_diag = e_row[0];
    int32_t prev_f_diag = f_row[0];
    m_row[0] = neg_inf;
    e_row[0] = neg_inf;
    f_row[0] = gap_open + (int32_t)(i + 1u) * gap_ext;
    uint8_t ca = a[i];
    for (size_t j = 0; j < n; ++j) {
      int32_t up_m = m_row[j + 1u];
      int32_t up_e = e_row[j + 1u];
      int32_t up_f = f_row[j + 1u];
      int32_t best_diag = max3_i32(prev_m_diag, prev_e_diag, prev_f_diag);
      int32_t sub = ca == b[j] ? match : mismatch;
      int32_t cur_m = best_diag + sub;
      int32_t cur_f = max2_i32(up_m + gap_open + gap_ext, up_f + gap_ext);
      int32_t cur_e =
          max2_i32(m_row[j] + gap_open + gap_ext, e_row[j] + gap_ext);
      prev_m_diag = up_m;
      prev_e_diag = up_e;
      prev_f_diag = up_f;
      m_row[j + 1u] = cur_m;
      e_row[j + 1u] = cur_e;
      f_row[j + 1u] = cur_f;
    }
  }
  return max3_i32(m_row[n], e_row[n], f_row[n]);
}

int32_t nw_subst_matrix_4x4(const uint8_t *a, size_t m, const uint8_t *b,
                            size_t n, const int32_t *subst, int32_t gap) {
  int32_t dp[49];
  dp[0] = 0;
  for (size_t j = 1u; j <= n; ++j)
    dp[j] = dp[j - 1u] + gap;
  for (size_t i = 0; i < m; ++i) {
    int32_t diag = dp[0];
    dp[0] += gap;
    size_t row = (size_t)(a[i] & 3u) * 4u;
    for (size_t j = 0; j < n; ++j) {
      int32_t up = dp[j + 1u];
      int32_t sub = subst[row + (size_t)(b[j] & 3u)];
      int32_t next = max3_i32(diag + sub, up + gap, dp[j] + gap);
      diag = up;
      dp[j + 1u] = next;
    }
  }
  return dp[n];
}

int32_t nw_traceback_dir_packed(const uint8_t *a, size_t m, const uint8_t *b,
                                size_t n, int32_t match, int32_t mismatch,
                                int32_t gap) {
  int32_t dp[49];
  uint8_t dir[49 * 49];
  size_t stride = n + 1u;
  dp[0] = 0;
  dir[0] = 0u;
  for (size_t j = 1u; j <= n; ++j) {
    dp[j] = dp[j - 1u] + gap;
    dir[j] = 2u;
  }
  for (size_t i = 1u; i <= m; ++i) {
    int32_t diag = dp[0];
    dp[0] += gap;
    dir[i * stride] = 1u;
    uint8_t ca = a[i - 1u];
    for (size_t j = 1u; j <= n; ++j) {
      int32_t up = dp[j];
      int32_t s_diag = diag + (ca == b[j - 1u] ? match : mismatch);
      int32_t s_up = up + gap;
      int32_t s_left = dp[j - 1u] + gap;
      int32_t best = s_diag;
      uint8_t d = 0u;
      if (s_up > best) {
        best = s_up;
        d = 1u;
      }
      if (s_left > best) {
        best = s_left;
        d = 2u;
      }
      diag = up;
      dp[j] = best;
      dir[i * stride + j] = d;
    }
  }
  uint32_t h = (uint32_t)dp[n];
  size_t i = m;
  size_t j = n;
  while (i > 0u || j > 0u) {
    uint8_t d = dir[i * stride + j];
    h = h * 7u + d;
    if (d == 0u) {
      --i;
      --j;
    } else if (d == 1u) {
      --i;
    } else {
      --j;
    }
  }
  return (int32_t)(h & 0x7fffffffu);
}

static int32_t nw_memo_step(const uint8_t *a, const uint8_t *b, size_t i,
                            size_t j, size_t stride, int32_t match,
                            int32_t mismatch, int32_t gap, int32_t *memo,
                            int32_t unset) {
  if (i == 0u)
    return (int32_t)j * gap;
  if (j == 0u)
    return (int32_t)i * gap;
  int32_t *cell = &memo[i * stride + j];
  if (*cell != unset)
    return *cell;
  int32_t sub = a[i - 1u] == b[j - 1u] ? match : mismatch;
  int32_t d = nw_memo_step(a, b, i - 1u, j - 1u, stride, match, mismatch, gap,
                           memo, unset) +
              sub;
  int32_t u = nw_memo_step(a, b, i - 1u, j, stride, match, mismatch, gap, memo,
                           unset) +
              gap;
  int32_t l = nw_memo_step(a, b, i, j - 1u, stride, match, mismatch, gap, memo,
                           unset) +
              gap;
  *cell = max3_i32(d, u, l);
  return *cell;
}

int32_t nw_memo_recursive(const uint8_t *a, size_t m, const uint8_t *b,
                          size_t n, int32_t match, int32_t mismatch,
                          int32_t gap) {
  const int32_t unset = -2000000;
  int32_t memo[49 * 49];
  size_t stride = n + 1u;
  for (size_t k = 0; k < (m + 1u) * stride; ++k)
    memo[k] = unset;
  return nw_memo_step(a, b, m, n, stride, match, mismatch, gap, memo, unset);
}

int32_t nw_hirschberg_midpoint_split(const uint8_t *a, size_t m,
                                     const uint8_t *b, size_t n, int32_t match,
                                     int32_t mismatch, int32_t gap) {
  size_t mid = m / 2u;
  int32_t fwd[49];
  int32_t rev[49];
  fwd[0] = 0;
  for (size_t j = 1u; j <= n; ++j)
    fwd[j] = fwd[j - 1u] + gap;
  for (size_t i = 0; i < mid; ++i) {
    int32_t diag = fwd[0];
    fwd[0] += gap;
    uint8_t ca = a[i];
    for (size_t j = 0; j < n; ++j) {
      int32_t up = fwd[j + 1u];
      int32_t sub = ca == b[j] ? match : mismatch;
      int32_t next = max3_i32(diag + sub, up + gap, fwd[j] + gap);
      diag = up;
      fwd[j + 1u] = next;
    }
  }
  rev[0] = 0;
  for (size_t j = 1u; j <= n; ++j)
    rev[j] = rev[j - 1u] + gap;
  for (size_t i = m; i > mid; --i) {
    int32_t diag = rev[0];
    rev[0] += gap;
    uint8_t ca = a[i - 1u];
    for (size_t j = 0; j < n; ++j) {
      int32_t up = rev[j + 1u];
      int32_t sub = ca == b[n - 1u - j] ? match : mismatch;
      int32_t next = max3_i32(diag + sub, up + gap, rev[j] + gap);
      diag = up;
      rev[j + 1u] = next;
    }
  }
  int32_t best = fwd[0] + rev[n];
  for (size_t j = 1u; j <= n; ++j) {
    int32_t cand = fwd[j] + rev[n - j];
    if (cand > best)
      best = cand;
  }
  return best;
}

int main(int argc, char **argv) {
  static const int32_t subst[16] = {
      3, -1, -2, -1, -1, 3, -1, -2, -2, -1, 3, -1, -1, -2, -1, 3,
  };
  uint8_t a[36];
  uint8_t b[36];
  uint32_t seed = (uint32_t)argc * 61u + (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 36u; ++i) {
    seed = seed * 1103515245u + 12345u;
    a[i] = (uint8_t)((seed >> 16u) & 3u);
    seed = seed * 1103515245u + 12345u;
    b[i] = (uint8_t)((seed >> 16u) & 3u);
  }
  uint32_t acc = 0u;
  acc += (uint32_t)nw_table_2d_index(a, 36u, b, 36u, 2, -1, -2);
  acc += (uint32_t)nw_table_2d_pointer(a, 36u, b, 36u, 2, -1, -2);
  acc += (uint32_t)nw_two_row_rolling(a, 36u, b, 36u, 2, -1, -2);
  acc += (uint32_t)nw_single_row_diag(a, 36u, b, 36u, 2, -1, -2);
  acc += (uint32_t)nw_branchless_max3(a, 36u, b, 36u, 2, -1, -2);
  acc += (uint32_t)nw_col_major_outer(a, 36u, b, 36u, 2, -1, -2);
  acc += (uint32_t)nw_banded_window(a, 36u, b, 36u, 2, -1, -2, 10u);
  acc += (uint32_t)nw_gotoh_affine_gap(a, 36u, b, 36u, 2, -1, -3, -1);
  acc += (uint32_t)nw_subst_matrix_4x4(a, 36u, b, 36u, subst, -2);
  acc += (uint32_t)nw_traceback_dir_packed(a, 36u, b, 36u, 2, -1, -2);
  acc += (uint32_t)nw_memo_recursive(a, 36u, b, 36u, 2, -1, -2);
  acc += (uint32_t)nw_hirschberg_midpoint_split(a, 36u, b, 36u, 2, -1, -2);
  return (int)((acc + (uint32_t)(argv[0][0] == 0)) & 0x7fu);
}
