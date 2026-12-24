#include <stddef.h>
#include <stdint.h>

typedef struct {
  uint32_t cost;
  size_t path_len;
} DtwPath;

// Variants contrast metrics, rolling buffers, band masks, and Keogh lower bound.
uint32_t dtw_l1_full_table(const int32_t *a, size_t n, const int32_t *b,
                           size_t m, uint32_t *dp) {
  for (size_t i = 0; i < n; ++i) {
    for (size_t j = 0; j < m; ++j) {
      int32_t d = a[i] - b[j];
      uint32_t ad = d < 0 ? (uint32_t)(-(int64_t)d) : (uint32_t)d;
      if (i == 0 && j == 0) {
        dp[0] = ad;
      } else {
        uint32_t best = UINT32_MAX;
        if (i > 0 && dp[(i - 1) * m + j] < best)
          best = dp[(i - 1) * m + j];
        if (j > 0 && dp[i * m + (j - 1)] < best)
          best = dp[i * m + (j - 1)];
        if (i > 0 && j > 0 && dp[(i - 1) * m + (j - 1)] < best)
          best = dp[(i - 1) * m + (j - 1)];
        dp[i * m + j] = best + ad;
      }
    }
  }
  return dp[(n - 1) * m + (m - 1)];
}

uint64_t dtw_l2sq_full_table(const int32_t *a, size_t n, const int32_t *b,
                             size_t m, uint64_t *dp) {
  for (size_t i = 0; i < n; ++i) {
    for (size_t j = 0; j < m; ++j) {
      int64_t d = (int64_t)a[i] - (int64_t)b[j];
      uint64_t sq = (uint64_t)(d * d);
      if (i == 0 && j == 0) {
        dp[0] = sq;
      } else {
        uint64_t best = UINT64_MAX;
        if (i > 0 && dp[(i - 1) * m + j] < best)
          best = dp[(i - 1) * m + j];
        if (j > 0 && dp[i * m + (j - 1)] < best)
          best = dp[i * m + (j - 1)];
        if (i > 0 && j > 0 && dp[(i - 1) * m + (j - 1)] < best)
          best = dp[(i - 1) * m + (j - 1)];
        dp[i * m + j] = best + sq;
      }
    }
  }
  return dp[(n - 1) * m + (m - 1)];
}

uint32_t dtw_l1_branchless_abs(const int32_t *a, size_t n, const int32_t *b,
                               size_t m, uint32_t *dp) {
  uint32_t d0 = a[0] >= b[0] ? (uint32_t)(a[0] - b[0]) : (uint32_t)(b[0] - a[0]);
  dp[0] = d0;
  for (size_t j = 1; j < m; ++j) {
    uint32_t ad = a[0] >= b[j] ? (uint32_t)(a[0] - b[j]) : (uint32_t)(b[j] - a[0]);
    dp[j] = dp[j - 1] + ad;
  }
  for (size_t i = 1; i < n; ++i) {
    uint32_t ad0 = a[i] >= b[0] ? (uint32_t)(a[i] - b[0]) : (uint32_t)(b[0] - a[i]);
    dp[i * m] = dp[(i - 1) * m] + ad0;
    for (size_t j = 1; j < m; ++j) {
      uint32_t ad =
          a[i] >= b[j] ? (uint32_t)(a[i] - b[j]) : (uint32_t)(b[j] - a[i]);
      uint32_t u = dp[(i - 1) * m + j];
      uint32_t l = dp[i * m + (j - 1)];
      uint32_t dg = dp[(i - 1) * m + (j - 1)];
      uint32_t m1 = u < l ? u : l;
      dp[i * m + j] = (m1 < dg ? m1 : dg) + ad;
    }
  }
  return dp[(n - 1) * m + (m - 1)];
}

