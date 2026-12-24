#include <stddef.h>
#include <stdint.h>

// Contrasts matrix-multiply loop orders, tiling, unrolling, transposition, and pointer walks.
void matmul_ijk(const int32_t *a, const int32_t *b, int32_t *c, size_t n) {
  for (size_t i = 0; i < n; ++i) {
    for (size_t j = 0; j < n; ++j) {
      int32_t sum = 0;
      for (size_t k = 0; k < n; ++k)
        sum += a[i * n + k] * b[k * n + j];
      c[i * n + j] = sum;
    }
  }
}

void matmul_ikj(const int32_t *a, const int32_t *b, int32_t *c, size_t n) {
  for (size_t i = 0; i < n * n; ++i)
    c[i] = 0;
  for (size_t i = 0; i < n; ++i) {
    for (size_t k = 0; k < n; ++k) {
      int32_t aik = a[i * n + k];
      for (size_t j = 0; j < n; ++j)
        c[i * n + j] += aik * b[k * n + j];
    }
  }
}

void matmul_jki(const int32_t *a, const int32_t *b, int32_t *c, size_t n) {
  for (size_t i = 0; i < n * n; ++i)
    c[i] = 0;
  for (size_t j = 0; j < n; ++j) {
    for (size_t k = 0; k < n; ++k) {
      int32_t bkj = b[k * n + j];
      for (size_t i = 0; i < n; ++i)
        c[i * n + j] += a[i * n + k] * bkj;
    }
  }
}

void matmul_kij(const int32_t *a, const int32_t *b, int32_t *c, size_t n) {
  for (size_t i = 0; i < n * n; ++i)
    c[i] = 0;
  for (size_t k = 0; k < n; ++k) {
    for (size_t i = 0; i < n; ++i) {
      int32_t aik = a[i * n + k];
      for (size_t j = 0; j < n; ++j)
        c[i * n + j] += aik * b[k * n + j];
    }
  }
}

void matmul_transpose_b(const int32_t *a, const int32_t *b, int32_t *c,
                        size_t n) {
  int32_t bt[64];
  for (size_t r = 0; r < n; ++r) {
    for (size_t col = 0; col < n; ++col)
      bt[col * n + r] = b[r * n + col];
  }
  for (size_t i = 0; i < n; ++i) {
    for (size_t j = 0; j < n; ++j) {
      int32_t sum = 0;
      for (size_t k = 0; k < n; ++k)
        sum += a[i * n + k] * bt[j * n + k];
      c[i * n + j] = sum;
    }
  }
}

void matmul_pointer_walk(const int32_t *a, const int32_t *b, int32_t *c,
                         size_t n) {
  for (size_t i = 0; i < n; ++i) {
    const int32_t *arow = a + i * n;
    int32_t *crow = c + i * n;
    for (size_t j = 0; j < n; ++j) {
      const int32_t *ap = arow;
      const int32_t *bp = b + j;
      const int32_t *end = arow + n;
      int32_t sum = 0;
      while (ap != end) {
        sum += *ap++ * *bp;
        bp += n;
      }
      crow[j] = sum;
    }
  }
}

void matmul_unrolled_k4(const int32_t *a, const int32_t *b, int32_t *c,
                        size_t n) {
  for (size_t i = 0; i < n; ++i) {
    for (size_t j = 0; j < n; ++j) {
      int32_t sum = 0;
      size_t k = 0u;
      for (; k + 4u <= n; k += 4u) {
        sum += a[i * n + k] * b[k * n + j];
        sum += a[i * n + k + 1u] * b[(k + 1u) * n + j];
        sum += a[i * n + k + 2u] * b[(k + 2u) * n + j];
        sum += a[i * n + k + 3u] * b[(k + 3u) * n + j];
      }
      for (; k < n; ++k)
        sum += a[i * n + k] * b[k * n + j];
      c[i * n + j] = sum;
    }
  }
}

void matmul_blocked_tile(const int32_t *a, const int32_t *b, int32_t *c,
                         size_t n, size_t tile) {
  for (size_t i = 0; i < n * n; ++i)
    c[i] = 0;
  for (size_t ii = 0; ii < n; ii += tile) {
    for (size_t kk = 0; kk < n; kk += tile) {
      for (size_t jj = 0; jj < n; jj += tile) {
        size_t i_end = (ii + tile < n) ? ii + tile : n;
        size_t k_end = (kk + tile < n) ? kk + tile : n;
        size_t j_end = (jj + tile < n) ? jj + tile : n;
        for (size_t i = ii; i < i_end; ++i) {
          for (size_t k = kk; k < k_end; ++k) {
            int32_t aik = a[i * n + k];
            for (size_t j = jj; j < j_end; ++j)
              c[i * n + j] += aik * b[k * n + j];
          }
        }
      }
    }
  }
}

