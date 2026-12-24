#include <stddef.h>
#include <stdint.h>

#define BISECT_SCALE 1024

// Contrasts branching vs bitwise sign tests, midpoint forms, and loop shapes.
int64_t bisect_eval_poly(const int64_t *coeffs, size_t count, int64_t x) {
  int64_t acc = 0;
  for (size_t i = count; i > 0u; --i)
    acc = (acc * x) / BISECT_SCALE + coeffs[i - 1u];
  return acc;
}

int bisect_same_sign_branch(int64_t a, int64_t b) {
  if (a == 0 || b == 0)
    return 0;
  return (a < 0 && b < 0) || (a > 0 && b > 0);
}

int bisect_same_sign_xor(int64_t a, int64_t b) {
  if (a == 0 || b == 0)
    return 0;
  return (((uint64_t)a ^ (uint64_t)b) >> 63u) == 0u;
}

int64_t bisect_midpoint_classic(int64_t lo, int64_t hi) {
  return (lo + hi) / 2;
}

int64_t bisect_midpoint_safe(int64_t lo, int64_t hi) {
  return lo + (hi - lo) / 2;
}

int64_t bisect_fixed_iters(const int64_t *coeffs, size_t count, int64_t lo,
                           int64_t hi, size_t iters) {
  int64_t flo = bisect_eval_poly(coeffs, count, lo);
  for (size_t i = 0; i < iters; ++i) {
    int64_t mid = bisect_midpoint_safe(lo, hi);
    int64_t fmid = bisect_eval_poly(coeffs, count, mid);
    if (bisect_same_sign_branch(flo, fmid)) {
      lo = mid;
      flo = fmid;
    } else {
      hi = mid;
    }
  }
  return bisect_midpoint_safe(lo, hi);
}

int64_t bisect_tol_stop(const int64_t *coeffs, size_t count, int64_t lo,
                        int64_t hi, int64_t tol, size_t max_iters) {
  int64_t flo = bisect_eval_poly(coeffs, count, lo);
  for (size_t i = 0; i < max_iters; ++i) {
    if (hi - lo <= tol)
      break;
    int64_t mid = bisect_midpoint_safe(lo, hi);
    int64_t fmid = bisect_eval_poly(coeffs, count, mid);
    if (fmid == 0)
      return mid;
    if (bisect_same_sign_xor(flo, fmid)) {
      lo = mid;
      flo = fmid;
    } else {
      hi = mid;
    }
  }
  return bisect_midpoint_safe(lo, hi);
}

int64_t bisect_branchless_update(const int64_t *coeffs, size_t count,
                                 int64_t lo, int64_t hi, size_t iters) {
  int64_t flo = bisect_eval_poly(coeffs, count, lo);
  for (size_t i = 0; i < iters; ++i) {
    int64_t mid = bisect_midpoint_classic(lo, hi);
    int64_t fmid = bisect_eval_poly(coeffs, count, mid);
    int go_right = bisect_same_sign_xor(flo, fmid);
    lo = go_right ? mid : lo;
    flo = go_right ? fmid : flo;
    hi = go_right ? hi : mid;
  }
  return bisect_midpoint_classic(lo, hi);
}

int64_t bisect_recursive(const int64_t *coeffs, size_t count, int64_t lo,
                         int64_t hi, int64_t flo, size_t depth) {
  int64_t mid = bisect_midpoint_safe(lo, hi);
  if (depth == 0u || hi - lo <= 1)
    return mid;
  int64_t fmid = bisect_eval_poly(coeffs, count, mid);
  if (fmid == 0)
    return mid;
  if (bisect_same_sign_branch(flo, fmid))
    return bisect_recursive(coeffs, count, mid, hi, fmid, depth - 1u);
  return bisect_recursive(coeffs, count, lo, mid, flo, depth - 1u);
}

int64_t bisect_bracket_scan(const int64_t *coeffs, size_t count, int64_t start,
                            int64_t step, size_t max_steps) {
  int64_t x = start;
  int64_t fx = bisect_eval_poly(coeffs, count, x);
  for (size_t i = 0; i < max_steps; ++i) {
    int64_t nx = x + step;
    int64_t fnx = bisect_eval_poly(coeffs, count, nx);
    if (!bisect_same_sign_xor(fx, fnx))
      return x;
    x = nx;
    fx = fnx;
  }
  return start;
}

int64_t bisect_unrolled_two(const int64_t *coeffs, size_t count, int64_t lo,
                            int64_t hi, size_t pairs) {
  int64_t flo = bisect_eval_poly(coeffs, count, lo);
  for (size_t i = 0; i < pairs; ++i) {
    int64_t m1 = bisect_midpoint_safe(lo, hi);
    int64_t f1 = bisect_eval_poly(coeffs, count, m1);
    if (bisect_same_sign_branch(flo, f1)) {
      lo = m1;
      flo = f1;
    } else {
      hi = m1;
    }
    int64_t m2 = bisect_midpoint_safe(lo, hi);
    int64_t f2 = bisect_eval_poly(coeffs, count, m2);
    if (bisect_same_sign_branch(flo, f2)) {
      lo = m2;
      flo = f2;
    } else {
      hi = m2;
    }
  }
  return bisect_midpoint_safe(lo, hi);
}

size_t bisect_array_sign_change(const int64_t *samples, size_t count) {
  if (count == 0u)
    return 0u;
  size_t lo = 0u;
  size_t hi = count - 1u;
  int64_t slo = samples[lo];
  while (lo + 1u < hi) {
    size_t mid = lo + (hi - lo) / 2u;
    if (bisect_same_sign_xor(slo, samples[mid])) {
      lo = mid;
      slo = samples[mid];
    } else {
      hi = mid;
    }
  }
  return lo;
}

int main(int argc, char **argv) {
  int64_t base = (int64_t)(argc & 7);
  // P(x) = x^3 - (3 + base)*x + 1 (scaled in Q10).
  int64_t coeffs[4] = {1024, -(3 + base) * 1024, 0, 1024};
  int64_t samples[64];
  for (size_t i = 0; i < 64u; ++i) {
    int64_t x = (int64_t)i * 64 - 2048;
    samples[i] = bisect_eval_poly(coeffs, 4u, x);
  }
  int64_t start = bisect_bracket_scan(coeffs, 4u, 0, 256, 32u);
  int64_t lo = start;
  int64_t hi = start + 256;
  int64_t flo = bisect_eval_poly(coeffs, 4u, lo);
  int64_t acc = 0;
  acc += bisect_eval_poly(coeffs, 4u, lo + 64);
  acc += bisect_same_sign_branch(flo, samples[63]);
  acc += bisect_same_sign_xor(flo, samples[0]);
  acc += bisect_midpoint_classic(lo, hi);
  acc += bisect_midpoint_safe(lo, hi);
  acc += bisect_fixed_iters(coeffs, 4u, lo, hi, 12u);
  acc += bisect_tol_stop(coeffs, 4u, lo, hi, 4, 16u);
  acc += bisect_branchless_update(coeffs, 4u, lo, hi, 12u);
  acc += bisect_recursive(coeffs, 4u, lo, hi, flo, 12u);
  acc += bisect_unrolled_two(coeffs, 4u, lo, hi, 6u);
  acc += (int64_t)bisect_array_sign_change(samples, 64u);
  uint64_t mix = (uint64_t)acc ^ (uint64_t)(argv[0][0] == 0);
  return (int)(mix & 0x7fu);
}
