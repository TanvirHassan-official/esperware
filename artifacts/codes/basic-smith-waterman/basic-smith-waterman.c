#include <stddef.h>
#include <stdint.h>

typedef struct {
  int32_t score;
  size_t end_i;
  size_t end_j;
} SwHit;

typedef struct {
  int32_t match;
  int32_t mismatch;
  int32_t gap_open;
  int32_t gap_extend;
} SwParams;

// Variants contrast layout, gap model, branching, and scan order for Smith-Waterman.
int32_t sw_score_full_table(const uint8_t *a, size_t n, const uint8_t *b,
                            size_t m, int32_t *dp) {
  size_t stride = m + 1;
  int32_t best = 0;
  for (size_t i = 0; i <= n; ++i)
    dp[i * stride] = 0;
  for (size_t j = 0; j <= m; ++j)
    dp[j] = 0;
  for (size_t i = 1; i <= n; ++i) {
    for (size_t j = 1; j <= m; ++j) {
      int32_t sub = (a[i - 1] == b[j - 1]) ? 3 : -3;
      int32_t val = dp[(i - 1) * stride + (j - 1)] + sub;
      int32_t up = dp[(i - 1) * stride + j] - 2;
      int32_t left = dp[i * stride + (j - 1)] - 2;
      if (up > val)
        val = up;
      if (left > val)
        val = left;
      if (val < 0)
        val = 0;
      dp[i * stride + j] = val;
      if (val > best)
        best = val;
    }
  }
  return best;
}

int32_t sw_score_branchless_max(const uint8_t *a, size_t n, const uint8_t *b,
                                size_t m, int32_t *dp) {
  size_t stride = m + 1;
  int32_t best = 0;
  for (size_t j = 0; j <= m; ++j)
    dp[j] = 0;
  for (size_t i = 1; i <= n; ++i) {
    dp[i * stride] = 0;
    for (size_t j = 1; j <= m; ++j) {
      int32_t eq = (int32_t)(a[i - 1] == b[j - 1]);
      int32_t sub = eq * 6 - 3;
      int32_t d = dp[(i - 1) * stride + (j - 1)] + sub;
      int32_t u = dp[(i - 1) * stride + j] - 2;
      int32_t l = dp[i * stride + (j - 1)] - 2;
      int32_t m1 = d > u ? d : u;
      int32_t m2 = l > 0 ? l : 0;
      int32_t val = m1 > m2 ? m1 : m2;
      dp[i * stride + j] = val;
      best = val > best ? val : best;
    }
  }
  return best;
}

int32_t sw_score_two_rows(const uint8_t *a, size_t n, const uint8_t *b,
                          size_t m, int32_t *prev, int32_t *curr) {
  int32_t best = 0;
  for (size_t j = 0; j <= m; ++j)
    prev[j] = 0;
  for (size_t i = 1; i <= n; ++i) {
    curr[0] = 0;
    for (size_t j = 1; j <= m; ++j) {
      int32_t sub = (a[i - 1] == b[j - 1]) ? 3 : -3;
      int32_t val = prev[j - 1] + sub;
      int32_t up = prev[j] - 2;
      int32_t left = curr[j - 1] - 2;
      val = up > val ? up : val;
      val = left > val ? left : val;
      val = val > 0 ? val : 0;
      curr[j] = val;
      if (val > best)
        best = val;
    }
    int32_t *tmp = prev;
    prev = curr;
    curr = tmp;
  }
  return best;
}

int32_t sw_score_single_row(const uint8_t *a, size_t n, const uint8_t *b,
                            size_t m, int32_t *row) {
  int32_t best = 0;
  for (size_t j = 0; j <= m; ++j)
    row[j] = 0;
  for (size_t i = 1; i <= n; ++i) {
    int32_t diag = 0;
    for (size_t j = 1; j <= m; ++j) {
      int32_t saved_up = row[j];
      int32_t sub = (a[i - 1] == b[j - 1]) ? 3 : -3;
      int32_t val = diag + sub;
      int32_t up = saved_up - 2;
      int32_t left = row[j - 1] - 2;
      val = up > val ? up : val;
      val = left > val ? left : val;
      val = val > 0 ? val : 0;
      row[j] = val;
      diag = saved_up;
      if (val > best)
        best = val;
    }
  }
  return best;
}