uint32_t dtw_l1_two_rows(const int32_t *a, size_t n, const int32_t *b,
                         size_t m, uint32_t *prev, uint32_t *curr) {
  prev[0] = a[0] >= b[0] ? (uint32_t)(a[0] - b[0]) : (uint32_t)(b[0] - a[0]);
  for (size_t j = 1; j < m; ++j) {
    uint32_t ad = a[0] >= b[j] ? (uint32_t)(a[0] - b[j]) : (uint32_t)(b[j] - a[0]);
    prev[j] = prev[j - 1] + ad;
  }
  for (size_t i = 1; i < n; ++i) {
    uint32_t ad0 = a[i] >= b[0] ? (uint32_t)(a[i] - b[0]) : (uint32_t)(b[0] - a[i]);
    curr[0] = prev[0] + ad0;
    for (size_t j = 1; j < m; ++j) {
      uint32_t ad =
          a[i] >= b[j] ? (uint32_t)(a[i] - b[j]) : (uint32_t)(b[j] - a[i]);
      uint32_t best = prev[j - 1];
      if (prev[j] < best)
        best = prev[j];
      if (curr[j - 1] < best)
        best = curr[j - 1];
      curr[j] = best + ad;
    }
    uint32_t *tmp = prev;
    prev = curr;
    curr = tmp;
  }
  return prev[m - 1];
}

uint32_t dtw_l1_single_row(const int32_t *a, size_t n, const int32_t *b,
                           size_t m, uint32_t *row) {
  row[0] = a[0] >= b[0] ? (uint32_t)(a[0] - b[0]) : (uint32_t)(b[0] - a[0]);
  for (size_t j = 1; j < m; ++j) {
    uint32_t ad = a[0] >= b[j] ? (uint32_t)(a[0] - b[j]) : (uint32_t)(b[j] - a[0]);
    row[j] = row[j - 1] + ad;
  }
  for (size_t i = 1; i < n; ++i) {
    uint32_t diag = row[0];
    uint32_t ad0 = a[i] >= b[0] ? (uint32_t)(a[i] - b[0]) : (uint32_t)(b[0] - a[i]);
    row[0] = diag + ad0;
    for (size_t j = 1; j < m; ++j) {
      uint32_t saved = row[j];
      uint32_t ad =
          a[i] >= b[j] ? (uint32_t)(a[i] - b[j]) : (uint32_t)(b[j] - a[i]);
      uint32_t best = diag < saved ? diag : saved;
      best = row[j - 1] < best ? row[j - 1] : best;
      row[j] = best + ad;
      diag = saved;
    }
  }
  return row[m - 1];
}

uint32_t dtw_l1_sakoe_chiba(const int32_t *a, size_t n, const int32_t *b,
                            size_t m, size_t window, uint32_t *dp) {
  const uint32_t inf = UINT32_MAX / 2u;
  for (size_t k = 0; k < n * m; ++k)
    dp[k] = inf;
  dp[0] = a[0] >= b[0] ? (uint32_t)(a[0] - b[0]) : (uint32_t)(b[0] - a[0]);
  for (size_t i = 0; i < n; ++i) {
    size_t j_lo = i > window ? i - window : 0;
    size_t j_hi = i + window < m - 1 ? i + window : m - 1;
    for (size_t j = j_lo; j <= j_hi; ++j) {
      if (i == 0 && j == 0)
        continue;
      uint32_t best = inf;
      if (i > 0 && dp[(i - 1) * m + j] < best)
        best = dp[(i - 1) * m + j];
      if (j > 0 && dp[i * m + (j - 1)] < best)
        best = dp[i * m + (j - 1)];
      if (i > 0 && j > 0 && dp[(i - 1) * m + (j - 1)] < best)
        best = dp[(i - 1) * m + (j - 1)];
      uint32_t ad =
          a[i] >= b[j] ? (uint32_t)(a[i] - b[j]) : (uint32_t)(b[j] - a[i]);
      dp[i * m + j] = best < inf ? best + ad : inf;
    }
  }
  return dp[(n - 1) * m + (m - 1)];
}

