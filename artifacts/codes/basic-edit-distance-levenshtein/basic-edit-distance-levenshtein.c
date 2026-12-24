#include <stddef.h>
#include <stdint.h>

// Variants contrast 2D table vs rolling rows, scalar diag, branchless min3,
// pointer walk, affix strip, banded (2D & rolling), weighted, Damerau-OSA
// (2D & rolling), memo, Myers bit-parallel, and edit-op reconstruction.
static uint32_t min2_u32(uint32_t a, uint32_t b) { return a < b ? a : b; }

static uint32_t min3_u32(uint32_t a, uint32_t b, uint32_t c) {
  return min2_u32(min2_u32(a, b), c);
}

static uint32_t min2_branchless(uint32_t a, uint32_t b) {
  uint32_t mask = 0u - (uint32_t)(b < a);
  return a ^ ((a ^ b) & mask);
}

uint32_t lev_table_2d_index(const uint8_t *a, size_t m, const uint8_t *b,
                            size_t n) {
  uint32_t dp[49 * 49];
  size_t stride = n + 1u;
  for (size_t j = 0; j <= n; ++j)
    dp[j] = (uint32_t)j;
  for (size_t i = 1u; i <= m; ++i) {
    dp[i * stride] = (uint32_t)i;
    uint8_t ca = a[i - 1u];
    for (size_t j = 1u; j <= n; ++j) {
      uint32_t cost = ca == b[j - 1u] ? 0u : 1u;
      uint32_t del = dp[(i - 1u) * stride + j] + 1u;
      uint32_t ins = dp[i * stride + (j - 1u)] + 1u;
      uint32_t sub = dp[(i - 1u) * stride + (j - 1u)] + cost;
      dp[i * stride + j] = min3_u32(del, ins, sub);
    }
  }
  return dp[m * stride + n];
}

uint32_t lev_table_2d_pointer(const uint8_t *a, size_t m, const uint8_t *b,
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
      uint32_t cost = (uint32_t)(ca != *bp++);
      curr[j + 1u] = min3_u32(prev[j + 1u] + 1u, curr[j] + 1u, prev[j] + cost);
    }
  }
  return dp[m * stride + n];
}

uint32_t lev_two_row_rolling(const uint8_t *a, size_t m, const uint8_t *b,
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
      uint32_t cost = (uint32_t)(ca != b[j]);
      curr[j + 1u] = min3_u32(prev[j + 1u] + 1u, curr[j] + 1u, prev[j] + cost);
    }
    uint32_t *tmp = prev;
    prev = curr;
    curr = tmp;
  }
  return prev[n];
}

uint32_t lev_single_row_diag(const uint8_t *a, size_t m, const uint8_t *b,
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
      uint32_t cost = (uint32_t)(ca != b[j]);
      uint32_t next = min3_u32(up + 1u, dp[j] + 1u, diag + cost);
      diag = up;
      dp[j + 1u] = next;
    }
  }
  return dp[n];
}

uint32_t lev_branchless_min3(const uint8_t *a, size_t m, const uint8_t *b,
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
      uint32_t cost = (uint32_t)(ca != b[j]);
      uint32_t next = min2_branchless(min2_branchless(up + 1u, dp[j] + 1u),
                                      diag + cost);
      diag = up;
      dp[j + 1u] = next;
    }
  }
  return dp[n];
}

uint32_t lev_col_major_outer(const uint8_t *a, size_t m, const uint8_t *b,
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
      uint32_t cost = (uint32_t)(a[i] != cb);
      uint32_t next = min3_u32(left + 1u, col[i] + 1u, diag + cost);
      diag = left;
      col[i + 1u] = next;
    }
  }
  return col[m];
}

