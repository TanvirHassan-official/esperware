#include <stddef.h>
#include <stdint.h>

#define CSR_ROWS 12u
#define CSR_COLS 12u
#define CSR_MAX_NNZ 144u

struct csr_matrix {
  const uint32_t *row_ptr;
  const uint32_t *col_idx;
  const int64_t *values;
  uint32_t rows;
  uint32_t cols;
};

/* Contrasts CSR construction, lookup, SpMV loop shapes, transpose to CSC, and sparse row ops. */

static uint32_t csr_build_from_dense(const int64_t *dense, uint32_t rows, uint32_t cols,
                                     uint32_t *row_ptr, uint32_t *col_idx, int64_t *values) {
  uint32_t nnz = 0u;
  row_ptr[0] = 0u;
  for (uint32_t r = 0u; r < rows; ++r) {
    size_t base = (size_t)r * (size_t)cols;
    for (uint32_t c = 0u; c < cols; ++c) {
      int64_t v = dense[base + (size_t)c];
      if (v != 0) {
        col_idx[nnz] = c;
        values[nnz] = v;
        ++nnz;
      }
    }
    row_ptr[r + 1u] = nnz;
  }
  return nnz;
}

static int64_t csr_get_linear(const struct csr_matrix *m, uint32_t r, uint32_t c) {
  uint32_t begin = m->row_ptr[r];
  uint32_t end = m->row_ptr[r + 1u];
  for (uint32_t p = begin; p < end; ++p) {
    if (m->col_idx[p] == c) {
      return m->values[p];
    }
  }
  return 0;
}

static int64_t csr_get_binary(const struct csr_matrix *m, uint32_t r, uint32_t c) {
  uint32_t lo = m->row_ptr[r];
  uint32_t hi = m->row_ptr[r + 1u];
  while (lo < hi) {
    uint32_t mid = lo + (hi - lo) / 2u;
    uint32_t col = m->col_idx[mid];
    if (col < c) {
      lo = mid + 1u;
    } else if (col > c) {
      hi = mid;
    } else {
      return m->values[mid];
    }
  }
  return 0;
}

static uint32_t csr_row_nnz(const struct csr_matrix *m, uint32_t r) {
  return m->row_ptr[r + 1u] - m->row_ptr[r];
}

static uint64_t csr_spmv_indexed(const struct csr_matrix *m, const int64_t *x, int64_t *y) {
  uint64_t acc = 0u;
  for (uint32_t r = 0u; r < m->rows; ++r) {
    int64_t sum = 0;
    uint32_t begin = m->row_ptr[r];
    uint32_t end = m->row_ptr[r + 1u];
    for (uint32_t p = begin; p < end; ++p) {
      sum += m->values[p] * x[m->col_idx[p]];
    }
    y[r] = sum;
    acc += (uint64_t)sum;
  }
  return acc;
}

static uint64_t csr_spmv_unrolled2(const struct csr_matrix *m, const int64_t *x, int64_t *y) {
  uint64_t acc = 0u;
  for (uint32_t r = 0u; r < m->rows; ++r) {
    int64_t s0 = 0;
    int64_t s1 = 0;
    uint32_t p = m->row_ptr[r];
    uint32_t end = m->row_ptr[r + 1u];
    for (; p + 1u < end; p += 2u) {
      s0 += m->values[p] * x[m->col_idx[p]];
      s1 += m->values[p + 1u] * x[m->col_idx[p + 1u]];
    }
    int64_t sum = s0 + s1;
    if (p < end) {
      sum += m->values[p] * x[m->col_idx[p]];
    }
    y[r] = sum;
    acc += (uint64_t)sum;
  }
  return acc;
}

static uint64_t csr_extract_diagonal(const struct csr_matrix *m, int64_t *diag) {
  uint32_t limit = m->rows < m->cols ? m->rows : m->cols;
  uint64_t trace = 0u;
  for (uint32_t i = 0u; i < limit; ++i) {
    diag[i] = csr_get_binary(m, i, i);
    trace += (uint64_t)diag[i];
  }
  return trace;
}

static uint64_t csr_row_abs_sum(const struct csr_matrix *m, uint32_t r) {
  uint64_t norm = 0u;
  uint32_t begin = m->row_ptr[r];
  uint32_t end = m->row_ptr[r + 1u];
  for (uint32_t p = begin; p < end; ++p) {
    int64_t v = m->values[p];
    norm += v < 0 ? (uint64_t)(-v) : (uint64_t)v;
  }
  return norm;
}

static uint32_t csr_max_row_nnz(const struct csr_matrix *m) {
  uint32_t best = 0u;
  for (uint32_t r = 0u; r < m->rows; ++r) {
    uint32_t len = m->row_ptr[r + 1u] - m->row_ptr[r];
    if (len > best) {
      best = len;
    }
  }
  return best;
}

