#include <stddef.h>
#include <stdint.h>

static const int64_t LAG_SCALE = 1024;

// Fixed-point Lagrange forms: direct products, common denominator, barycentric, Neville.
int64_t lagrange_qmul(int64_t a, int64_t b) {
  return (a * b) / LAG_SCALE;
}

int64_t lagrange_qdiv(int64_t a, int64_t b) {
  if (b == 0)
    return 0;
  return (a * LAG_SCALE) / b;
}

int64_t lagrange_basis_weight(const int64_t *xs, size_t n, size_t k,
                              int64_t x) {
  int64_t num = 1;
  int64_t den = 1;
  for (size_t j = 0; j < n; ++j) {
    if (j == k)
      continue;
    num *= (x - xs[j]);
    den *= (xs[k] - xs[j]);
  }
  if (den == 0)
    return 0;
  return (num * LAG_SCALE) / den;
}

int64_t lagrange_eval_naive(const int64_t *xs, const int64_t *ys, size_t n,
                            int64_t x) {
  int64_t total = 0;
  for (size_t i = 0; i < n; ++i) {
    int64_t basis = LAG_SCALE;
    for (size_t j = 0; j < n; ++j) {
      if (j == i)
        continue;
      int64_t d = xs[i] - xs[j];
      if (d == 0)
        return 0;
      basis = (basis * (x - xs[j])) / d;
    }
    total += (ys[i] * basis) / LAG_SCALE;
  }
  return total;
}

int64_t lagrange_eval_split_prod(const int64_t *xs, const int64_t *ys, size_t n,
                                 int64_t x) {
  int64_t total = 0;
  for (size_t i = 0; i < n; ++i) {
    int64_t num = 1;
    int64_t den = 1;
    for (size_t j = 0; j < n; ++j) {
      if (j == i)
        continue;
      num *= (x - xs[j]);
      den *= (xs[i] - xs[j]);
    }
    if (den == 0)
      return 0;
    total += (ys[i] * num) / den;
  }
  return total;
}

int64_t lagrange_eval_pointer_walk(const int64_t *xs, const int64_t *ys,
                                   size_t n, int64_t x) {
  const int64_t *x_end = xs + n;
  const int64_t *yi = ys;
  int64_t total = 0;
  for (const int64_t *xi = xs; xi != x_end; ++xi, ++yi) {
    int64_t num = 1;
    int64_t den = 1;
    for (const int64_t *xj = xs; xj != x_end; ++xj) {
      if (xj == xi)
        continue;
      num *= (x - *xj);
      den *= (*xi - *xj);
    }
    if (den == 0)
      return 0;
    total += (*yi * num) / den;
  }
  return total;
}

int64_t lagrange_eval_common_denom(const int64_t *xs, const int64_t *ys,
                                   size_t n, int64_t x) {
  int64_t denom[8];
  int64_t common = 1;
  for (size_t i = 0; i < n; ++i) {
    int64_t d = 1;
    for (size_t j = 0; j < n; ++j) {
      if (j != i)
        d *= (xs[i] - xs[j]);
    }
    if (d == 0)
      return 0;
    denom[i] = d;
    int64_t a = common;
    int64_t b = (d < 0) ? -d : d;
    while (b != 0) {
      int64_t t = a % b;
      a = b;
      b = t;
    }
    int64_t ad = (d < 0) ? -d : d;
    common = (common / a) * ad;
  }
  int64_t sum = 0;
  for (size_t i = 0; i < n; ++i) {
    int64_t num = ys[i];
    for (size_t j = 0; j < n; ++j) {
      if (j != i)
        num *= (x - xs[j]);
    }
    sum += (num * (common / denom[i]));
  }
  return sum / common;
}

int64_t lagrange_eval_uniform_grid(const int64_t *ys, size_t n, int64_t t) {
  int64_t fact = 1;
  for (size_t i = 2; i < n; ++i)
    fact *= (int64_t)i;
  int64_t total = 0;
  for (size_t i = 0; i < n; ++i) {
    int64_t num = 1;
    int64_t den = 1;
    for (size_t j = 0; j < n; ++j) {
      if (j == i)
        continue;
      num *= (t - (int64_t)j);
      den *= ((int64_t)i - (int64_t)j);
    }
    if (den == 0)
      return 0;
    int64_t scale = fact / den;
    total += (ys[i] * num * scale);
  }
  return total / fact;
}

void lagrange_barycentric_weights(const int64_t *xs, size_t n, int64_t *ws) {
  for (size_t i = 0; i < n; ++i) {
    int64_t den = 1;
    for (size_t j = 0; j < n; ++j) {
      if (j != i)
        den *= (xs[i] - xs[j]);
    }
    ws[i] = (den == 0) ? 0 : (LAG_SCALE * LAG_SCALE) / den;
  }
}