uint32_t lev_banded_ukkonen(const uint8_t *a, size_t m, const uint8_t *b,
                            size_t n, size_t band) {
  const uint32_t inf = 1000000u;
  uint32_t dp[49 * 49];
  size_t stride = n + 1u;
  for (size_t k = 0; k < (m + 1u) * stride; ++k)
    dp[k] = inf;
  dp[0] = 0u;
  for (size_t j = 1u; j <= n && j <= band; ++j)
    dp[j] = (uint32_t)j;
  for (size_t i = 1u; i <= m; ++i) {
    if (i <= band)
      dp[i * stride] = (uint32_t)i;
    size_t lo = i > band ? i - band : 1u;
    size_t hi = i + band < n ? i + band : n;
    uint32_t row_min = inf;
    uint8_t ca = a[i - 1u];
    for (size_t j = lo; j <= hi; ++j) {
      uint32_t cost = (uint32_t)(ca != b[j - 1u]);
      uint32_t val =
          min3_u32(dp[(i - 1u) * stride + j] + 1u,
                   dp[i * stride + (j - 1u)] + 1u,
                   dp[(i - 1u) * stride + (j - 1u)] + cost);
      dp[i * stride + j] = val;
      if (val < row_min)
        row_min = val;
    }
    if (row_min > band)
      return (uint32_t)band + 1u;
  }
  return dp[m * stride + n] <= band ? dp[m * stride + n] : (uint32_t)band + 1u;
}

uint32_t lev_weighted_costs(const uint8_t *a, size_t m, const uint8_t *b,
                            size_t n, uint32_t w_ins, uint32_t w_del,
                            uint32_t w_sub) {
  uint32_t dp[49];
  dp[0] = 0u;
  for (size_t j = 1u; j <= n; ++j)
    dp[j] = dp[j - 1u] + w_ins;
  for (size_t i = 0; i < m; ++i) {
    uint32_t diag = dp[0];
    dp[0] += w_del;
    uint8_t ca = a[i];
    for (size_t j = 0; j < n; ++j) {
      uint32_t up = dp[j + 1u];
      uint32_t cost = ca == b[j] ? 0u : w_sub;
      uint32_t next = min3_u32(up + w_del, dp[j] + w_ins, diag + cost);
      diag = up;
      dp[j + 1u] = next;
    }
  }
  return dp[n];
}

uint32_t lev_damerau_osa(const uint8_t *a, size_t m, const uint8_t *b,
                         size_t n) {
  uint32_t dp[49 * 49];
  size_t stride = n + 1u;
  for (size_t j = 0; j <= n; ++j)
    dp[j] = (uint32_t)j;
  for (size_t i = 1u; i <= m; ++i) {
    dp[i * stride] = (uint32_t)i;
    for (size_t j = 1u; j <= n; ++j) {
      uint32_t cost = (uint32_t)(a[i - 1u] != b[j - 1u]);
      uint32_t best = min3_u32(dp[(i - 1u) * stride + j] + 1u,
                               dp[i * stride + (j - 1u)] + 1u,
                               dp[(i - 1u) * stride + (j - 1u)] + cost);
      if (i > 1u && j > 1u && a[i - 1u] == b[j - 2u] &&
          a[i - 2u] == b[j - 1u]) {
        uint32_t tr = dp[(i - 2u) * stride + (j - 2u)] + 1u;
        if (tr < best)
          best = tr;
      }
      dp[i * stride + j] = best;
    }
  }
  return dp[m * stride + n];
}

static uint32_t lev_memo_step(const uint8_t *a, const uint8_t *b, size_t i,
                              size_t j, size_t stride, uint32_t *memo) {
  if (i == 0u)
    return (uint32_t)j;
  if (j == 0u)
    return (uint32_t)i;
  uint32_t *cell = &memo[i * stride + j];
  if (*cell != UINT32_MAX)
    return *cell;
  uint32_t cost = (uint32_t)(a[i - 1u] != b[j - 1u]);
  uint32_t del = lev_memo_step(a, b, i - 1u, j, stride, memo) + 1u;
  uint32_t ins = lev_memo_step(a, b, i, j - 1u, stride, memo) + 1u;
  uint32_t sub = lev_memo_step(a, b, i - 1u, j - 1u, stride, memo) + cost;
  *cell = min3_u32(del, ins, sub);
  return *cell;
}

uint32_t lev_memo_recursive(const uint8_t *a, size_t m, const uint8_t *b,
                            size_t n) {
  uint32_t memo[49 * 49];
  size_t stride = n + 1u;
  for (size_t k = 0; k < (m + 1u) * stride; ++k)
    memo[k] = UINT32_MAX;
  return lev_memo_step(a, b, m, n, stride, memo);
}

