#include <stddef.h>
#include <stdint.h>

static const int64_t GS_SCALE = 1024;

// Q10 fixed-point iterative linear solvers: Gauss-Seidel sweeps, SOR, red-black, Jacobi.
void gs_step_forward(const int64_t *a, const int64_t *b, int64_t *x, size_t n) {
  for (size_t i = 0; i < n; ++i) {
    int64_t sum = b[i];
    const int64_t *row = a + i * n;
    for (size_t j = 0; j < n; ++j) {
      if (j != i)
        sum -= (row[j] * x[j]) / GS_SCALE;
    }
    x[i] = (row[i] == 0) ? 0 : (sum * GS_SCALE) / row[i];
  }
}

void gs_step_backward(const int64_t *a, const int64_t *b, int64_t *x,
                      size_t n) {
  for (size_t idx = n; idx > 0u; --idx) {
    size_t i = idx - 1u;
    int64_t sum = b[i];
    const int64_t *row = a + i * n;
    for (size_t j = 0; j < n; ++j) {
      if (j != i)
        sum -= (row[j] * x[j]) / GS_SCALE;
    }
    x[i] = (row[i] == 0) ? 0 : (sum * GS_SCALE) / row[i];
  }
}

void gs_step_symmetric(const int64_t *a, const int64_t *b, int64_t *x,
                       size_t n) {
  gs_step_forward(a, b, x, n);
  gs_step_backward(a, b, x, n);
}

void gs_step_split_tri(const int64_t *a, const int64_t *b, int64_t *x,
                       size_t n) {
  for (size_t i = 0; i < n; ++i) {
    const int64_t *row = a + i * n;
    int64_t sum = b[i];
    for (size_t j = 0; j < i; ++j)
      sum -= (row[j] * x[j]) / GS_SCALE;
    for (size_t j = i + 1u; j < n; ++j)
      sum -= (row[j] * x[j]) / GS_SCALE;
    x[i] = (row[i] == 0) ? 0 : (sum * GS_SCALE) / row[i];
  }
}

void gs_step_pointer_walk(const int64_t *a, const int64_t *b, int64_t *x,
                          size_t n) {
  const int64_t *row = a;
  for (size_t i = 0; i < n; ++i, row += n) {
    int64_t sum = b[i];
    const int64_t *ap = row;
    const int64_t *diag = row + i;
    const int64_t *xp = x;
    while (ap != diag)
      sum -= (*ap++ * *xp++) / GS_SCALE;
    ap += 1;
    xp += 1;
    const int64_t *end = row + n;
    while (ap != end)
      sum -= (*ap++ * *xp++) / GS_SCALE;
    x[i] = (*diag == 0) ? 0 : (sum * GS_SCALE) / *diag;
  }
}

void gs_step_sor(const int64_t *a, const int64_t *b, int64_t *x, size_t n,
                 int64_t omega) {
  int64_t one_minus = GS_SCALE - omega;
  for (size_t i = 0; i < n; ++i) {
    const int64_t *row = a + i * n;
    int64_t sum = b[i];
    for (size_t j = 0; j < n; ++j) {
      if (j != i)
        sum -= (row[j] * x[j]) / GS_SCALE;
    }
    int64_t gs_val = (row[i] == 0) ? 0 : (sum * GS_SCALE) / row[i];
    x[i] = (one_minus * x[i] + omega * gs_val) / GS_SCALE;
  }
}

void gs_step_red_black(const int64_t *a, const int64_t *b, int64_t *x,
                       size_t n) {
  for (size_t color = 0u; color < 2u; ++color) {
    for (size_t i = color; i < n; i += 2u) {
      const int64_t *row = a + i * n;
      int64_t sum = b[i];
      for (size_t j = 0; j < n; ++j) {
        if (j != i)
          sum -= (row[j] * x[j]) / GS_SCALE;
      }
      x[i] = (row[i] == 0) ? 0 : (sum * GS_SCALE) / row[i];
    }
  }
}

