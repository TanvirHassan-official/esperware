#include <stddef.h>
#include <stdint.h>

static const int64_t GS_Q = 1024;

// Q10 fixed-point Gram-Schmidt: CGS, MGS, two-pass reorthogonalization, QR, orthogonality check.
uint64_t gram_isqrt_u64(uint64_t n) {
  uint64_t res = 0u;
  uint64_t bit = 1ull << 62u;
  while (bit > n)
    bit >>= 2u;
  while (bit != 0u) {
    if (n >= res + bit) {
      n -= res + bit;
      res = (res >> 1u) + bit;
    } else {
      res >>= 1u;
    }
    bit >>= 2u;
  }
  return res;
}

int64_t gram_dot_index(const int64_t *a, const int64_t *b, size_t dim) {
  int64_t sum = 0;
  for (size_t i = 0; i < dim; ++i)
    sum += (a[i] * b[i]) / GS_Q;
  return sum;
}

int64_t gram_dot_pointer(const int64_t *a, const int64_t *b, size_t dim) {
  int64_t sum = 0;
  const int64_t *end = a + dim;
  while (a != end)
    sum += (*a++ * *b++) / GS_Q;
  return sum;
}

int64_t gram_norm_q(const int64_t *v, size_t dim) {
  uint64_t sq = 0u;
  for (size_t i = 0; i < dim; ++i) {
    uint64_t av = (uint64_t)((v[i] < 0) ? -v[i] : v[i]);
    sq += av * av;
  }
  return (int64_t)gram_isqrt_u64(sq);
}

int64_t gram_proj_scalar(const int64_t *u, const int64_t *v, size_t dim) {
  int64_t uu = gram_dot_index(u, u, dim);
  if (uu == 0)
    return 0;
  return (gram_dot_index(u, v, dim) * GS_Q) / uu;
}

void gram_subtract_proj(int64_t *v, const int64_t *u, int64_t coeff,
                        size_t dim) {
  for (size_t i = 0; i < dim; ++i)
    v[i] -= (coeff * u[i]) / GS_Q;
}

int64_t gram_normalize_vec(int64_t *v, size_t dim) {
  int64_t norm = gram_norm_q(v, dim);
  if (norm == 0)
    return 0;
  for (size_t i = 0; i < dim; ++i)
    v[i] = (v[i] * GS_Q) / norm;
  return norm;
}

void gram_classical(const int64_t *in_cols, int64_t *q_cols, size_t dim,
                    size_t k) {
  for (size_t j = 0; j < k; ++j) {
    const int64_t *vj = in_cols + j * dim;
    int64_t *qj = q_cols + j * dim;
    for (size_t d = 0; d < dim; ++d)
      qj[d] = vj[d];
    for (size_t i = 0; i < j; ++i) {
      int64_t coeff = gram_dot_pointer(q_cols + i * dim, vj, dim);
      gram_subtract_proj(qj, q_cols + i * dim, coeff, dim);
    }
    (void)gram_normalize_vec(qj, dim);
  }
}

void gram_modified(const int64_t *in_cols, int64_t *q_cols, size_t dim,
                   size_t k) {
  for (size_t j = 0; j < k; ++j) {
    const int64_t *vj = in_cols + j * dim;
    int64_t *qj = q_cols + j * dim;
    for (size_t d = 0; d < dim; ++d)
      qj[d] = vj[d];
    for (size_t i = 0; i < j; ++i) {
      int64_t coeff = gram_dot_index(q_cols + i * dim, qj, dim);
      gram_subtract_proj(qj, q_cols + i * dim, coeff, dim);
    }
    (void)gram_normalize_vec(qj, dim);
  }
}

void gram_reorthogonalize(const int64_t *in_cols, int64_t *q_cols, size_t dim,
                          size_t k) {
  for (size_t j = 0; j < k; ++j) {
    const int64_t *vj = in_cols + j * dim;
    int64_t *qj = q_cols + j * dim;
    for (size_t d = 0; d < dim; ++d)
      qj[d] = vj[d];
    for (size_t pass = 0u; pass < 2u; ++pass) {
      for (size_t i = 0; i < j; ++i) {
        int64_t coeff = gram_dot_index(q_cols + i * dim, qj, dim);
        gram_subtract_proj(qj, q_cols + i * dim, coeff, dim);
      }
    }
    (void)gram_normalize_vec(qj, dim);
  }
}

void gram_qr_factor(const int64_t *in_cols, int64_t *q_cols, int64_t *r_mat,
                    size_t dim, size_t k) {
  for (size_t i = 0; i < k * k; ++i)
    r_mat[i] = 0;
  for (size_t j = 0; j < k; ++j) {
    int64_t *qj = q_cols + j * dim;
    for (size_t d = 0; d < dim; ++d)
      qj[d] = in_cols[j * dim + d];
    for (size_t i = 0; i < j; ++i) {
      int64_t rij = gram_dot_index(q_cols + i * dim, qj, dim);
      r_mat[i * k + j] = rij;
      gram_subtract_proj(qj, q_cols + i * dim, rij, dim);
    }
    r_mat[j * k + j] = gram_normalize_vec(qj, dim);
  }
}

int64_t gram_orthogonality_error(const int64_t *q_cols, size_t dim, size_t k) {
  int64_t max_err = 0;
  for (size_t i = 0; i < k; ++i) {
    for (size_t j = i + 1u; j < k; ++j) {
      int64_t d = gram_dot_index(q_cols + i * dim, q_cols + j * dim, dim);
      int64_t ad = (d < 0) ? -d : d;
      if (ad > max_err)
        max_err = ad;
    }
  }
  return max_err;
}

int main(int argc, char **argv) {
  const size_t dim = 4u;
  const size_t k = 4u;
  int64_t cols[16], q_cgs[16], q_mgs[16], q_reo[16], q_qr[16], r_mat[16];
  int64_t seed = (int64_t)(argc & 7);
  for (size_t j = 0; j < k; ++j) {
    for (size_t d = 0; d < dim; ++d) {
      int64_t base = (j == d) ? 4 * GS_Q : (int64_t)((j + d) & 1u) * (GS_Q / 2);
      cols[j * dim + d] = base + seed * 64 + (int64_t)(j * 32u);
    }
  }
  gram_classical(cols, q_cgs, dim, k);
  gram_modified(cols, q_mgs, dim, k);
  gram_reorthogonalize(cols, q_reo, dim, k);
  gram_qr_factor(cols, q_qr, r_mat, dim, k);
  int64_t proj = gram_proj_scalar(cols, cols + dim, dim);
  int64_t err_c = gram_orthogonality_error(q_cgs, dim, k);
  int64_t err_m = gram_orthogonality_error(q_mgs, dim, k);
  int64_t err_r = gram_orthogonality_error(q_reo, dim, k);
  int64_t acc = proj + err_c + err_m + err_r;
  for (size_t i = 0; i < dim * k; ++i)
    acc += q_cgs[i] + q_mgs[i] + q_reo[i] + q_qr[i] + r_mat[i];
  uint64_t mix = (uint64_t)acc ^ (uint64_t)(argv[0][0] == 0);
  return (int)(mix & 0x7fu);
}