// Assumes 1 <= m <= 64.
uint32_t lev_myers_bit_parallel(const uint8_t *a, size_t m, const uint8_t *b,
                                size_t n) {
  if (m == 0u)
    return (uint32_t)n;
  uint64_t peq[256];
  for (size_t c = 0; c < 256u; ++c)
    peq[c] = 0u;
  for (size_t i = 0; i < m; ++i)
    peq[a[i]] |= UINT64_C(1) << i;
  uint64_t pv = UINT64_MAX;
  uint64_t mv = 0u;
  uint64_t high = UINT64_C(1) << (m - 1u);
  uint32_t score = (uint32_t)m;
  for (size_t j = 0; j < n; ++j) {
    uint64_t eq = peq[b[j]];
    uint64_t xv = eq | mv;
    uint64_t xh = (((eq & pv) + pv) ^ pv) | eq;
    uint64_t ph = mv | ~(xh | pv);
    uint64_t mh = pv & xh;
    if ((ph & high) != 0u)
      ++score;
    else if ((mh & high) != 0u)
      --score;
    ph = (ph << 1u) | 1u;
    mh = mh << 1u;
    pv = mh | ~(xv | ph);
    mv = ph & xv;
  }
  return score;
}

uint32_t lev_reconstruct_ops_hash(const uint8_t *a, size_t m, const uint8_t *b,
                                  size_t n) {
  uint32_t dp[49 * 49];
  size_t stride = n + 1u;
  for (size_t j = 0; j <= n; ++j)
    dp[j] = (uint32_t)j;
  for (size_t i = 1u; i <= m; ++i) {
    dp[i * stride] = (uint32_t)i;
    for (size_t j = 1u; j <= n; ++j) {
      uint32_t cost = (uint32_t)(a[i - 1u] != b[j - 1u]);
      dp[i * stride + j] =
          min3_u32(dp[(i - 1u) * stride + j] + 1u,
                   dp[i * stride + (j - 1u)] + 1u,
                   dp[(i - 1u) * stride + (j - 1u)] + cost);
    }
  }
  size_t i = m;
  size_t j = n;
  uint32_t h = dp[m * stride + n];
  while (i > 0u || j > 0u) {
    uint32_t cur = dp[i * stride + j];
    if (i > 0u && j > 0u) {
      uint32_t cost = (uint32_t)(a[i - 1u] != b[j - 1u]);
      if (cur == dp[(i - 1u) * stride + (j - 1u)] + cost) {
        h = h * 13u + (cost ? 3u : 0u);
        --i;
        --j;
        continue;
      }
    }
    if (i > 0u && cur == dp[(i - 1u) * stride + j] + 1u) {
      h = h * 13u + 1u;
      --i;
    } else {
      h = h * 13u + 2u;
      --j;
    }
  }
  return h;
}

uint32_t lev_two_row_pointer_walk(const uint8_t *a, size_t m, const uint8_t *b,
                                  size_t n) {
  uint32_t buf_a[49];
  uint32_t buf_b[49];
  uint32_t *prev = buf_a;
  uint32_t *curr = buf_b;
  for (size_t j = 0; j <= n; ++j)
    prev[j] = (uint32_t)j;
  for (size_t i = 0; i < m; ++i) {
    uint32_t *p = prev;
    uint32_t *c = curr;
    const uint8_t *bp = b;
    const uint8_t *end = b + n;
    uint8_t ca = a[i];
    *c = (uint32_t)(i + 1u);
    while (bp != end) {
      uint32_t sub = p[0] + (uint32_t)(ca != *bp);
      uint32_t del = p[1] + 1u;
      uint32_t ins = c[0] + 1u;
      c[1] = min3_u32(sub, del, ins);
      ++p;
      ++c;
      ++bp;
    }
    uint32_t *tmp = prev;
    prev = curr;
    curr = tmp;
  }
  return prev[n];
}

uint32_t lev_strip_affixes(const uint8_t *a, size_t m, const uint8_t *b,
                           size_t n) {
  size_t start = 0u;
  while (start < m && start < n && a[start] == b[start])
    ++start;
  while (m > start && n > start && a[m - 1u] == b[n - 1u]) {
    --m;
    --n;
  }
  size_t rem_m = m - start;
  size_t rem_n = n - start;
  if (rem_m == 0u)
    return (uint32_t)rem_n;
  if (rem_n == 0u)
    return (uint32_t)rem_m;
  return lev_single_row_diag(a + start, rem_m, b + start, rem_n);
}

