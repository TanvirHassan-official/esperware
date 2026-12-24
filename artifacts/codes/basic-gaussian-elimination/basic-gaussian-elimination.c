#include <stddef.h>
#include <stdint.h>

static const int64_t GE_SCALE = 1024;

// Q10 fixed-point Gaussian elimination: pivoting modes, loop orders, back-substitution.
int64_t gauss_abs(int64_t v) {
  return (v < 0) ? -v : v;
}

void gauss_swap_rows_index(int64_t *a, size_t cols, size_t r1, size_t r2) {
  if (r1 == r2)
    return;
  for (size_t c = 0; c < cols; ++c) {
    int64_t tmp = a[r1 * cols + c];
    a[r1 * cols + c] = a[r2 * cols + c];
    a[r2 * cols + c] = tmp;
  }
}

void gauss_swap_rows_pointer(int64_t *a, size_t cols, size_t r1, size_t r2) {
  if (r1 == r2)
    return;
  int64_t *p1 = a + r1 * cols;
  int64_t *p2 = a + r2 * cols;
  int64_t *end = p1 + cols;
  while (p1 != end) {
    int64_t tmp = *p1;
    *p1++ = *p2;
    *p2++ = tmp;
  }
}

size_t gauss_pivot_partial_abs(const int64_t *a, size_t cols, size_t n,
                               size_t col) {
  size_t best = col;
  int64_t best_val = gauss_abs(a[col * cols + col]);
  for (size_t r = col + 1u; r < n; ++r) {
    int64_t v = gauss_abs(a[r * cols + col]);
    if (v > best_val) {
      best_val = v;
      best = r;
    }
  }
  return best;
}

size_t gauss_pivot_scaled(const int64_t *a, size_t cols, size_t n, size_t col) {
  size_t best = col;
  int64_t best_score = -1;
  for (size_t r = col; r < n; ++r) {
    int64_t row_max = 0;
    for (size_t c = col; c < n; ++c) {
      int64_t v = gauss_abs(a[r * cols + c]);
      if (v > row_max)
        row_max = v;
    }
    if (row_max == 0)
      continue;
    int64_t score = (gauss_abs(a[r * cols + col]) * GE_SCALE) / row_max;
    if (score > best_score) {
      best_score = score;
      best = r;
    }
  }
  return best;
}

int gauss_elim_none(int64_t *a, size_t cols, size_t n) {
  for (size_t k = 0; k < n; ++k) {
    int64_t piv = a[k * cols + k];
    if (piv == 0)
      return 0;
    for (size_t r = k + 1u; r < n; ++r) {
      int64_t factor = (a[r * cols + k] * GE_SCALE) / piv;
      a[r * cols + k] = 0;
      for (size_t c = k + 1u; c < cols; ++c)
        a[r * cols + c] -= (factor * a[k * cols + c]) / GE_SCALE;
    }
  }
  return 1;
}

int gauss_elim_partial_pivot(int64_t *a, size_t cols, size_t n,
                             uint32_t *swaps) {
  *swaps = 0u;
  for (size_t k = 0; k < n; ++k) {
    size_t p = gauss_pivot_partial_abs(a, cols, n, k);
    if (a[p * cols + k] == 0)
      return 0;
    if (p != k) {
      gauss_swap_rows_index(a, cols, p, k);
      *swaps += 1u;
    }
    int64_t piv = a[k * cols + k];
    for (size_t r = k + 1u; r < n; ++r) {
      int64_t factor = (a[r * cols + k] * GE_SCALE) / piv;
      a[r * cols + k] = 0;
      for (size_t c = k + 1u; c < cols; ++c)
        a[r * cols + c] -= (factor * a[k * cols + c]) / GE_SCALE;
    }
  }
  return 1;
}

int gauss_elim_scaled_pivot(int64_t *a, size_t cols, size_t n) {
  for (size_t k = 0; k < n; ++k) {
    size_t p = gauss_pivot_scaled(a, cols, n, k);
    if (a[p * cols + k] == 0)
      return 0;
    gauss_swap_rows_pointer(a, cols, p, k);
    int64_t piv = a[k * cols + k];
    for (size_t r = k + 1u; r < n; ++r) {
      int64_t factor = (a[r * cols + k] * GE_SCALE) / piv;
      a[r * cols + k] = 0;
      for (size_t c = k + 1u; c < cols; ++c)
        a[r * cols + c] -= (factor * a[k * cols + c]) / GE_SCALE;
    }
  }
  return 1;
}

