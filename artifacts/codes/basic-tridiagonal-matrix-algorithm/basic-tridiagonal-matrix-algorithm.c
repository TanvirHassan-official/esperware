#include <stddef.h>
#include <stdint.h>

static const int64_t TDMA_SCALE = 1024;

// Q10 fixed-point Thomas algorithm variants: in-place, split buffers, Toeplitz, symmetric, cyclic.
int tdma_solve_in_place(const int64_t *sub, const int64_t *diag, int64_t *sup,
                        int64_t *rhs, size_t n) {
  if (n == 0u || diag[0] == 0)
    return 0;
  sup[0] = (sup[0] * TDMA_SCALE) / diag[0];
  rhs[0] = (rhs[0] * TDMA_SCALE) / diag[0];
  for (size_t i = 1u; i < n; ++i) {
    int64_t denom = diag[i] - (sub[i] * sup[i - 1u]) / TDMA_SCALE;
    if (denom == 0)
      return 0;
    if (i + 1u < n)
      sup[i] = (sup[i] * TDMA_SCALE) / denom;
    rhs[i] = ((rhs[i] - (sub[i] * rhs[i - 1u]) / TDMA_SCALE) * TDMA_SCALE) /
             denom;
  }
  for (size_t idx = n - 1u; idx > 0u; --idx) {
    size_t i = idx - 1u;
    rhs[i] -= (sup[i] * rhs[i + 1u]) / TDMA_SCALE;
  }
  return 1;
}

int tdma_solve_split_buffers(const int64_t *sub, const int64_t *diag,
                             const int64_t *sup, const int64_t *rhs,
                             int64_t *c_prime, int64_t *d_prime, int64_t *x,
                             size_t n) {
  if (n == 0u || diag[0] == 0)
    return 0;
  c_prime[0] = (sup[0] * TDMA_SCALE) / diag[0];
  d_prime[0] = (rhs[0] * TDMA_SCALE) / diag[0];
  for (size_t i = 1u; i < n; ++i) {
    int64_t denom = diag[i] - (sub[i] * c_prime[i - 1u]) / TDMA_SCALE;
    if (denom == 0)
      return 0;
    c_prime[i] = (i + 1u < n) ? (sup[i] * TDMA_SCALE) / denom : 0;
    d_prime[i] =
        ((rhs[i] - (sub[i] * d_prime[i - 1u]) / TDMA_SCALE) * TDMA_SCALE) /
        denom;
  }
  x[n - 1u] = d_prime[n - 1u];
  for (size_t idx = n - 1u; idx > 0u; --idx) {
    size_t i = idx - 1u;
    x[i] = d_prime[i] - (c_prime[i] * x[i + 1u]) / TDMA_SCALE;
  }
  return 1;
}

int tdma_solve_pointer_walk(const int64_t *sub, const int64_t *diag,
                            int64_t *sup, int64_t *rhs, size_t n) {
  if (n == 0u || *diag == 0)
    return 0;
  *sup = (*sup * TDMA_SCALE) / *diag;
  *rhs = (*rhs * TDMA_SCALE) / *diag;
  const int64_t *ap = sub + 1;
  const int64_t *bp = diag + 1;
  int64_t *cp = sup + 1;
  int64_t *dp = rhs + 1;
  const int64_t *end = diag + n;
  while (bp != end) {
    int64_t denom = *bp - (*ap * cp[-1]) / TDMA_SCALE;
    if (denom == 0)
      return 0;
    if (bp + 1 != end)
      *cp = (*cp * TDMA_SCALE) / denom;
    *dp = ((*dp - (*ap * dp[-1]) / TDMA_SCALE) * TDMA_SCALE) / denom;
    ++ap;
    ++bp;
    ++cp;
    ++dp;
  }
  for (int64_t *p = rhs + n - 1u, *q = sup + n - 2u; p != rhs; --p, --q)
    p[-1] -= (*q * *p) / TDMA_SCALE;
  return 1;
}

