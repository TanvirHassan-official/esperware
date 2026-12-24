#include <stddef.h>
#include <stdint.h>

#define FP_SCALE 1024

// Contrasts regula falsi step formulas and Illinois/Pegasus/Anderson-Bjork damping.
int64_t fp_eval_poly(const int64_t *coeffs, size_t count, int64_t x) {
  int64_t acc = 0;
  for (size_t i = count; i > 0u; --i)
    acc = (acc * x) / FP_SCALE + coeffs[i - 1u];
  return acc;
}

int64_t fp_secant_step_div(int64_t a, int64_t fa, int64_t b, int64_t fb) {
  int64_t den = fb - fa;
  if (den == 0)
    return a + (b - a) / 2;
  return (a * fb - b * fa) / den;
}

int64_t fp_secant_step_delta(int64_t a, int64_t fa, int64_t b, int64_t fb) {
  int64_t den = fb - fa;
  if (den == 0)
    return a + (b - a) / 2;
  return b - (fb * (b - a)) / den;
}

int fp_same_sign(int64_t u, int64_t v) {
  if (u == 0 || v == 0)
    return 0;
  return (((uint64_t)u ^ (uint64_t)v) >> 63u) == 0u;
}

int64_t fp_classic_loop(const int64_t *coeffs, size_t count, int64_t a,
                        int64_t b, size_t iters) {
  int64_t fa = fp_eval_poly(coeffs, count, a);
  int64_t fb = fp_eval_poly(coeffs, count, b);
  int64_t c = a;
  for (size_t i = 0; i < iters; ++i) {
    c = fp_secant_step_div(a, fa, b, fb);
    int64_t fc = fp_eval_poly(coeffs, count, c);
    if (fc == 0)
      return c;
    if (fp_same_sign(fa, fc)) {
      a = c;
      fa = fc;
    } else {
      b = c;
      fb = fc;
    }
  }
  return c;
}

int64_t fp_tol_residual(const int64_t *coeffs, size_t count, int64_t a,
                        int64_t b, int64_t tol, size_t max_iters) {
  int64_t fa = fp_eval_poly(coeffs, count, a);
  int64_t fb = fp_eval_poly(coeffs, count, b);
  int64_t c = a;
  for (size_t i = 0; i < max_iters; ++i) {
    c = fp_secant_step_delta(a, fa, b, fb);
    int64_t fc = fp_eval_poly(coeffs, count, c);
    int64_t afc = (fc < 0) ? -fc : fc;
    if (afc <= tol)
      return c;
    if (fp_same_sign(fa, fc)) {
      a = c;
      fa = fc;
    } else {
      b = c;
      fb = fc;
    }
  }
  return c;
}

int64_t fp_tol_bracket(const int64_t *coeffs, size_t count, int64_t a,
                       int64_t b, int64_t tol, size_t max_iters) {
  int64_t fa = fp_eval_poly(coeffs, count, a);
  int64_t fb = fp_eval_poly(coeffs, count, b);
  int64_t c = a;
  for (size_t i = 0; i < max_iters; ++i) {
    int64_t span = (b >= a) ? (b - a) : (a - b);
    if (span <= tol)
      break;
    c = fp_secant_step_delta(a, fa, b, fb);
    int64_t fc = fp_eval_poly(coeffs, count, c);
    if (fc == 0)
      return c;
    if (fp_same_sign(fa, fc)) {
      a = c;
      fa = fc;
    } else {
      b = c;
      fb = fc;
    }
  }
  return c;
}

int64_t fp_illinois_loop(const int64_t *coeffs, size_t count, int64_t a,
                         int64_t b, size_t iters) {
  int64_t fa = fp_eval_poly(coeffs, count, a);
  int64_t fb = fp_eval_poly(coeffs, count, b);
  int side = 0;
  int64_t c = a;
  for (size_t i = 0; i < iters; ++i) {
    c = fp_secant_step_delta(a, fa, b, fb);
    int64_t fc = fp_eval_poly(coeffs, count, c);
    if (fc == 0)
      return c;
    if (fp_same_sign(fa, fc)) {
      a = c;
      fa = fc;
      if (side == -1)
        fb /= 2;
      side = -1;
    } else {
      b = c;
      fb = fc;
      if (side == 1)
        fa /= 2;
      side = 1;
    }
  }
  return c;
}

int64_t fp_pegasus_loop(const int64_t *coeffs, size_t count, int64_t a,
                        int64_t b, size_t iters) {
  int64_t fa = fp_eval_poly(coeffs, count, a);
  int64_t fb = fp_eval_poly(coeffs, count, b);
  int64_t c = a;
  for (size_t i = 0; i < iters; ++i) {
    c = fp_secant_step_delta(a, fa, b, fb);
    int64_t fc = fp_eval_poly(coeffs, count, c);
    if (fc == 0)
      return c;
    if (fp_same_sign(fb, fc)) {
      int64_t den = fb + fc;
      if (den != 0)
        fa = (fa * fb) / den;
    } else {
      a = b;
      fa = fb;
    }
    b = c;
    fb = fc;
  }
  return c;
}

