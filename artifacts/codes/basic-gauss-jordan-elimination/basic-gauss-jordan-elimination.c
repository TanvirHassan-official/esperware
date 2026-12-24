#include <stddef.h>
#include <stdint.h>

static const int64_t GJ_SCALE = 1024;

// Q10 fixed-point Gauss-Jordan elimination: branching vs split loops, solve, RREF, inverse.
size_t gj_find_pivot_row(const int64_t *m, size_t cols, size_t rows, size_t r0,
                         size_t col) {
  size_t best = r0;
  int64_t best_abs = (m[r0 * cols + col] < 0) ? -m[r0 * cols + col]
                                              : m[r0 * cols + col];
  for (size_t r = r0 + 1u; r < rows; ++r) {
    int64_t v = m[r * cols + col];
    int64_t av = (v < 0) ? -v : v;
    if (av > best_abs) {
      best_abs = av;
      best = r;
    }
  }
  return best;
}

void gj_swap_rows(int64_t *m, size_t cols, size_t r1, size_t r2) {
  if (r1 == r2)
    return;
  for (size_t c = 0; c < cols; ++c) {
    int64_t t = m[r1 * cols + c];
    m[r1 * cols + c] = m[r2 * cols + c];
    m[r2 * cols + c] = t;
  }
}

void gj_scale_pivot_row(int64_t *m, size_t cols, size_t prow, size_t pcol) {
  int64_t piv = m[prow * cols + pcol];
  if (piv == 0)
    return;
  int64_t *row = m + prow * cols;
  for (size_t c = pcol; c < cols; ++c)
    row[c] = (row[c] * GJ_SCALE) / piv;
}

void gj_elim_single_col_branch(int64_t *m, size_t cols, size_t rows,
                               size_t prow, size_t pcol) {
  const int64_t *piv_row = m + prow * cols;
  for (size_t r = 0; r < rows; ++r) {
    if (r == prow)
      continue;
    int64_t *row = m + r * cols;
    int64_t factor = row[pcol];
    for (size_t c = pcol; c < cols; ++c)
      row[c] -= (factor * piv_row[c]) / GJ_SCALE;
  }
}

void gj_elim_split_above_below(int64_t *m, size_t cols, size_t rows,
                               size_t prow, size_t pcol) {
  const int64_t *piv_row = m + prow * cols;
  for (size_t r = 0; r < prow; ++r) {
    int64_t *row = m + r * cols;
    int64_t factor = row[pcol];
    for (size_t c = pcol; c < cols; ++c)
      row[c] -= (factor * piv_row[c]) / GJ_SCALE;
  }
  for (size_t r = prow + 1u; r < rows; ++r) {
    int64_t *row = m + r * cols;
    int64_t factor = row[pcol];
    for (size_t c = pcol; c < cols; ++c)
      row[c] -= (factor * piv_row[c]) / GJ_SCALE;
  }
}

int gj_solve_augmented(int64_t *aug, size_t n) {
  size_t cols = n + 1u;
  for (size_t k = 0; k < n; ++k) {
    size_t p = gj_find_pivot_row(aug, cols, n, k, k);
    if (aug[p * cols + k] == 0)
      return 0;
    gj_swap_rows(aug, cols, p, k);
    gj_scale_pivot_row(aug, cols, k, k);
    gj_elim_split_above_below(aug, cols, n, k, k);
  }
  return 1;
}

int gj_solve_separate_rhs(int64_t *a, int64_t *b, size_t n) {
  for (size_t k = 0; k < n; ++k) {
    size_t p = gj_find_pivot_row(a, n, n, k, k);
    if (a[p * n + k] == 0)
      return 0;
    if (p != k) {
      gj_swap_rows(a, n, p, k);
      int64_t tb = b[p];
      b[p] = b[k];
      b[k] = tb;
    }
    int64_t piv = a[k * n + k];
    for (size_t c = k; c < n; ++c)
      a[k * n + c] = (a[k * n + c] * GJ_SCALE) / piv;
    b[k] = (b[k] * GJ_SCALE) / piv;
    for (size_t r = 0; r < n; ++r) {
      if (r == k)
        continue;
      int64_t factor = a[r * n + k];
      for (size_t c = k; c < n; ++c)
        a[r * n + c] -= (factor * a[k * n + c]) / GJ_SCALE;
      b[r] -= (factor * b[k]) / GJ_SCALE;
    }
  }
  return 1;
}