int64_t lagrange_eval_barycentric_first(const int64_t *xs, const int64_t *ys,
                                        const int64_t *ws, size_t n,
                                        int64_t x) {
  int64_t psi = 1;
  int64_t sum = 0;
  for (size_t i = 0; i < n; ++i) {
    int64_t diff = x - xs[i];
    if (diff == 0)
      return ys[i];
    psi *= diff;
  }
  for (size_t i = 0; i < n; ++i) {
    int64_t term = (ws[i] * ys[i]) / (x - xs[i]);
    sum += term;
  }
  return (psi * sum) / (LAG_SCALE * LAG_SCALE);
}

int64_t lagrange_eval_barycentric_second(const int64_t *xs, const int64_t *ys,
                                         const int64_t *ws, size_t n,
                                         int64_t x) {
  int64_t num = 0;
  int64_t den = 0;
  for (size_t i = 0; i < n; ++i) {
    int64_t diff = x - xs[i];
    if (diff == 0)
      return ys[i];
    int64_t q = ws[i] / diff;
    num += q * ys[i];
    den += q;
  }
  return (den == 0) ? 0 : num / den;
}

int64_t lagrange_eval_neville(const int64_t *xs, const int64_t *ys, size_t n,
                              int64_t x) {
  int64_t p[8];
  for (size_t i = 0; i < n; ++i)
    p[i] = ys[i];
  for (size_t d = 1; d < n; ++d) {
    for (size_t i = 0; i + d < n; ++i) {
      int64_t den = xs[i + d] - xs[i];
      if (den == 0)
        return 0;
      p[i] = ((x - xs[i]) * p[i + 1] - (x - xs[i + d]) * p[i]) / den;
    }
  }
  return p[0];
}

int64_t lagrange_eval_unrolled_deg2(const int64_t *xs, const int64_t *ys,
                                    int64_t x) {
  int64_t d0 = x - xs[0];
  int64_t d1 = x - xs[1];
  int64_t d2 = x - xs[2];
  int64_t c0 = (xs[0] - xs[1]) * (xs[0] - xs[2]);
  int64_t c1 = (xs[1] - xs[0]) * (xs[1] - xs[2]);
  int64_t c2 = (xs[2] - xs[0]) * (xs[2] - xs[1]);
  if (c0 == 0 || c1 == 0 || c2 == 0)
    return 0;
  return (ys[0] * d1 * d2) / c0 + (ys[1] * d0 * d2) / c1 +
         (ys[2] * d0 * d1) / c2;
}

int64_t lagrange_eval_unrolled_deg3(const int64_t *xs, const int64_t *ys,
                                    int64_t x) {
  int64_t d0 = x - xs[0];
  int64_t d1 = x - xs[1];
  int64_t d2 = x - xs[2];
  int64_t d3 = x - xs[3];
  int64_t c0 = (xs[0] - xs[1]) * (xs[0] - xs[2]) * (xs[0] - xs[3]);
  int64_t c1 = (xs[1] - xs[0]) * (xs[1] - xs[2]) * (xs[1] - xs[3]);
  int64_t c2 = (xs[2] - xs[0]) * (xs[2] - xs[1]) * (xs[2] - xs[3]);
  int64_t c3 = (xs[3] - xs[0]) * (xs[3] - xs[1]) * (xs[3] - xs[2]);
  if (c0 == 0 || c1 == 0 || c2 == 0 || c3 == 0)
    return 0;
  return (ys[0] * d1 * d2 * d3) / c0 + (ys[1] * d0 * d2 * d3) / c1 +
         (ys[2] * d0 * d1 * d3) / c2 + (ys[3] * d0 * d1 * d2) / c3;
}

int main(int argc, char **argv) {
  int64_t xs[4];
  int64_t ys[4];
  int64_t ws[4];
  int64_t base = (int64_t)(argc & 7);
  for (size_t i = 0; i < 4u; ++i) {
    xs[i] = (int64_t)i * 2 + 1;
    ys[i] = (base + (int64_t)i * 3) * (int64_t)(i + 2);
  }
  int64_t x = 4 + (base & 1);
  lagrange_barycentric_weights(xs, 4u, ws);
  int64_t acc = 0;
  acc += lagrange_qmul(ys[0], 512);
  acc += lagrange_qdiv(ys[1], 3);
  acc += lagrange_basis_weight(xs, 4u, 2u, x);
  acc += lagrange_eval_naive(xs, ys, 4u, x);
  acc += lagrange_eval_split_prod(xs, ys, 4u, x);
  acc += lagrange_eval_pointer_walk(xs, ys, 4u, x);
  acc += lagrange_eval_common_denom(xs, ys, 4u, x);
  acc += lagrange_eval_uniform_grid(ys, 4u, x);
  acc += lagrange_eval_barycentric_first(xs, ys, ws, 4u, x);
  acc += lagrange_eval_barycentric_second(xs, ys, ws, 4u, x);
  acc += lagrange_eval_neville(xs, ys, 4u, x);
  acc += lagrange_eval_unrolled_deg2(xs, ys, x);
  acc += lagrange_eval_unrolled_deg3(xs, ys, x);
  uint64_t mix = (uint64_t)acc ^ (uint64_t)(argv[0][0] == 0);
  return (int)(mix & 0x7fu);
}