int32_t sw_score_col_major(const uint8_t *a, size_t n, const uint8_t *b,
                           size_t m, int32_t *dp) {
  size_t stride = m + 1;
  int32_t best = 0;
  for (size_t i = 0; i <= n; ++i)
    dp[i * stride] = 0;
  for (size_t j = 0; j <= m; ++j)
    dp[j] = 0;
  for (size_t j = 1; j <= m; ++j) {
    for (size_t i = 1; i <= n; ++i) {
      int32_t sub = (a[i - 1] == b[j - 1]) ? 3 : -3;
      int32_t val = dp[(i - 1) * stride + (j - 1)] + sub;
      int32_t up = dp[(i - 1) * stride + j] - 2;
      int32_t left = dp[i * stride + (j - 1)] - 2;
      val = up > val ? up : val;
      val = left > val ? left : val;
      val = val > 0 ? val : 0;
      dp[i * stride + j] = val;
      if (val > best)
        best = val;
    }
  }
  return best;
}

int32_t sw_score_pointer_walk(const uint8_t *a, size_t n, const uint8_t *b,
                              size_t m, int32_t *dp) {
  size_t stride = m + 1;
  int32_t best = 0;
  for (size_t j = 0; j <= m; ++j)
    dp[j] = 0;
  int32_t *prev = dp;
  int32_t *curr = dp + stride;
  for (size_t i = 1; i <= n; ++i) {
    uint8_t ai = a[i - 1];
    curr[0] = 0;
    for (size_t j = 1; j <= m; ++j) {
      int32_t val = prev[j - 1] + (ai == b[j - 1] ? 3 : -3);
      int32_t up = prev[j] - 2;
      int32_t left = curr[j - 1] - 2;
      val = up > val ? up : val;
      val = left > val ? left : val;
      val = val > 0 ? val : 0;
      curr[j] = val;
      if (val > best)
        best = val;
    }
    prev = curr;
    curr += stride;
  }
  return best;
}

int32_t sw_score_submat(const uint8_t *a, size_t n, const uint8_t *b, size_t m,
                        const int32_t *submat, size_t alpha, int32_t gap,
                        int32_t *dp) {
  size_t stride = m + 1;
  int32_t best = 0;
  for (size_t j = 0; j <= m; ++j)
    dp[j] = 0;
  for (size_t i = 1; i <= n; ++i) {
    const int32_t *srow = submat + (size_t)a[i - 1] * alpha;
    dp[i * stride] = 0;
    for (size_t j = 1; j <= m; ++j) {
      int32_t val = dp[(i - 1) * stride + (j - 1)] + srow[b[j - 1]];
      int32_t up = dp[(i - 1) * stride + j] - gap;
      int32_t left = dp[i * stride + (j - 1)] - gap;
      val = up > val ? up : val;
      val = left > val ? left : val;
      val = val > 0 ? val : 0;
      dp[i * stride + j] = val;
      if (val > best)
        best = val;
    }
  }
  return best;
}

int32_t sw_score_affine_gotoh(const uint8_t *a, size_t n, const uint8_t *b,
                              size_t m, SwParams p, int32_t *h_row,
                              int32_t *e_row, int32_t *f_row) {
  int32_t best = 0;
  for (size_t j = 0; j <= m; ++j)
    h_row[j] = e_row[j] = f_row[j] = 0;
  for (size_t i = 1; i <= n; ++i) {
    int32_t diag = 0;
    e_row[0] = 0;
    for (size_t j = 1; j <= m; ++j) {
      int32_t up = h_row[j];
      int32_t fo = up - p.gap_open, fe = f_row[j] - p.gap_extend;
      f_row[j] = fo > fe ? fo : fe;
      int32_t eo = h_row[j - 1] - p.gap_open, ee = e_row[j - 1] - p.gap_extend;
      e_row[j] = eo > ee ? eo : ee;
      int32_t val = diag + (a[i - 1] == b[j - 1] ? p.match : p.mismatch);
      val = f_row[j] > val ? f_row[j] : val;
      val = e_row[j] > val ? e_row[j] : val;
      h_row[j] = val > 0 ? val : 0;
      diag = up;
      if (h_row[j] > best)
        best = h_row[j];
    }
  }
  return best;
}

int32_t sw_score_banded(const uint8_t *a, size_t n, const uint8_t *b, size_t m,
                        size_t band, int32_t *dp) {
  size_t stride = m + 1;
  int32_t best = 0;
  for (size_t k = 0; k < (n + 1) * stride; ++k)
    dp[k] = 0;
  for (size_t i = 1; i <= n; ++i) {
    size_t j_lo = i > band ? i - band : 1;
    size_t j_hi = i + band < m ? i + band : m;
    for (size_t j = j_lo; j <= j_hi; ++j) {
      int32_t sub = (a[i - 1] == b[j - 1]) ? 3 : -3;
      int32_t val = dp[(i - 1) * stride + (j - 1)] + sub;
      int32_t up = dp[(i - 1) * stride + j] - 2;
      int32_t left = dp[i * stride + (j - 1)] - 2;
      val = up > val ? up : val;
      val = left > val ? left : val;
      val = val > 0 ? val : 0;
      dp[i * stride + j] = val;
      if (val > best)
        best = val;
    }
  }
  return best;
}

