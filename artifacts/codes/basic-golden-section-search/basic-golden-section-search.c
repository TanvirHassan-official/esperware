#include <stddef.h>
#include <stdint.h>

#define GSS_SCALE 1024
#define GSS_INV_PHI 633
#define GSS_INV_PHI2 391

// Contrasts recomputing vs reusing interior points, Fibonacci, and ternary search.
int64_t gss_eval_quad(int64_t x, int64_t target) {
  int64_t d = x - target;
  return (d * d) / GSS_SCALE;
}

int64_t gss_eval_abs_mix(int64_t x, int64_t target) {
  int64_t d = x - target;
  int64_t ad = (d < 0) ? -d : d;
  return ad + (d * d) / (4 * GSS_SCALE);
}

int64_t gss_naive_eval_both(int64_t a, int64_t b, int64_t target,
                            size_t iters) {
  for (size_t i = 0; i < iters; ++i) {
    int64_t span = b - a;
    int64_t c = a + (span * GSS_INV_PHI2) / GSS_SCALE;
    int64_t d = a + (span * GSS_INV_PHI) / GSS_SCALE;
    if (gss_eval_quad(c, target) < gss_eval_quad(d, target))
      b = d;
    else
      a = c;
  }
  return a + (b - a) / 2;
}

int64_t gss_cached_reuse(int64_t a, int64_t b, int64_t target, size_t iters) {
  int64_t c = a + ((b - a) * GSS_INV_PHI2) / GSS_SCALE;
  int64_t d = a + ((b - a) * GSS_INV_PHI) / GSS_SCALE;
  int64_t fc = gss_eval_quad(c, target);
  int64_t fd = gss_eval_quad(d, target);
  for (size_t i = 0; i < iters; ++i) {
    if (fc < fd) {
      b = d;
      d = c;
      fd = fc;
      c = a + ((b - a) * GSS_INV_PHI2) / GSS_SCALE;
      fc = gss_eval_quad(c, target);
    } else {
      a = c;
      c = d;
      fc = fd;
      d = a + ((b - a) * GSS_INV_PHI) / GSS_SCALE;
      fd = gss_eval_quad(d, target);
    }
  }
  return a + (b - a) / 2;
}

int64_t gss_fixed_iters_abs(int64_t a, int64_t b, int64_t target,
                            size_t iters) {
  int64_t c = a + ((b - a) * GSS_INV_PHI2) / GSS_SCALE;
  int64_t d = a + ((b - a) * GSS_INV_PHI) / GSS_SCALE;
  int64_t fc = gss_eval_abs_mix(c, target);
  int64_t fd = gss_eval_abs_mix(d, target);
  for (size_t i = 0; i < iters; ++i) {
    if (fc <= fd) {
      b = d;
      d = c;
      fd = fc;
      c = a + ((b - a) * GSS_INV_PHI2) / GSS_SCALE;
      fc = gss_eval_abs_mix(c, target);
    } else {
      a = c;
      c = d;
      fc = fd;
      d = a + ((b - a) * GSS_INV_PHI) / GSS_SCALE;
      fd = gss_eval_abs_mix(d, target);
    }
  }
  return a + (b - a) / 2;
}

int64_t gss_tol_width(int64_t a, int64_t b, int64_t target, int64_t tol,
                      size_t max_iters) {
  int64_t c = a + ((b - a) * GSS_INV_PHI2) / GSS_SCALE;
  int64_t d = a + ((b - a) * GSS_INV_PHI) / GSS_SCALE;
  int64_t fc = gss_eval_quad(c, target);
  int64_t fd = gss_eval_quad(d, target);
  for (size_t i = 0; i < max_iters && (b - a) > tol; ++i) {
    if (fc < fd) {
      b = d;
      d = c;
      fd = fc;
      c = a + ((b - a) * GSS_INV_PHI2) / GSS_SCALE;
      fc = gss_eval_quad(c, target);
    } else {
      a = c;
      c = d;
      fc = fd;
      d = a + ((b - a) * GSS_INV_PHI) / GSS_SCALE;
      fd = gss_eval_quad(d, target);
    }
  }
  return a + (b - a) / 2;
}

int64_t gss_branchless_narrow(int64_t a, int64_t b, int64_t target,
                              size_t iters) {
  for (size_t i = 0; i < iters; ++i) {
    int64_t span = b - a;
    int64_t c = a + (span * GSS_INV_PHI2) / GSS_SCALE;
    int64_t d = a + (span * GSS_INV_PHI) / GSS_SCALE;
    int take_left = gss_eval_quad(c, target) < gss_eval_quad(d, target);
    a = take_left ? a : c;
    b = take_left ? d : b;
  }
  return a + (b - a) / 2;
}

int64_t gss_recursive(int64_t a, int64_t b, int64_t c, int64_t fc, int64_t d,
                      int64_t fd, int64_t target, size_t depth) {
  if (depth == 0u || b - a <= 2)
    return a + (b - a) / 2;
  if (fc < fd) {
    int64_t nc = a + ((d - a) * GSS_INV_PHI2) / GSS_SCALE;
    return gss_recursive(a, d, nc, gss_eval_quad(nc, target), c, fc, target,
                         depth - 1u);
  }
  int64_t nd = c + ((b - c) * GSS_INV_PHI) / GSS_SCALE;
  return gss_recursive(c, b, d, fd, nd, gss_eval_quad(nd, target), target,
                       depth - 1u);
}