int tdma_solve_unrolled_back(const int64_t *sub, const int64_t *diag,
                             const int64_t *sup, const int64_t *rhs,
                             int64_t *x, size_t n) {
  int64_t cp[16];
  int64_t dp[16];
  if (!tdma_solve_split_buffers(sub, diag, sup, rhs, cp, dp, x, n))
    return 0;
  x[n - 1u] = dp[n - 1u];
  size_t i = n - 1u;
  while (i >= 2u) {
    x[i - 1u] = dp[i - 1u] - (cp[i - 1u] * x[i]) / TDMA_SCALE;
    x[i - 2u] = dp[i - 2u] - (cp[i - 2u] * x[i - 1u]) / TDMA_SCALE;
    i -= 2u;
  }
  if (i == 1u)
    x[0] = dp[0] - (cp[0] * x[1]) / TDMA_SCALE;
  return 1;
}

int tdma_solve_constant_diag(int64_t sub_v, int64_t diag_v, int64_t sup_v,
                             const int64_t *rhs, int64_t *x, size_t n) {
  int64_t cp[16];
  int64_t dp[16];
  if (n == 0u || diag_v == 0)
    return 0;
  cp[0] = (sup_v * TDMA_SCALE) / diag_v;
  dp[0] = (rhs[0] * TDMA_SCALE) / diag_v;
  for (size_t i = 1u; i < n; ++i) {
    int64_t denom = diag_v - (sub_v * cp[i - 1u]) / TDMA_SCALE;
    if (denom == 0)
      return 0;
    cp[i] = (i + 1u < n) ? (sup_v * TDMA_SCALE) / denom : 0;
    dp[i] = ((rhs[i] - (sub_v * dp[i - 1u]) / TDMA_SCALE) * TDMA_SCALE) / denom;
  }
  x[n - 1u] = dp[n - 1u];
  for (size_t idx = n - 1u; idx > 0u; --idx)
    x[idx - 1u] = dp[idx - 1u] - (cp[idx - 1u] * x[idx]) / TDMA_SCALE;
  return 1;
}

int tdma_solve_symmetric_spd(const int64_t *diag, const int64_t *off,
                             const int64_t *rhs, int64_t *x, size_t n) {
  int64_t sub[16];
  int64_t sup[16];
  int64_t cp[16];
  int64_t dp[16];
  sub[0] = 0;
  for (size_t i = 0; i + 1u < n; ++i) {
    sub[i + 1u] = off[i];
    sup[i] = off[i];
  }
  sup[n - 1u] = 0;
  return tdma_solve_split_buffers(sub, diag, sup, rhs, cp, dp, x, n);
}

int tdma_is_diag_dominant(const int64_t *sub, const int64_t *diag,
                          const int64_t *sup, size_t n) {
  for (size_t i = 0; i < n; ++i) {
    int64_t d = (diag[i] < 0) ? -diag[i] : diag[i];
    int64_t a = (i > 0u) ? ((sub[i] < 0) ? -sub[i] : sub[i]) : 0;
    int64_t c = (i + 1u < n) ? ((sup[i] < 0) ? -sup[i] : sup[i]) : 0;
    if (d < a + c)
      return 0;
  }
  return 1;
}

int tdma_solve_guarded(const int64_t *sub, const int64_t *diag,
                       const int64_t *sup, const int64_t *rhs, int64_t *x,
                       size_t n) {
  if (!tdma_is_diag_dominant(sub, diag, sup, n))
    return 0;
  int64_t cp[16];
  int64_t dp[16];
  return tdma_solve_split_buffers(sub, diag, sup, rhs, cp, dp, x, n);
}