SwHit sw_best_hit_locate(const uint8_t *a, size_t n, const uint8_t *b, size_t m,
                         int32_t *dp) {
  size_t stride = m + 1;
  SwHit hit = {0, 0, 0};
  for (size_t j = 0; j <= m; ++j)
    dp[j] = 0;
  for (size_t i = 1; i <= n; ++i) {
    dp[i * stride] = 0;
    for (size_t j = 1; j <= m; ++j) {
      int32_t val =
          dp[(i - 1) * stride + (j - 1)] + (a[i - 1] == b[j - 1] ? 3 : -3);
      int32_t up = dp[(i - 1) * stride + j] - 2;
      int32_t left = dp[i * stride + (j - 1)] - 2;
      val = up > val ? up : val;
      val = left > val ? left : val;
      val = val > 0 ? val : 0;
      dp[i * stride + j] = val;
      if (val > hit.score) {
        hit.score = val;
        hit.end_i = i;
        hit.end_j = j;
      }
    }
  }
  return hit;
}

size_t sw_traceback_len(const int32_t *dp, const uint8_t *a, const uint8_t *b,
                        size_t stride, size_t end_i, size_t end_j) {
  size_t i = end_i;
  size_t j = end_j;
  size_t steps = 0;
  while (i > 0 && j > 0 && dp[i * stride + j] > 0) {
    int32_t cur = dp[i * stride + j];
    int32_t sub = (a[i - 1] == b[j - 1]) ? 3 : -3;
    if (cur == dp[(i - 1) * stride + (j - 1)] + sub) {
      --i;
      --j;
    } else if (cur == dp[(i - 1) * stride + j] - 2) {
      --i;
    } else {
      --j;
    }
    ++steps;
  }
  return steps;
}

int32_t sw_score_antidiagonal(const uint8_t *a, size_t n, const uint8_t *b,
                              size_t m, int32_t *d0, int32_t *d1, int32_t *d2) {
  int32_t best = 0;
  for (size_t k = 0; k <= n; ++k) {
    d0[k] = 0;
    d1[k] = 0;
    d2[k] = 0;
  }
  for (size_t s = 2; s <= n + m; ++s) {
    size_t i_lo = s > m ? s - m : 1;
    size_t i_hi = s - 1 < n ? s - 1 : n;
    for (size_t i = i_lo; i <= i_hi; ++i) {
      size_t j = s - i;
      int32_t val = d0[i - 1] + (a[i - 1] == b[j - 1] ? 3 : -3);
      int32_t up = d1[i - 1] - 2;
      int32_t left = d1[i] - 2;
      val = up > val ? up : val;
      val = left > val ? left : val;
      val = val > 0 ? val : 0;
      d2[i] = val;
      if (val > best)
        best = val;
    }
    int32_t *tmp = d0;
    d0 = d1;
    d1 = d2;
    d2 = tmp;
  }
  return best;
}

int main(int argc, char **argv) {
  uint8_t a[20];
  uint8_t b[20];
  int32_t submat[16];
  int32_t dp[21 * 21];
  int32_t r0[21], r1[21], r2[21];
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 20; ++i) {
    a[i] = (uint8_t)((seed + (uint32_t)i * 3u) & 3u);
    b[i] = (uint8_t)((seed * 3u + (uint32_t)i * 5u + 1u) & 3u);
  }
  for (size_t r = 0; r < 4; ++r)
    for (size_t c = 0; c < 4; ++c)
      submat[r * 4 + c] = (r == c) ? 4 : -2;
  SwParams params = {3, -3, 4, 1};
  int32_t acc = sw_score_full_table(a, 20, b, 20, dp);
  acc += sw_score_branchless_max(a, 20, b, 20, dp);
  acc += sw_score_two_rows(a, 20, b, 20, r0, r1);
  acc += sw_score_single_row(a, 20, b, 20, r0);
  acc += sw_score_col_major(a, 20, b, 20, dp);
  acc += sw_score_pointer_walk(a, 20, b, 20, dp);
  acc += sw_score_submat(a, 20, b, 20, submat, 4, 2, dp);
  acc += sw_score_affine_gotoh(a, 20, b, 20, params, r0, r1, r2);
  acc += sw_score_banded(a, 20, b, 20, 4, dp);
  SwHit hit = sw_best_hit_locate(a, 20, b, 20, dp);
  size_t len = sw_traceback_len(dp, a, b, 21, hit.end_i, hit.end_j);
  acc += hit.score + (int32_t)(hit.end_i ^ hit.end_j ^ len);
  acc += sw_score_antidiagonal(a, 20, b, 20, r0, r1, r2);
  return (int)(((uint32_t)acc + (uint32_t)(unsigned char)argv[0][0]) & 0x7fu);
}