int gauss_elim_row_axpy(int64_t *a, int64_t *b, size_t n) {
  for (size_t k = 0; k < n; ++k) {
    int64_t piv = a[k * n + k];
    if (piv == 0)
      return 0;
    const int64_t *prow = a + k * n;
    for (size_t r = k + 1u; r < n; ++r) {
      int64_t *row = a + r * n;
      int64_t factor = (row[k] * GE_SCALE) / piv;
      row[k] = 0;
      for (size_t c = k + 1u; c < n; ++c)
        row[c] -= (factor * prow[c]) / GE_SCALE;
      b[r] -= (factor * b[k]) / GE_SCALE;
    }
  }
  return 1;
}

int gauss_elim_col_oriented(int64_t *a, int64_t *b, size_t n) {
  for (size_t k = 0; k < n; ++k) {
    int64_t piv = a[k * n + k];
    if (piv == 0)
      return 0;
    for (size_t r = k + 1u; r < n; ++r)
      a[r * n + k] = (a[r * n + k] * GE_SCALE) / piv;
    for (size_t c = k + 1u; c < n; ++c) {
      int64_t top = a[k * n + c];
      for (size_t r = k + 1u; r < n; ++r)
        a[r * n + c] -= (a[r * n + k] * top) / GE_SCALE;
    }
    for (size_t r = k + 1u; r < n; ++r) {
      b[r] -= (a[r * n + k] * b[k]) / GE_SCALE;
      a[r * n + k] = 0;
    }
  }
  return 1;
}

void gauss_back_sub_index(const int64_t *u, const int64_t *b, size_t n,
                          int64_t *x) {
  for (size_t idx = n; idx > 0u; --idx) {
    size_t i = idx - 1u;
    int64_t sum = b[i];
    for (size_t j = i + 1u; j < n; ++j)
      sum -= (u[i * n + j] * x[j]) / GE_SCALE;
    int64_t diag = u[i * n + i];
    x[i] = (diag == 0) ? 0 : (sum * GE_SCALE) / diag;
  }
}

void gauss_back_sub_pointer(const int64_t *aug, size_t cols, size_t n,
                            int64_t *x) {
  for (size_t idx = n; idx > 0u; --idx) {
    size_t i = idx - 1u;
    const int64_t *row = aug + i * cols;
    int64_t sum = row[n];
    const int64_t *xp = x + i + 1u;
    for (const int64_t *ap = row + i + 1u; ap != row + n; ++ap, ++xp)
      sum -= (*ap * *xp) / GE_SCALE;
    x[i] = (row[i] == 0) ? 0 : (sum * GE_SCALE) / row[i];
  }
}

int64_t gauss_det_upper(const int64_t *u, size_t cols, size_t n,
                        uint32_t swaps) {
  int64_t det = (swaps & 1u) ? -GE_SCALE : GE_SCALE;
  for (size_t i = 0; i < n; ++i)
    det = (det * u[i * cols + i]) / GE_SCALE;
  return det;
}

int main(int argc, char **argv) {
  const size_t n = 4u;
  const size_t cols = 5u;
  int64_t aug1[20], aug2[20], aug3[20];
  int64_t a1[16], a2[16], b1[4], b2[4], x1[4], x2[4];
  int64_t seed = (int64_t)(argc & 7);
  for (size_t r = 0; r < n; ++r) {
    for (size_t c = 0; c < n; ++c) {
      int64_t v = (r == c) ? (8 + seed) * GE_SCALE
                           : ((int64_t)((r + c) & 3u) - 1) * (GE_SCALE / 2);
      aug1[r * cols + c] = v;
      aug2[r * cols + c] = v;
      aug3[r * cols + c] = v;
      a1[r * n + c] = v;
      a2[r * n + c] = v;
    }
    int64_t rhs = (int64_t)(r + 2u) * GE_SCALE + seed * 64;
    aug1[r * cols + n] = rhs;
    aug2[r * cols + n] = rhs;
    aug3[r * cols + n] = rhs;
    b1[r] = rhs;
    b2[r] = rhs;
  }
  uint32_t swaps = 0u;
  int ok = gauss_elim_none(aug1, cols, n);
  ok += gauss_elim_partial_pivot(aug2, cols, n, &swaps);
  ok += gauss_elim_scaled_pivot(aug3, cols, n);
  ok += gauss_elim_row_axpy(a1, b1, n);
  ok += gauss_elim_col_oriented(a2, b2, n);
  gauss_back_sub_pointer(aug2, cols, n, x1);
  gauss_back_sub_index(a1, b1, n, x2);
  int64_t det = gauss_det_upper(aug2, cols, n, swaps);
  int64_t acc = ok + det;
  for (size_t i = 0; i < n; ++i)
    acc += x1[i] + x2[i] + b2[i] + aug1[i * cols + n] + aug3[i * cols + n];
  uint64_t mix = (uint64_t)acc ^ (uint64_t)(argv[0][0] == 0);
  return (int)(mix & 0x7fu);
}