static uint32_t csr_transpose_to_csc(const struct csr_matrix *m, uint32_t *col_ptr,
                                     uint32_t *row_idx, int64_t *vals) {
  uint32_t cursor[CSR_COLS + 1u];
  for (uint32_t c = 0u; c <= m->cols; ++c) {
    col_ptr[c] = 0u;
  }
  uint32_t nnz = m->row_ptr[m->rows];
  for (uint32_t p = 0u; p < nnz; ++p) {
    col_ptr[m->col_idx[p] + 1u] += 1u;
  }
  for (uint32_t c = 0u; c < m->cols; ++c) {
    col_ptr[c + 1u] += col_ptr[c];
    cursor[c] = col_ptr[c];
  }
  for (uint32_t r = 0u; r < m->rows; ++r) {
    for (uint32_t p = m->row_ptr[r]; p < m->row_ptr[r + 1u]; ++p) {
      uint32_t dst = cursor[m->col_idx[p]]++;
      row_idx[dst] = r;
      vals[dst] = m->values[p];
    }
  }
  return nnz;
}

static uint64_t csr_dot_rows(const struct csr_matrix *m, uint32_t r1, uint32_t r2) {
  uint32_t p1 = m->row_ptr[r1];
  uint32_t e1 = m->row_ptr[r1 + 1u];
  uint32_t p2 = m->row_ptr[r2];
  uint32_t e2 = m->row_ptr[r2 + 1u];
  int64_t dot = 0;
  while (p1 < e1 && p2 < e2) {
    uint32_t c1 = m->col_idx[p1];
    uint32_t c2 = m->col_idx[p2];
    if (c1 < c2) {
      ++p1;
    } else if (c2 < c1) {
      ++p2;
    } else {
      dot += m->values[p1] * m->values[p2];
      ++p1;
      ++p2;
    }
  }
  return (uint64_t)dot;
}

static uint64_t csr_scale_values(uint32_t nnz, int64_t *values, int64_t factor) {
  uint64_t acc = 0u;
  for (uint32_t p = 0u; p < nnz; ++p) {
    values[p] *= factor;
    acc += (uint64_t)values[p];
  }
  return acc;
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  int64_t dense[CSR_ROWS * CSR_COLS];
  uint32_t row_ptr[CSR_ROWS + 1u];
  uint32_t col_idx[CSR_MAX_NNZ];
  int64_t values[CSR_MAX_NNZ];
  uint32_t col_ptr[CSR_COLS + 1u];
  uint32_t csc_row[CSR_MAX_NNZ];
  int64_t csc_val[CSR_MAX_NNZ];
  int64_t x[CSR_COLS];
  int64_t y1[CSR_ROWS];
  int64_t y2[CSR_ROWS];
  int64_t diag[CSR_ROWS];

  for (uint32_t r = 0u; r < CSR_ROWS; ++r) {
    for (uint32_t c = 0u; c < CSR_COLS; ++c) {
      uint32_t h = (r * 5u + c * 9u + seed) % 7u;
      int64_t v = h < 3u ? (int64_t)((r + c + seed) % 11u) - 5 : 0;
      dense[(size_t)r * (size_t)CSR_COLS + (size_t)c] = v;
    }
  }
  for (uint32_t c = 0u; c < CSR_COLS; ++c) {
    x[c] = (int64_t)((c * 3u + seed) % 9u) - 4;
  }

  uint32_t nnz = csr_build_from_dense(dense, CSR_ROWS, CSR_COLS, row_ptr, col_idx, values);
  struct csr_matrix mat;
  mat.row_ptr = row_ptr;
  mat.col_idx = col_idx;
  mat.values = values;
  mat.rows = CSR_ROWS;
  mat.cols = CSR_COLS;

  uint32_t r0 = seed % CSR_ROWS;
  uint32_t r1 = (r0 + 1u) % CSR_ROWS;
  uint32_t c0 = (seed * 3u) % CSR_COLS;
  uint64_t acc = nnz;

  acc += (uint64_t)csr_get_linear(&mat, r0, c0);
  acc += (uint64_t)csr_get_binary(&mat, r0, c0);
  acc += csr_row_nnz(&mat, r0);
  acc += csr_spmv_indexed(&mat, x, y1);
  acc += csr_spmv_unrolled2(&mat, x, y2);
  acc += csr_extract_diagonal(&mat, diag);
  acc += csr_row_abs_sum(&mat, r0);
  acc += csr_max_row_nnz(&mat);
  acc += csr_transpose_to_csc(&mat, col_ptr, csc_row, csc_val);
  acc += csr_dot_rows(&mat, r0, r1);
  acc += csr_scale_values(nnz, values, 2);

  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