uint32_t dtw_l1_itakura_band(const int32_t *a, size_t n, const int32_t *b,
                             size_t m, uint32_t *dp) {
  const uint32_t inf = UINT32_MAX / 2u;
  for (size_t k = 0; k < n * m; ++k)
    dp[k] = inf;
  dp[0] = a[0] >= b[0] ? (uint32_t)(a[0] - b[0]) : (uint32_t)(b[0] - a[0]);
  for (size_t i = 0; i < n; ++i) {
    for (size_t j = 0; j < m; ++j) {
      if (i == 0 && j == 0)
        continue;
      if (2 * i < j || 2 * j < i || 2 * (n - 1 - i) < (m - 1 - j) ||
          2 * (m - 1 - j) < (n - 1 - i))
        continue;
      uint32_t best = inf;
      if (i > 0 && dp[(i - 1) * m + j] < best)
        best = dp[(i - 1) * m + j];
      if (j > 0 && dp[i * m + (j - 1)] < best)
        best = dp[i * m + (j - 1)];
      if (i > 0 && j > 0 && dp[(i - 1) * m + (j - 1)] < best)
        best = dp[(i - 1) * m + (j - 1)];
      uint32_t ad =
          a[i] >= b[j] ? (uint32_t)(a[i] - b[j]) : (uint32_t)(b[j] - a[i]);
      dp[i * m + j] = best < inf ? best + ad : inf;
    }
  }
  return dp[(n - 1) * m + (m - 1)];
}

uint32_t dtw_l1_weighted_step(const int32_t *a, size_t n, const int32_t *b,
                              size_t m, uint32_t *dp) {
  dp[0] = a[0] >= b[0] ? (uint32_t)(a[0] - b[0]) : (uint32_t)(b[0] - a[0]);
  for (size_t j = 1; j < m; ++j) {
    uint32_t ad = a[0] >= b[j] ? (uint32_t)(a[0] - b[j]) : (uint32_t)(b[j] - a[0]);
    dp[j] = dp[j - 1] + ad;
  }
  for (size_t i = 1; i < n; ++i) {
    uint32_t ad0 = a[i] >= b[0] ? (uint32_t)(a[i] - b[0]) : (uint32_t)(b[0] - a[i]);
    dp[i * m] = dp[(i - 1) * m] + ad0;
    for (size_t j = 1; j < m; ++j) {
      uint32_t ad =
          a[i] >= b[j] ? (uint32_t)(a[i] - b[j]) : (uint32_t)(b[j] - a[i]);
      uint32_t up = dp[(i - 1) * m + j] + ad;
      uint32_t left = dp[i * m + (j - 1)] + ad;
      uint32_t diag = dp[(i - 1) * m + (j - 1)] + ad * 2u;
      uint32_t best = up < left ? up : left;
      dp[i * m + j] = diag < best ? diag : best;
    }
  }
  return dp[(n - 1) * m + (m - 1)];
}

uint32_t dtw_l1_antidiagonal(const int32_t *a, size_t n, const int32_t *b,
                             size_t m, uint32_t *d0, uint32_t *d1,
                             uint32_t *d2) {
  d0[0] = a[0] >= b[0] ? (uint32_t)(a[0] - b[0]) : (uint32_t)(b[0] - a[0]);
  for (size_t s = 1; s < n + m - 1; ++s) {
    size_t i_lo = s >= m ? s - m + 1 : 0;
    size_t i_hi = s < n ? s : n - 1;
    for (size_t i = i_lo; i <= i_hi; ++i) {
      size_t j = s - i;
      uint32_t ad =
          a[i] >= b[j] ? (uint32_t)(a[i] - b[j]) : (uint32_t)(b[j] - a[i]);
      uint32_t best = UINT32_MAX;
      if (i > 0 && d1[i - 1] < best)
        best = d1[i - 1];
      if (j > 0 && d1[i] < best)
        best = d1[i];
      if (i > 0 && j > 0 && d0[i - 1] < best)
        best = d0[i - 1];
      d2[i] = best + ad;
    }
    uint32_t *tmp = d0;
    d0 = d1;
    d1 = d2;
    d2 = tmp;
  }
  return d1[n - 1];
}