int tdma_solve_cyclic_sherman(const int64_t *sub, const int64_t *diag,
                              const int64_t *sup, const int64_t *rhs,
                              int64_t alpha, int64_t beta, int64_t *x,
                              size_t n) {
  if (n < 3u || diag[0] == 0)
    return 0;
  int64_t bb[16], u[16], y[16], z[16], cp[16], dp[16];
  int64_t gamma = -diag[0];
  for (size_t i = 0; i < n; ++i) {
    bb[i] = diag[i];
    u[i] = 0;
  }
  bb[0] -= gamma;
  bb[n - 1u] -= (alpha * beta) / gamma;
  u[0] = gamma;
  u[n - 1u] = alpha;
  if (!tdma_solve_split_buffers(sub, bb, sup, rhs, cp, dp, y, n))
    return 0;
  if (!tdma_solve_split_buffers(sub, bb, sup, u, cp, dp, z, n))
    return 0;
  int64_t num = y[0] + (beta * y[n - 1u]) / gamma;
  int64_t den = TDMA_SCALE + z[0] + (beta * z[n - 1u]) / gamma;
  if (den == 0)
    return 0;
  int64_t fact = (num * TDMA_SCALE) / den;
  for (size_t i = 0; i < n; ++i)
    x[i] = y[i] - (fact * z[i]) / TDMA_SCALE;
  return 1;
}

void tdma_matvec(const int64_t *sub, const int64_t *diag, const int64_t *sup,
                 const int64_t *x, int64_t *out, size_t n) {
  for (size_t i = 0; i < n; ++i) {
    int64_t sum = (diag[i] * x[i]) / TDMA_SCALE;
    if (i > 0u)
      sum += (sub[i] * x[i - 1u]) / TDMA_SCALE;
    if (i + 1u < n)
      sum += (sup[i] * x[i + 1u]) / TDMA_SCALE;
    out[i] = sum;
  }
}

int64_t tdma_residual_l1(const int64_t *sub, const int64_t *diag,
                         const int64_t *sup, const int64_t *rhs,
                         const int64_t *x, size_t n) {
  int64_t y[16];
  tdma_matvec(sub, diag, sup, x, y, n);
  int64_t err = 0;
  for (size_t i = 0; i < n; ++i) {
    int64_t d = rhs[i] - y[i];
    err += (d < 0) ? -d : d;
  }
  return err;
}

int main(int argc, char **argv) {
  const size_t n = 8u;
  int64_t sub[8], diag[8], sup[8], sup1[8], sup2[8], off[7], rhs[8], rhs1[8], rhs2[8];
  int64_t cp[8], dp[8], x1[8], x2[8], x3[8], x4[8], x5[8], x6[8];
  int64_t seed = (int64_t)(argc & 7);
  for (size_t i = 0; i < n; ++i) {
    sub[i] = (i == 0u) ? 0 : -TDMA_SCALE;
    diag[i] = (5 + (seed & 3)) * TDMA_SCALE;
    sup[i] = (i + 1u < n) ? -TDMA_SCALE : 0;
    sup1[i] = sup[i];
    sup2[i] = sup[i];
    if (i + 1u < n)
      off[i] = -TDMA_SCALE;
    rhs[i] = (int64_t)(i + 1u) * TDMA_SCALE + seed * 32;
    rhs1[i] = rhs[i];
    rhs2[i] = rhs[i];
  }
  int ok = tdma_solve_in_place(sub, diag, sup1, rhs1, n);
  ok += tdma_solve_split_buffers(sub, diag, sup, rhs, cp, dp, x1, n);
  ok += tdma_solve_pointer_walk(sub, diag, sup2, rhs2, n);
  ok += tdma_solve_unrolled_back(sub, diag, sup, rhs, x2, n);
  ok += tdma_solve_constant_diag(-TDMA_SCALE, diag[0], -TDMA_SCALE, rhs, x3, n);
  ok += tdma_solve_symmetric_spd(diag, off, rhs, x4, n);
  ok += tdma_solve_guarded(sub, diag, sup, rhs, x5, n);
  ok += tdma_solve_cyclic_sherman(sub, diag, sup, rhs, -512, -512, x6, n);
  int64_t acc = ok + tdma_residual_l1(sub, diag, sup, rhs, x1, n);
  for (size_t i = 0; i < n; ++i)
    acc += rhs1[i] + rhs2[i] + x1[i] + x2[i] + x3[i] + x4[i] + x5[i] + x6[i];
  uint64_t mix = (uint64_t)acc ^ (uint64_t)(argv[0][0] == 0);
  return (int)(mix & 0x7fu);
}
