#include <stddef.h>
#include <stdint.h>

#define SEC_SCALE 1024

// Contrasts secant step formulas, clamping/guards, recursion, and ring history.
int64_t secant_eval_poly(const int64_t *coeffs, size_t count, int64_t x) {
  int64_t acc = 0;
  for (size_t i = count; i > 0u; --i)
    acc = (acc * x) / SEC_SCALE + coeffs[i - 1u];
  return acc;
}

int64_t secant_step_two_point(int64_t x0, int64_t f0, int64_t x1, int64_t f1) {
  int64_t den = f1 - f0;
  if (den == 0)
    return x1;
  return (x0 * f1 - x1 * f0) / den;
}

int64_t secant_step_incremental(int64_t x0, int64_t f0, int64_t x1,
                                int64_t f1) {
  int64_t den = f1 - f0;
  if (den == 0)
    return x1;
  return x1 - (f1 * (x1 - x0)) / den;
}

int64_t secant_fixed_iters(const int64_t *coeffs, size_t count, int64_t x0,
                           int64_t x1, size_t iters) {
  int64_t f0 = secant_eval_poly(coeffs, count, x0);
  int64_t f1 = secant_eval_poly(coeffs, count, x1);
  for (size_t i = 0; i < iters; ++i) {
    int64_t x2 = secant_step_incremental(x0, f0, x1, f1);
    x0 = x1;
    f0 = f1;
    x1 = x2;
    f1 = secant_eval_poly(coeffs, count, x1);
  }
  return x1;
}

int64_t secant_tol_dx(const int64_t *coeffs, size_t count, int64_t x0,
                      int64_t x1, int64_t tol, size_t max_iters) {
  int64_t f0 = secant_eval_poly(coeffs, count, x0);
  int64_t f1 = secant_eval_poly(coeffs, count, x1);
  for (size_t i = 0; i < max_iters; ++i) {
    int64_t x2 = secant_step_two_point(x0, f0, x1, f1);
    int64_t dx = (x2 >= x1) ? (x2 - x1) : (x1 - x2);
    x0 = x1;
    f0 = f1;
    x1 = x2;
    f1 = secant_eval_poly(coeffs, count, x1);
    if (dx <= tol)
      break;
  }
  return x1;
}

int64_t secant_tol_residual(const int64_t *coeffs, size_t count, int64_t x0,
                            int64_t x1, int64_t tol, size_t max_iters) {
  int64_t f0 = secant_eval_poly(coeffs, count, x0);
  int64_t f1 = secant_eval_poly(coeffs, count, x1);
  for (size_t i = 0; i < max_iters; ++i) {
    int64_t af1 = (f1 < 0) ? -f1 : f1;
    if (af1 <= tol)
      break;
    int64_t x2 = secant_step_incremental(x0, f0, x1, f1);
    x0 = x1;
    f0 = f1;
    x1 = x2;
    f1 = secant_eval_poly(coeffs, count, x1);
  }
  return x1;
}

int64_t secant_clamped_step(const int64_t *coeffs, size_t count, int64_t x0,
                            int64_t x1, int64_t max_step, size_t iters) {
  int64_t f0 = secant_eval_poly(coeffs, count, x0);
  int64_t f1 = secant_eval_poly(coeffs, count, x1);
  for (size_t i = 0; i < iters; ++i) {
    int64_t den = f1 - f0;
    int64_t dx = (den == 0) ? 0 : -(f1 * (x1 - x0)) / den;
    if (dx > max_step)
      dx = max_step;
    if (dx < -max_step)
      dx = -max_step;
    x0 = x1;
    f0 = f1;
    x1 = x1 + dx;
    f1 = secant_eval_poly(coeffs, count, x1);
  }
  return x1;
}