void gs_step_jacobi_cmp(const int64_t *a, const int64_t *b, const int64_t *x_in,
                        int64_t *x_out, size_t n) {
  for (size_t i = 0; i < n; ++i) {
    const int64_t *row = a + i * n;
    int64_t sum = b[i];
    for (size_t j = 0; j < n; ++j) {
      if (j != i)
        sum -= (row[j] * x_in[j]) / GS_SCALE;
    }
    x_out[i] = (row[i] == 0) ? 0 : (sum * GS_SCALE) / row[i];
  }
}

int64_t gs_residual_l1(const int64_t *a, const int64_t *b, const int64_t *x,
                       size_t n) {
  int64_t norm = 0;
  for (size_t i = 0; i < n; ++i) {
    int64_t ax = 0;
    for (size_t j = 0; j < n; ++j)
      ax += (a[i * n + j] * x[j]) / GS_SCALE;
    int64_t r = b[i] - ax;
    norm += (r < 0) ? -r : r;
  }
  return norm;
}

int64_t gs_residual_linf(const int64_t *a, const int64_t *b, const int64_t *x,
                         size_t n) {
  int64_t best = 0;
  for (size_t i = 0; i < n; ++i) {
    int64_t ax = 0;
    for (size_t j = 0; j < n; ++j)
      ax += (a[i * n + j] * x[j]) / GS_SCALE;
    int64_t r = b[i] - ax;
    int64_t ar = (r < 0) ? -r : r;
    if (ar > best)
      best = ar;
  }
  return best;
}

size_t gs_solve_tol(const int64_t *a, const int64_t *b, int64_t *x, size_t n,
                    size_t max_iters, int64_t tol) {
  for (size_t it = 0; it < max_iters; ++it) {
    gs_step_forward(a, b, x, n);
    if (gs_residual_linf(a, b, x, n) <= tol)
      return it + 1u;
  }
  return max_iters;
}

int main(int argc, char **argv) {
  const size_t n = 6u;
  int64_t a[36], b[6];
  int64_t x_fwd[6], x_bwd[6], x_sym[6], x_spl[6], x_ptr[6];
  int64_t x_sor[6], x_rb[6], x_jac[6], x_tol[6];
  int64_t seed = (int64_t)(argc & 7);
  for (size_t r = 0; r < n; ++r) {
    for (size_t c = 0; c < n; ++c) {
      if (r == c)
        a[r * n + c] = (10 + seed) * GS_SCALE;
      else if (r + 1u == c || c + 1u == r)
        a[r * n + c] = -GS_SCALE;
      else
        a[r * n + c] = (int64_t)((r + c) & 1u) * (GS_SCALE / 4);
    }
    b[r] = (int64_t)(r + 1u) * GS_SCALE + seed * 48;
    x_fwd[r] = x_bwd[r] = x_sym[r] = x_spl[r] = x_ptr[r] = 0;
    x_sor[r] = x_rb[r] = x_jac[r] = x_tol[r] = 0;
  }
  for (size_t it = 0; it < 4u; ++it) {
    gs_step_forward(a, b, x_fwd, n);
    gs_step_backward(a, b, x_bwd, n);
    gs_step_symmetric(a, b, x_sym, n);
    gs_step_split_tri(a, b, x_spl, n);
    gs_step_pointer_walk(a, b, x_ptr, n);
    gs_step_sor(a, b, x_sor, n, 1152);
    gs_step_red_black(a, b, x_rb, n);
  }
  gs_step_jacobi_cmp(a, b, x_fwd, x_jac, n);
  size_t iters = gs_solve_tol(a, b, x_tol, n, 8u, 16);
  int64_t acc = (int64_t)iters + gs_residual_l1(a, b, x_fwd, n) +
                gs_residual_linf(a, b, x_sor, n);
  for (size_t i = 0; i < n; ++i)
    acc += x_fwd[i] + x_bwd[i] + x_sym[i] + x_spl[i] + x_ptr[i] + x_sor[i] +
           x_rb[i] + x_jac[i] + x_tol[i];
  uint64_t mix = (uint64_t)acc ^ (uint64_t)(argv[0][0] == 0);
  return (int)(mix & 0x7fu);
}