void matmul_rect(const int32_t *a, const int32_t *b, int32_t *c, size_t m,
                 size_t k_dim, size_t p) {
  for (size_t i = 0; i < m; ++i) {
    for (size_t j = 0; j < p; ++j) {
      int32_t sum = 0;
      for (size_t k = 0; k < k_dim; ++k)
        sum += a[i * k_dim + k] * b[k * p + j];
      c[i * p + j] = sum;
    }
  }
}

void matmul_vec_dot(const int32_t *a, const int32_t *x, int32_t *y, size_t rows,
                    size_t cols) {
  for (size_t r = 0; r < rows; ++r) {
    int32_t sum = 0;
    const int32_t *row = a + r * cols;
    for (size_t c = 0; c < cols; ++c)
      sum += row[c] * x[c];
    y[r] = sum;
  }
}

void matmul_outer_product(const int32_t *u, const int32_t *v, int32_t *out,
                          size_t n) {
  for (size_t i = 0; i < n; ++i) {
    int32_t ui = u[i];
    for (size_t j = 0; j < n; ++j)
      out[i * n + j] = ui * v[j];
  }
}

void matmul_gram_symmetric(const int32_t *a, int32_t *out, size_t n) {
  for (size_t i = 0; i < n; ++i) {
    for (size_t j = i; j < n; ++j) {
      int32_t sum = 0;
      for (size_t k = 0; k < n; ++k)
        sum += a[i * n + k] * a[j * n + k];
      out[i * n + j] = sum;
      out[j * n + i] = sum;
    }
  }
}

int main(int argc, char **argv) {
  const size_t n = 8u;
  int32_t a[64], b[64], c[64], acc_mat[64], x[8], y[8];
  int32_t seed = (int32_t)(argc & 15);
  for (size_t i = 0; i < 64u; ++i) {
    a[i] = (int32_t)((i * 3u + (size_t)seed) & 7u) - 3;
    b[i] = (int32_t)((i * 5u + (size_t)seed) & 7u) - 2;
    acc_mat[i] = 0;
  }
  for (size_t i = 0; i < n; ++i)
    x[i] = (int32_t)i - (seed & 3);
  matmul_ijk(a, b, c, n);
  for (size_t i = 0; i < 64u; ++i)
    acc_mat[i] += c[i];
  matmul_ikj(a, b, c, n);
  for (size_t i = 0; i < 64u; ++i)
    acc_mat[i] += c[i];
  matmul_jki(a, b, c, n);
  for (size_t i = 0; i < 64u; ++i)
    acc_mat[i] += c[i];
  matmul_kij(a, b, c, n);
  for (size_t i = 0; i < 64u; ++i)
    acc_mat[i] += c[i];
  matmul_transpose_b(a, b, c, n);
  for (size_t i = 0; i < 64u; ++i)
    acc_mat[i] += c[i];
  matmul_pointer_walk(a, b, c, n);
  for (size_t i = 0; i < 64u; ++i)
    acc_mat[i] += c[i];
  matmul_unrolled_k4(a, b, c, n);
  for (size_t i = 0; i < 64u; ++i)
    acc_mat[i] += c[i];
  matmul_blocked_tile(a, b, c, n, 4u);
  for (size_t i = 0; i < 64u; ++i)
    acc_mat[i] += c[i];
  matmul_rect(a, b, c, 4u, 8u, 4u);
  for (size_t i = 0; i < 16u; ++i)
    acc_mat[i] += c[i];
  matmul_vec_dot(a, x, y, n, n);
  matmul_outer_product(x, y, c, n);
  for (size_t i = 0; i < 64u; ++i)
    acc_mat[i] += c[i];
  matmul_gram_symmetric(a, c, n);
  uint32_t sum = (uint32_t)(argv[0][0] == 0);
  for (size_t i = 0; i < 64u; ++i)
    sum += (uint32_t)acc_mat[i] + (uint32_t)c[i];
  return (int)(sum & 0x7fu);
}