int64_t fp_anderson_bjork_loop(const int64_t *coeffs, size_t count, int64_t a,
                               int64_t b, size_t iters) {
  int64_t fa = fp_eval_poly(coeffs, count, a);
  int64_t fb = fp_eval_poly(coeffs, count, b);
  int64_t c = a;
  for (size_t i = 0; i < iters; ++i) {
    c = fp_secant_step_delta(a, fa, b, fb);
    int64_t fc = fp_eval_poly(coeffs, count, c);
    if (fc == 0)
      return c;
    if (fp_same_sign(fb, fc)) {
      int64_t m = (fb != 0) ? (FP_SCALE - (fc * FP_SCALE) / fb) : 0;
      if (m <= 0)
        m = FP_SCALE / 2;
      fa = (fa * m) / FP_SCALE;
    } else {
      a = b;
      fa = fb;
    }
    b = c;
    fb = fc;
  }
  return c;
}

int64_t fp_branchless_update(const int64_t *coeffs, size_t count, int64_t a,
                             int64_t b, size_t iters) {
  int64_t fa = fp_eval_poly(coeffs, count, a);
  int64_t fb = fp_eval_poly(coeffs, count, b);
  int64_t c = a;
  for (size_t i = 0; i < iters; ++i) {
    c = fp_secant_step_delta(a, fa, b, fb);
    int64_t fc = fp_eval_poly(coeffs, count, c);
    int left = fp_same_sign(fa, fc);
    a = left ? c : a;
    fa = left ? fc : fa;
    b = left ? b : c;
    fb = left ? fb : fc;
  }
  return c;
}

int64_t fp_recursive(const int64_t *coeffs, size_t count, int64_t a,
                     int64_t fa, int64_t b, int64_t fb, size_t depth) {
  int64_t c = fp_secant_step_delta(a, fa, b, fb);
  if (depth == 0u)
    return c;
  int64_t fc = fp_eval_poly(coeffs, count, c);
  if (fc == 0)
    return c;
  if (fp_same_sign(fa, fc))
    return fp_recursive(coeffs, count, c, fc, b, fb, depth - 1u);
  return fp_recursive(coeffs, count, a, fa, c, fc, depth - 1u);
}

int64_t fp_discrete_table(const int64_t *xs, const int64_t *ys, size_t count) {
  if (count < 2u)
    return 0;
  size_t lo = 0u;
  size_t hi = count - 1u;
  for (size_t i = 0; i < 6u && lo + 1u < hi; ++i) {
    int64_t xc = fp_secant_step_delta(xs[lo], ys[lo], xs[hi], ys[hi]);
    size_t mid = lo + (hi - lo) / 2u;
    for (size_t j = lo + 1u; j < hi; ++j) {
      if (xs[j] >= xc) {
        mid = j;
        break;
      }
    }
    if (fp_same_sign(ys[lo], ys[mid]))
      lo = mid;
    else
      hi = mid;
  }
  return fp_secant_step_delta(xs[lo], ys[lo], xs[hi], ys[hi]);
}

int main(int argc, char **argv) {
  int64_t base = (int64_t)(argc & 7);
  // P(x) = x^2 - (2 + base) in Q10, positive root in [1, 4].
  int64_t coeffs[3] = {-(2 + base) * 1024, 0, 1024};
  int64_t a = 1024;
  int64_t b = 4096;
  int64_t fa = fp_eval_poly(coeffs, 3u, a);
  int64_t fb = fp_eval_poly(coeffs, 3u, b);
  int64_t xs[32];
  int64_t ys[32];
  for (size_t i = 0; i < 32u; ++i) {
    xs[i] = a + (int64_t)i * 96;
    ys[i] = fp_eval_poly(coeffs, 3u, xs[i]);
  }
  int64_t acc = 0;
  acc += fp_secant_step_div(a, fa, b, fb);
  acc += fp_secant_step_delta(a, fa, b, fb);
  acc += fp_same_sign(fa, fb);
  acc += fp_classic_loop(coeffs, 3u, a, b, 10u);
  acc += fp_tol_residual(coeffs, 3u, a, b, 2, 16u);
  acc += fp_tol_bracket(coeffs, 3u, a, b, 8, 16u);
  acc += fp_illinois_loop(coeffs, 3u, a, b, 10u);
  acc += fp_pegasus_loop(coeffs, 3u, a, b, 10u);
  acc += fp_anderson_bjork_loop(coeffs, 3u, a, b, 10u);
  acc += fp_branchless_update(coeffs, 3u, a, b, 10u);
  acc += fp_recursive(coeffs, 3u, a, fa, b, fb, 10u);
  acc += fp_discrete_table(xs, ys, 32u);
  uint64_t mix = (uint64_t)acc ^ (uint64_t)(argv[0][0] == 0);
  return (int)(mix & 0x7fu);
}