uint32_t dtw_l1_pointer_walk(const int32_t *a, size_t n, const int32_t *b,
                             size_t m, uint32_t *dp) {
  uint32_t *p_up = dp;
  uint32_t *p_cur = dp + m;
  p_up[0] = a[0] >= b[0] ? (uint32_t)(a[0] - b[0]) : (uint32_t)(b[0] - a[0]);
  for (size_t j = 1; j < m; ++j)
    p_up[j] = p_up[j - 1] +
              (a[0] >= b[j] ? (uint32_t)(a[0] - b[j]) : (uint32_t)(b[j] - a[0]));
  for (size_t i = 1; i < n; ++i) {
    int32_t ai = a[i];
    p_cur[0] =
        p_up[0] + (ai >= b[0] ? (uint32_t)(ai - b[0]) : (uint32_t)(b[0] - ai));
    for (size_t j = 1; j < m; ++j) {
      uint32_t ad = ai >= b[j] ? (uint32_t)(ai - b[j]) : (uint32_t)(b[j] - ai);
      uint32_t best = p_up[j - 1] < p_up[j] ? p_up[j - 1] : p_up[j];
      best = p_cur[j - 1] < best ? p_cur[j - 1] : best;
      p_cur[j] = best + ad;
    }
    p_up = p_cur;
    p_cur += m;
  }
  return p_up[m - 1];
}

DtwPath dtw_traceback_path(const uint32_t *dp, size_t n, size_t m) {
  size_t i = n - 1;
  size_t j = m - 1;
  size_t steps = 1;
  while (i > 0 || j > 0) {
    if (i == 0) {
      --j;
    } else if (j == 0) {
      --i;
    } else {
      uint32_t dg = dp[(i - 1) * m + (j - 1)];
      uint32_t up = dp[(i - 1) * m + j];
      uint32_t lf = dp[i * m + (j - 1)];
      if (dg <= up && dg <= lf) {
        --i;
        --j;
      } else if (up <= lf) {
        --i;
      } else {
        --j;
      }
    }
    ++steps;
  }
  return (DtwPath){dp[(n - 1) * m + (m - 1)], steps};
}

uint32_t dtw_lb_keogh(const int32_t *query, const int32_t *cand, size_t n,
                      size_t window) {
  uint32_t lb = 0;
  for (size_t i = 0; i < n; ++i) {
    size_t lo = i > window ? i - window : 0;
    size_t hi = i + window < n - 1 ? i + window : n - 1;
    int32_t qmin = query[lo];
    int32_t qmax = query[lo];
    for (size_t k = lo + 1; k <= hi; ++k) {
      if (query[k] < qmin)
        qmin = query[k];
      if (query[k] > qmax)
        qmax = query[k];
    }
    if (cand[i] > qmax)
      lb += (uint32_t)(cand[i] - qmax);
    else if (cand[i] < qmin)
      lb += (uint32_t)(qmin - cand[i]);
  }
  return lb;
}

int main(int argc, char **argv) {
  int32_t a[20], b[20];
  uint32_t dp[20 * 20];
  uint64_t dp64[20 * 20];
  uint32_t r0[20], r1[20], r2[20];
  int32_t seed = argc + (int32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 20; ++i) {
    a[i] = ((seed + (int32_t)i * 11) & 63) - 32;
    b[i] = ((seed + (int32_t)i * 7 + 5) & 63) - 32;
  }
  uint32_t acc = dtw_l1_full_table(a, 20, b, 20, dp);
  acc += (uint32_t)(dtw_l2sq_full_table(a, 20, b, 20, dp64) & 0xffffu);
  acc += dtw_l1_branchless_abs(a, 20, b, 20, dp);
  acc += dtw_l1_two_rows(a, 20, b, 20, r0, r1);
  acc += dtw_l1_single_row(a, 20, b, 20, r0);
  acc += dtw_l1_sakoe_chiba(a, 20, b, 20, 4, dp);
  acc += dtw_l1_itakura_band(a, 20, b, 20, dp);
  acc += dtw_l1_weighted_step(a, 20, b, 20, dp);
  acc += dtw_l1_antidiagonal(a, 20, b, 20, r0, r1, r2);
  acc += dtw_l1_pointer_walk(a, 20, b, 20, dp);
  DtwPath p = dtw_traceback_path(dp, 20, 20);
  acc += p.cost ^ (uint32_t)p.path_len;
  acc += dtw_lb_keogh(a, b, 20, 3);
  return (int)((acc + (uint32_t)(unsigned char)argv[0][0]) & 0x7fu);
}