int64_t gss_maximize_concave(int64_t a, int64_t b, int64_t target,
                             size_t iters) {
  int64_t c = a + ((b - a) * GSS_INV_PHI2) / GSS_SCALE;
  int64_t d = a + ((b - a) * GSS_INV_PHI) / GSS_SCALE;
  int64_t fc = -gss_eval_quad(c, target);
  int64_t fd = -gss_eval_quad(d, target);
  for (size_t i = 0; i < iters; ++i) {
    if (fc > fd) {
      b = d;
      d = c;
      fd = fc;
      c = a + ((b - a) * GSS_INV_PHI2) / GSS_SCALE;
      fc = -gss_eval_quad(c, target);
    } else {
      a = c;
      c = d;
      fc = fd;
      d = a + ((b - a) * GSS_INV_PHI) / GSS_SCALE;
      fd = -gss_eval_quad(d, target);
    }
  }
  return a + (b - a) / 2;
}

int64_t gss_ternary_compare(int64_t a, int64_t b, int64_t target,
                            size_t iters) {
  for (size_t i = 0; i < iters; ++i) {
    int64_t third = (b - a) / 3;
    int64_t m1 = a + third;
    int64_t m2 = b - third;
    if (gss_eval_quad(m1, target) < gss_eval_quad(m2, target))
      b = m2;
    else
      a = m1;
  }
  return a + (b - a) / 2;
}

int64_t gss_fibonacci_search(int64_t a, int64_t b, int64_t target, size_t n) {
  int64_t fib[16];
  fib[0] = 1;
  fib[1] = 1;
  for (size_t i = 2u; i < 16u; ++i)
    fib[i] = fib[i - 1u] + fib[i - 2u];
  if (n > 14u)
    n = 14u;
  if (n < 2u)
    return a + (b - a) / 2;
  int64_t c = a + ((b - a) * fib[n - 2u]) / fib[n];
  int64_t d = a + ((b - a) * fib[n - 1u]) / fib[n];
  int64_t fc = gss_eval_quad(c, target);
  int64_t fd = gss_eval_quad(d, target);
  for (size_t k = n; k > 2u; --k) {
    if (fc < fd) {
      b = d;
      d = c;
      fd = fc;
      c = a + ((b - a) * fib[k - 3u]) / fib[k - 1u];
      fc = gss_eval_quad(c, target);
    } else {
      a = c;
      c = d;
      fc = fd;
      d = a + ((b - a) * fib[k - 2u]) / fib[k - 1u];
      fd = gss_eval_quad(d, target);
    }
  }
  return a + (b - a) / 2;
}

size_t gss_discrete_array(const int64_t *values, size_t count) {
  if (count == 0u)
    return 0u;
  size_t a = 0u;
  size_t b = count - 1u;
  while (b - a > 3u) {
    size_t span = b - a;
    size_t c = a + (span * (size_t)GSS_INV_PHI2) / (size_t)GSS_SCALE;
    size_t d = a + (span * (size_t)GSS_INV_PHI) / (size_t)GSS_SCALE;
    if (values[c] < values[d])
      b = d;
    else
      a = c;
  }
  size_t best = a;
  for (size_t i = a + 1u; i <= b; ++i) {
    if (values[i] < values[best])
      best = i;
  }
  return best;
}

int main(int argc, char **argv) {
  int64_t target = 1500 + (int64_t)(argc & 31) * 40;
  int64_t a = 0;
  int64_t b = 4096;
  int64_t c = a + ((b - a) * GSS_INV_PHI2) / GSS_SCALE;
  int64_t d = a + ((b - a) * GSS_INV_PHI) / GSS_SCALE;
  int64_t values[64];
  for (size_t i = 0; i < 64u; ++i)
    values[i] = gss_eval_quad((int64_t)i * 64, target);
  int64_t acc = 0;
  acc += gss_eval_quad(c, target);
  acc += gss_eval_abs_mix(d, target);
  acc += gss_naive_eval_both(a, b, target, 12u);
  acc += gss_cached_reuse(a, b, target, 12u);
  acc += gss_fixed_iters_abs(a, b, target, 12u);
  acc += gss_tol_width(a, b, target, 8, 16u);
  acc += gss_branchless_narrow(a, b, target, 12u);
  acc += gss_recursive(a, b, c, gss_eval_quad(c, target), d,
                       gss_eval_quad(d, target), target, 12u);
  acc += gss_maximize_concave(a, b, target, 12u);
  acc += gss_ternary_compare(a, b, target, 12u);
  acc += gss_fibonacci_search(a, b, target, 12u);
  acc += (int64_t)gss_discrete_array(values, 64u);
  uint64_t mix = (uint64_t)acc ^ (uint64_t)(argv[0][0] == 0);
  return (int)(mix & 0x7fu);
}
