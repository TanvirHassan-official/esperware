#include <stddef.h>
#include <stdint.h>

#define NEWT_SCALE 1024

// Contrasts split vs fused Horner, damping/clamping, integer roots, and Halley.
int64_t newton_eval_poly_val(const int64_t *coeffs, size_t count, int64_t x) {
  int64_t acc = 0;
  for (size_t i = count; i > 0u; --i)
    acc = (acc * x) / NEWT_SCALE + coeffs[i - 1u];
  return acc;
}

int64_t newton_eval_poly_deriv(const int64_t *coeffs, size_t count,
                               int64_t x) {
  int64_t acc = 0;
  for (size_t i = count; i > 1u; --i)
    acc = (acc * x) / NEWT_SCALE + (int64_t)(i - 1u) * coeffs[i - 1u];
  return acc;
}

int64_t newton_eval_poly_both(const int64_t *coeffs, size_t count, int64_t x,
                              int64_t *out_df) {
  int64_t p = 0;
  int64_t dp = 0;
  for (size_t i = count; i > 0u; --i) {
    dp = (dp * x) / NEWT_SCALE + p;
    p = (p * x) / NEWT_SCALE + coeffs[i - 1u];
  }
  *out_df = dp;
  return p;
}

int64_t newton_fixed_iters(const int64_t *coeffs, size_t count, int64_t x,
                           size_t iters) {
  for (size_t i = 0; i < iters; ++i) {
    int64_t df = 0;
    int64_t f = newton_eval_poly_both(coeffs, count, x, &df);
    if (df == 0)
      break;
    x -= (f * NEWT_SCALE) / df;
  }
  return x;
}

int64_t newton_tol_stop(const int64_t *coeffs, size_t count, int64_t x,
                        int64_t tol, size_t max_iters) {
  for (size_t i = 0; i < max_iters; ++i) {
    int64_t df = 0;
    int64_t f = newton_eval_poly_both(coeffs, count, x, &df);
    if (df == 0)
      break;
    int64_t dx = (f * NEWT_SCALE) / df;
    x -= dx;
    int64_t adx = (dx < 0) ? -dx : dx;
    if (adx <= tol)
      break;
  }
  return x;
}

int64_t newton_damped_step(const int64_t *coeffs, size_t count, int64_t x,
                           int64_t alpha_q10, size_t iters) {
  for (size_t i = 0; i < iters; ++i) {
    int64_t f = newton_eval_poly_val(coeffs, count, x);
    int64_t df = newton_eval_poly_deriv(coeffs, count, x);
    if (df == 0)
      break;
    int64_t dx = (f * NEWT_SCALE) / df;
    x -= (dx * alpha_q10) / NEWT_SCALE;
  }
  return x;
}

int64_t newton_clamped_step(const int64_t *coeffs, size_t count, int64_t x,
                            int64_t max_step, size_t iters) {
  for (size_t i = 0; i < iters; ++i) {
    int64_t df = 0;
    int64_t f = newton_eval_poly_both(coeffs, count, x, &df);
    int64_t adf = (df < 0) ? -df : df;
    if (adf < 4)
      break;
    int64_t dx = (f * NEWT_SCALE) / df;
    if (dx > max_step)
      dx = max_step;
    if (dx < -max_step)
      dx = -max_step;
    x -= dx;
  }
  return x;
}

int64_t newton_fixed_slope(const int64_t *coeffs, size_t count, int64_t x,
                           size_t iters) {
  int64_t df0 = newton_eval_poly_deriv(coeffs, count, x);
  if (df0 == 0)
    return x;
  for (size_t i = 0; i < iters; ++i) {
    int64_t f = newton_eval_poly_val(coeffs, count, x);
    x -= (f * NEWT_SCALE) / df0;
  }
  return x;
}

int64_t newton_backtracking(const int64_t *coeffs, size_t count, int64_t x,
                            size_t iters) {
  for (size_t i = 0; i < iters; ++i) {
    int64_t df = 0;
    int64_t f = newton_eval_poly_both(coeffs, count, x, &df);
    if (df == 0)
      break;
    int64_t af = (f < 0) ? -f : f;
    int64_t dx = (f * NEWT_SCALE) / df;
    for (size_t k = 0; k < 4u; ++k) {
      int64_t fn = newton_eval_poly_val(coeffs, count, x - dx);
      int64_t afn = (fn < 0) ? -fn : fn;
      if (afn <= af)
        break;
      dx /= 2;
    }
    x -= dx;
  }
  return x;
}

uint32_t newton_isqrt(uint32_t n) {
  if (n < 2u)
    return n;
  uint32_t x = n;
  for (size_t i = 0; i < 16u; ++i) {
    uint32_t nx = (x + n / x) / 2u;
    if (nx >= x)
      return x;
    x = nx;
  }
  return x;
}

uint32_t newton_icbrt(uint32_t n) {
  if (n < 2u)
    return n;
  uint32_t x = (n > 1024u) ? 1024u : n;
  for (size_t i = 0; i < 20u; ++i) {
    uint32_t x2 = x * x;
    if (x2 == 0u)
      break;
    uint32_t nx = (2u * x + n / x2) / 3u;
    if (nx >= x)
      return x;
    x = nx;
  }
  return x;
}

int64_t newton_halley_step(const int64_t *coeffs, size_t count, int64_t x,
                           size_t iters) {
  for (size_t i = 0; i < iters; ++i) {
    int64_t f = newton_eval_poly_val(coeffs, count, x);
    int64_t df = newton_eval_poly_deriv(coeffs, count, x);
    int64_t d2f = (count > 2u) ? (2 * coeffs[2]) : 0;
    int64_t den = 2 * df * df - (f * d2f);
    if (den == 0)
      break;
    x -= (2 * f * df * NEWT_SCALE) / den;
  }
  return x;
}

int main(int argc, char **argv) {
  int64_t base = (int64_t)(argc & 7);
  // P(x) = x^2 - (3 + base) in Q10.
  int64_t coeffs[3] = {-(3 + base) * 1024, 0, 1024};
  int64_t x0 = 3072;
  int64_t df0 = 0;
  int64_t f0 = newton_eval_poly_both(coeffs, 3u, x0, &df0);
  uint32_t n = 1000u + (uint32_t)(argc & 63) * 37u;
  int64_t acc = f0 + df0;
  acc += newton_eval_poly_val(coeffs, 3u, x0);
  acc += newton_eval_poly_deriv(coeffs, 3u, x0);
  acc += newton_fixed_iters(coeffs, 3u, x0, 6u);
  acc += newton_tol_stop(coeffs, 3u, x0, 2, 10u);
  acc += newton_damped_step(coeffs, 3u, x0, 768, 8u);
  acc += newton_clamped_step(coeffs, 3u, x0, 1024, 8u);
  acc += newton_fixed_slope(coeffs, 3u, x0, 8u);
  acc += newton_backtracking(coeffs, 3u, x0, 8u);
  acc += (int64_t)newton_isqrt(n);
  acc += (int64_t)newton_icbrt(n * 8u);
  acc += newton_halley_step(coeffs, 3u, x0, 5u);
  uint64_t mix = (uint64_t)acc ^ (uint64_t)(argv[0][0] == 0);
  return (int)(mix & 0x7fu);
}
