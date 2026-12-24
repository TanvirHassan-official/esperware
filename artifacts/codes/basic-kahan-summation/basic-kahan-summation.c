#include <stddef.h>
#include <stdint.h>
#include <string.h>

// Variants contrast naive, Kahan, Neumaier, Klein, TwoSum EFT, pairwise, and integer.
static double abs_f64(double x) {
  return x < 0.0 ? -x : x;
}

static uint64_t f64_bits(double x) {
  uint64_t b = 0u;
  memcpy(&b, &x, sizeof(b));
  return b;
}

double sum_naive_f64(const double *vals, size_t count) {
  double sum = 0.0;
  for (size_t i = 0u; i < count; ++i)
    sum += vals[i];
  return sum;
}

double sum_kahan_f64(const double *vals, size_t count) {
  double sum = 0.0;
  double c = 0.0;
  for (size_t i = 0u; i < count; ++i) {
    double y = vals[i] - c;
    double t = sum + y;
    c = (t - sum) - y;
    sum = t;
  }
  return sum;
}

double sum_neumaier_f64(const double *vals, size_t count) {
  double sum = 0.0;
  double c = 0.0;
  for (size_t i = 0u; i < count; ++i) {
    double x = vals[i];
    double t = sum + x;
    if (abs_f64(sum) >= abs_f64(x)) {
      c += (sum - t) + x;
    } else {
      c += (x - t) + sum;
    }
    sum = t;
  }
  return sum + c;
}

double sum_klein_f64(const double *vals, size_t count) {
  double s = 0.0;
  double cs = 0.0;
  double ccs = 0.0;
  for (size_t i = 0u; i < count; ++i) {
    double x = vals[i];
    double t = s + x;
    double c = abs_f64(s) >= abs_f64(x) ? ((s - t) + x) : ((x - t) + s);
    s = t;
    t = cs + c;
    double cc = abs_f64(cs) >= abs_f64(c) ? ((cs - t) + c) : ((c - t) + cs);
    cs = t;
    ccs += cc;
  }
  return s + cs + ccs;
}

double sum_two_sum_eft_f64(const double *vals, size_t count) {
  double s = 0.0;
  double err = 0.0;
  for (size_t i = 0u; i < count; ++i) {
    double b = vals[i];
    double x = s + b;
    double bv = x - s;
    double av = x - bv;
    double br = b - bv;
    double ar = s - av;
    err += ar + br;
    s = x;
  }
  return s + err;
}

double sum_fast_two_sum_f64(const double *vals, size_t count) {
  double s = 0.0;
  double err = 0.0;
  for (size_t i = 0u; i < count; ++i) {
    double a = s;
    double b = vals[i];
    if (abs_f64(a) < abs_f64(b)) {
      double tmp = a;
      a = b;
      b = tmp;
    }
    double x = a + b;
    err += b - (x - a);
    s = x;
  }
  return s + err;
}

double sum_pairwise_iter_f64(const double *vals, size_t count) {
  double buf[64];
  size_t n = count < 64u ? count : 64u;
  for (size_t i = 0u; i < n; ++i)
    buf[i] = vals[i];
  while (n > 1u) {
    size_t half = n >> 1u;
    for (size_t i = 0u; i < half; ++i)
      buf[i] = buf[2u * i] + buf[2u * i + 1u];
    if ((n & 1u) != 0u) {
      buf[half] = buf[n - 1u];
      n = half + 1u;
    } else {
      n = half;
    }
  }
  return n == 0u ? 0.0 : buf[0];
}

double sum_pairwise_rec_f64(const double *vals, size_t count) {
  if (count == 0u)
    return 0.0;
  if (count == 1u)
    return vals[0];
  if (count <= 4u) {
    double s = 0.0;
    for (size_t i = 0u; i < count; ++i)
      s += vals[i];
    return s;
  }
  size_t mid = count >> 1u;
  return sum_pairwise_rec_f64(vals, mid) +
         sum_pairwise_rec_f64(vals + mid, count - mid);
}

float sum_compensated_f32(const float *vals, size_t count) {
  float sum = 0.0f;
  float c = 0.0f;
  for (size_t i = 0u; i < count; ++i) {
    float y = vals[i] - c;
    float t = sum + y;
    c = (t - sum) - y;
    sum = t;
  }
  return sum;
}

double sum_kahan_unroll2_f64(const double *vals, size_t count) {
  double s0 = 0.0, c0 = 0.0;
  double s1 = 0.0, c1 = 0.0;
  size_t i = 0u;
  for (; i + 1u < count; i += 2u) {
    double y0 = vals[i] - c0;
    double t0 = s0 + y0;
    c0 = (t0 - s0) - y0;
    s0 = t0;
    double y1 = vals[i + 1u] - c1;
    double t1 = s1 + y1;
    c1 = (t1 - s1) - y1;
    s1 = t1;
  }
  double total = s0 + s1;
  if (i < count)
    total += vals[i];
  return total;
}

int64_t sum_fixed_i64_exact(const int64_t *vals, size_t count) {
  int64_t sum = 0;
  for (size_t i = 0u; i < count; ++i)
    sum += vals[i];
  return sum;
}

int main(int argc, char **argv) {
  double vals[48];
  float fvals[48];
  int64_t ivals[48];
  uint32_t base = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0u; i < 48u; ++i) {
    double mag = (i == 0u) ? 1e8 : ((i == 47u) ? -1e8 : (double)(base + (uint32_t)i) * 0.125);
    vals[i] = mag;
    fvals[i] = (float)mag;
    ivals[i] = (int64_t)(base + (uint32_t)i) * 125;
  }
  uint32_t f32b = 0u;
  float fs = sum_compensated_f32(fvals, 48u);
  memcpy(&f32b, &fs, sizeof(f32b));
  uint64_t mix = f64_bits(sum_naive_f64(vals, 48u)) ^
                 f64_bits(sum_kahan_f64(vals, 48u)) ^
                 f64_bits(sum_neumaier_f64(vals, 48u)) ^
                 f64_bits(sum_klein_f64(vals, 48u)) ^
                 f64_bits(sum_two_sum_eft_f64(vals, 48u)) ^
                 f64_bits(sum_fast_two_sum_f64(vals, 48u)) ^
                 f64_bits(sum_pairwise_iter_f64(vals, 48u)) ^
                 f64_bits(sum_pairwise_rec_f64(vals, 48u)) ^
                 f64_bits(sum_kahan_unroll2_f64(vals, 48u)) ^
                 (uint64_t)f32b ^
                 (uint64_t)sum_fixed_i64_exact(ivals, 48u);
  return (int)((mix ^ (mix >> 32u)) & 0x7fu) + (argv[0][0] == 0);
}