size_t gj_rref_full(int64_t *m, size_t rows, size_t cols) {
  size_t r = 0u;
  for (size_t c = 0; c < cols && r < rows; ++c) {
    size_t p = gj_find_pivot_row(m, cols, rows, r, c);
    if (m[p * cols + c] == 0)
      continue;
    gj_swap_rows(m, cols, p, r);
    gj_scale_pivot_row(m, cols, r, c);
    gj_elim_single_col_branch(m, cols, rows, r, c);
    r += 1u;
  }
  return r;
}

int gj_invert_augmented(const int64_t *a, size_t n, int64_t *inv) {
  int64_t work[32];
  size_t cols = 2u * n;
  for (size_t r = 0; r < n; ++r) {
    for (size_t c = 0; c < n; ++c) {
      work[r * cols + c] = a[r * n + c];
      work[r * cols + n + c] = (r == c) ? GJ_SCALE : 0;
    }
  }
  for (size_t k = 0; k < n; ++k) {
    size_t p = gj_find_pivot_row(work, cols, n, k, k);
    if (work[p * cols + k] == 0)
      return 0;
    gj_swap_rows(work, cols, p, k);
    gj_scale_pivot_row(work, cols, k, k);
    gj_elim_split_above_below(work, cols, n, k, k);
  }
  for (size_t r = 0; r < n; ++r) {
    for (size_t c = 0; c < n; ++c)
      inv[r * n + c] = work[r * cols + n + c];
  }
  return 1;
}

size_t gj_rank_from_rref(const int64_t *rref, size_t rows, size_t cols) {
  size_t rank = 0u;
  for (size_t r = 0; r < rows; ++r) {
    for (size_t c = 0; c < cols; ++c) {
      if (rref[r * cols + c] != 0) {
        rank += 1u;
        break;
      }
    }
  }
  return rank;
}

size_t gj_nullity_from_rref(const int64_t *rref, size_t rows, size_t cols) {
  size_t rank = gj_rank_from_rref(rref, rows, cols);
  return (cols >= rank) ? (cols - rank) : 0u;
}

int main(int argc, char **argv) {
  const size_t n = 4u;
  int64_t a[16], a_sep[16], b_sep[4], aug[20], inv[16], rect[15];
  int64_t seed = (int64_t)(argc & 7);
  for (size_t r = 0; r < n; ++r) {
    for (size_t c = 0; c < n; ++c) {
      int64_t v = (r == c) ? (7 + seed) * GJ_SCALE
                           : ((int64_t)((r * 2u + c) & 3u) - 1) * (GJ_SCALE / 4);
      a[r * n + c] = v;
      a_sep[r * n + c] = v;
      aug[r * (n + 1u) + c] = v;
    }
    int64_t rhs = (int64_t)(r + 1u) * GJ_SCALE + seed * 32;
    b_sep[r] = rhs;
    aug[r * (n + 1u) + n] = rhs;
  }
  for (size_t r = 0; r < 3u; ++r) {
    for (size_t c = 0; c < 5u; ++c)
      rect[r * 5u + c] = (int64_t)(((r + 1u) * (c + 1u) + (size_t)seed) & 7u) *
                         (GJ_SCALE / 2);
  }
  int ok1 = gj_solve_augmented(aug, n);
  int ok2 = gj_solve_separate_rhs(a_sep, b_sep, n);
  int ok3 = gj_invert_augmented(a, n, inv);
  size_t pivs = gj_rref_full(rect, 3u, 5u);
  size_t rank = gj_rank_from_rref(rect, 3u, 5u);
  size_t nullity = gj_nullity_from_rref(rect, 3u, 5u);
  int64_t acc = (int64_t)(ok1 + ok2 + ok3) + (int64_t)(pivs + rank + nullity);
  for (size_t i = 0; i < n; ++i)
    acc += aug[i * (n + 1u) + n] + b_sep[i] + inv[i * n + i];
  uint64_t mix = (uint64_t)acc ^ (uint64_t)(argv[0][0] == 0);
  return (int)(mix & 0x7fu);
}