uint32_t lev_damerau_osa_rolling(const uint8_t *a, size_t m, const uint8_t *b,
                                 size_t n) {
  uint32_t r0[49];
  uint32_t r1[49];
  uint32_t r2[49];
  uint32_t *pprev = r0;
  uint32_t *prev = r1;
  uint32_t *curr = r2;
  for (size_t j = 0; j <= n; ++j)
    prev[j] = (uint32_t)j;
  for (size_t i = 0; i < m; ++i) {
    curr[0] = (uint32_t)(i + 1u);
    uint8_t ca = a[i];
    for (size_t j = 0; j < n; ++j) {
      uint32_t sub = prev[j] + (uint32_t)(ca != b[j]);
      uint32_t best = min3_u32(sub, prev[j + 1u] + 1u, curr[j] + 1u);
      if (i > 0u && j > 0u && ca == b[j - 1u] && a[i - 1u] == b[j]) {
        uint32_t swap = pprev[j - 1u] + 1u;
        if (swap < best)
          best = swap;
      }
      curr[j + 1u] = best;
    }
    uint32_t *tmp = pprev;
    pprev = prev;
    prev = curr;
    curr = tmp;
  }
  return prev[n];
}

uint32_t lev_banded_rolling(const uint8_t *a, size_t m, const uint8_t *b,
                            size_t n, uint32_t max_dist) {
  const uint32_t inf = max_dist + 1u;
  if (m > n + max_dist || n > m + max_dist)
    return inf;
  uint32_t prev[49];
  uint32_t curr[49];
  for (size_t j = 0; j <= n; ++j)
    prev[j] = j <= max_dist ? (uint32_t)j : inf;
  for (size_t i = 1u; i <= m; ++i) {
    size_t lo = i > max_dist ? i - max_dist : 1u;
    size_t hi = i + max_dist < n ? i + max_dist : n;
    for (size_t j = 0; j <= n; ++j)
      curr[j] = inf;
    curr[0] = i <= max_dist ? (uint32_t)i : inf;
    uint32_t row_min = curr[0];
    uint8_t ca = a[i - 1u];
    for (size_t j = lo; j <= hi; ++j) {
      uint32_t sub = prev[j - 1u] + (uint32_t)(ca != b[j - 1u]);
      uint32_t val = min3_u32(sub, prev[j] + 1u, curr[j - 1u] + 1u);
      if (val > inf)
        val = inf;
      curr[j] = val;
      if (val < row_min)
        row_min = val;
    }
    if (row_min > max_dist)
      return inf;
    for (size_t j = 0; j <= n; ++j)
      prev[j] = curr[j];
  }
  return prev[n] > max_dist ? inf : prev[n];
}

int main(int argc, char **argv) {
  uint8_t a[40];
  uint8_t b[40];
  uint32_t seed = (uint32_t)argc * 59u + (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 40u; ++i) {
    seed = seed * 1103515245u + 12345u;
    a[i] = (uint8_t)((seed >> 16u) & 7u);
    seed = seed * 1103515245u + 12345u;
    b[i] = (uint8_t)((seed >> 16u) & 7u);
  }
  uint32_t acc = 0u;
  acc += lev_table_2d_index(a, 40u, b, 40u);
  acc += lev_table_2d_pointer(a, 40u, b, 40u);
  acc += lev_two_row_rolling(a, 40u, b, 40u);
  acc += lev_single_row_diag(a, 40u, b, 40u);
  acc += lev_branchless_min3(a, 40u, b, 40u);
  acc += lev_col_major_outer(a, 40u, b, 40u);
  acc += lev_banded_ukkonen(a, 40u, b, 40u, 18u);
  acc += lev_weighted_costs(a, 40u, b, 40u, 2u, 3u, 4u);
  acc += lev_damerau_osa(a, 40u, b, 40u);
  acc += lev_memo_recursive(a, 40u, b, 40u);
  acc += lev_myers_bit_parallel(a, 40u, b, 40u);
  acc += lev_reconstruct_ops_hash(a, 40u, b, 40u);
  acc += lev_two_row_pointer_walk(a, 40u, b, 40u);
  acc += lev_strip_affixes(a, 40u, b, 40u);
  acc += lev_damerau_osa_rolling(a, 40u, b, 40u);
  acc += lev_banded_rolling(a, 40u, b, 40u, 18u);
  return (int)((acc + (uint32_t)(argv[0][0] == 0)) & 0x7fu);
}