int64_t secant_guarded_denom(const int64_t *coeffs, size_t count, int64_t x0,
                             int64_t x1, int64_t eps, size_t iters) {
  int64_t f0 = secant_eval_poly(coeffs, count, x0);
  int64_t f1 = secant_eval_poly(coeffs, count, x1);
  for (size_t i = 0; i < iters; ++i) {
    int64_t den = f1 - f0;
    int64_t aden = (den < 0) ? -den : den;
    int64_t x2 = (aden < eps) ? (x0 + (x1 - x0) / 2)
                              : (x1 - (f1 * (x1 - x0)) / den);
    x0 = x1;
    f0 = f1;
    x1 = x2;
    f1 = secant_eval_poly(coeffs, count, x1);
  }
  return x1;
}

int64_t secant_recursive(const int64_t *coeffs, size_t count, int64_t x0,
                         int64_t f0, int64_t x1, int64_t f1, size_t depth) {
  if (depth == 0u || f1 == 0)
    return x1;
  int64_t x2 = secant_step_incremental(x0, f0, x1, f1);
  int64_t f2 = secant_eval_poly(coeffs, count, x2);
  return secant_recursive(coeffs, count, x1, f1, x2, f2, depth - 1u);
}

int64_t secant_three_point_iqi(int64_t x0, int64_t f0, int64_t x1, int64_t f1,
                               int64_t x2, int64_t f2) {
  int64_t d01 = f0 - f1;
  int64_t d02 = f0 - f2;
  int64_t d12 = f1 - f2;
  if (d01 == 0 || d02 == 0 || d12 == 0)
    return secant_step_incremental(x1, f1, x2, f2);
  int64_t t0 = (x0 * f1 * f2) / (d01 * d02);
  int64_t t1 = (x1 * f0 * f2) / (-d01 * d12);
  int64_t t2 = (x2 * f0 * f1) / (d02 * d12);
  return t0 + t1 + t2;
}

int64_t secant_ring_history(const int64_t *coeffs, size_t count, int64_t x0,
                            int64_t x1, size_t iters) {
  int64_t hx[4] = {x0, x1, x0, x1};
  int64_t hf[4];
  hf[0] = secant_eval_poly(coeffs, count, x0);
  hf[1] = secant_eval_poly(coeffs, count, x1);
  hf[2] = hf[0];
  hf[3] = hf[1];
  size_t head = 1u;
  for (size_t i = 0; i < iters; ++i) {
    size_t prev = (head + 3u) & 3u;
    int64_t nx = secant_step_incremental(hx[prev], hf[prev], hx[head],
                                         hf[head]);
    if (nx > 8192)
      nx = 8192;
    if (nx < -8192)
      nx = -8192;
    head = (head + 1u) & 3u;
    hx[head] = nx;
    hf[head] = secant_eval_poly(coeffs, count, nx);
  }
  return hx[head];
}

int main(int argc, char **argv) {
  int64_t base = (int64_t)(argc & 7);
  // P(x) = x^2 - (2 + base) in Q10.
  int64_t coeffs[3] = {-(2 + base) * 1024, 0, 1024};
  int64_t x0 = 1024;
  int64_t x1 = 3072;
  int64_t f0 = secant_eval_poly(coeffs, 3u, x0);
  int64_t f1 = secant_eval_poly(coeffs, 3u, x1);
  int64_t x2 = 2048;
  int64_t f2 = secant_eval_poly(coeffs, 3u, x2);
  int64_t acc = 0;
  acc += secant_step_two_point(x0, f0, x1, f1);
  acc += secant_step_incremental(x0, f0, x1, f1);
  acc += secant_fixed_iters(coeffs, 3u, x0, x1, 8u);
  acc += secant_tol_dx(coeffs, 3u, x0, x1, 2, 12u);
  acc += secant_tol_residual(coeffs, 3u, x0, x1, 2, 12u);
  acc += secant_clamped_step(coeffs, 3u, x0, x1, 1024, 10u);
  acc += secant_guarded_denom(coeffs, 3u, x0, x1, 4, 8u);
  acc += secant_recursive(coeffs, 3u, x0, f0, x1, f1, 8u);
  acc += secant_three_point_iqi(x0, f0, x1, f1, x2, f2);
  acc += secant_ring_history(coeffs, 3u, x0, x1, 10u);
  uint64_t mix = (uint64_t)acc ^ (uint64_t)(argv[0][0] == 0);
  return (int)(mix & 0x7fu);
}
