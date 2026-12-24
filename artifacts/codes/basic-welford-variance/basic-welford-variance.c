#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef struct {
  double count;
  double mean;
  double m2;
} WelfordState;

// Variants contrast naive, online Welford, compensated, weighted, Chan merge, and int64.
static uint64_t f64_bits(double x) {
  uint64_t b = 0u;
  memcpy(&b, &x, sizeof(b));
  return b;
}

double var_naive_two_pass_f64(const double *vals, size_t count) {
  if (count < 2u)
    return 0.0;
  double sum = 0.0;
  for (size_t i = 0u; i < count; ++i)
    sum += vals[i];
  double mean = sum / (double)count;
  double sq = 0.0;
  for (size_t i = 0u; i < count; ++i) {
    double d = vals[i] - mean;
    sq += d * d;
  }
  return sq / (double)(count - 1u);
}

double var_naive_one_pass_f64(const double *vals, size_t count) {
  if (count < 2u)
    return 0.0;
  double s1 = 0.0;
  double s2 = 0.0;
  for (size_t i = 0u; i < count; ++i) {
    s1 += vals[i];
    s2 += vals[i] * vals[i];
  }
  double n = (double)count;
  return (s2 - (s1 * s1) / n) / (n - 1.0);
}

double var_welford_online_f64(const double *vals, size_t count) {
  if (count < 2u)
    return 0.0;
  double mean = 0.0;
  double m2 = 0.0;
  for (size_t i = 0u; i < count; ++i) {
    double n = (double)(i + 1u);
    double d1 = vals[i] - mean;
    mean += d1 / n;
    double d2 = vals[i] - mean;
    m2 += d1 * d2;
  }
  return m2 / (double)(count - 1u);
}

double var_welford_population_f64(const double *vals, size_t count) {
  if (count == 0u)
    return 0.0;
  double mean = 0.0;
  double m2 = 0.0;
  for (size_t i = 0u; i < count; ++i) {
    double d1 = vals[i] - mean;
    mean += d1 / (double)(i + 1u);
    m2 += d1 * (vals[i] - mean);
  }
  return m2 / (double)count;
}

double var_welford_compensated_f64(const double *vals, size_t count) {
  if (count < 2u)
    return 0.0;
  double mean = 0.0;
  double m2 = 0.0;
  double comp = 0.0;
  for (size_t i = 0u; i < count; ++i) {
    double d1 = vals[i] - mean;
    mean += d1 / (double)(i + 1u);
    double term = d1 * (vals[i] - mean);
    double y = term - comp;
    double t = m2 + y;
    comp = (t - m2) - y;
    m2 = t;
  }
  return m2 / (double)(count - 1u);
}

double var_welford_weighted_f64(const double *vals, const double *weights,
                                size_t count) {
  double wsum = 0.0;
  double mean = 0.0;
  double m2 = 0.0;
  for (size_t i = 0u; i < count; ++i) {
    double w = weights[i];
    if (w <= 0.0)
      continue;
    double next_w = wsum + w;
    double d = vals[i] - mean;
    double r = d * (w / next_w);
    mean += r;
    m2 += wsum * d * r;
    wsum = next_w;
  }
  return wsum > 0.0 ? (m2 / wsum) : 0.0;
}

static WelfordState welford_chunk(const double *vals, size_t count) {
  WelfordState st = {0.0, 0.0, 0.0};
  for (size_t i = 0u; i < count; ++i) {
    st.count += 1.0;
    double d1 = vals[i] - st.mean;
    st.mean += d1 / st.count;
    st.m2 += d1 * (vals[i] - st.mean);
  }
  return st;
}

double var_chan_merge_f64(const double *vals, size_t count) {
  if (count < 2u)
    return 0.0;
  size_t mid = count >> 1u;
  WelfordState a = welford_chunk(vals, mid);
  WelfordState b = welford_chunk(vals + mid, count - mid);
  double n = a.count + b.count;
  double delta = b.mean - a.mean;
  double m2 = a.m2 + b.m2 + delta * delta * (a.count * b.count / n);
  return m2 / (n - 1.0);
}

double var_welford_sliding_window_f64(const double *vals, size_t count,
                                      size_t win) {
  if (win < 2u || count < win)
    return 0.0;
  double mean = 0.0;
  double m2 = 0.0;
  for (size_t i = 0u; i < win; ++i) {
    double d1 = vals[i] - mean;
    mean += d1 / (double)(i + 1u);
    m2 += d1 * (vals[i] - mean);
  }
  double inv_w = 1.0 / (double)win;
  for (size_t i = win; i < count; ++i) {
    double old_v = vals[i - win];
    double new_v = vals[i];
    double delta = new_v - old_v;
    double old_mean = mean;
    mean += delta * inv_w;
    m2 += delta * ((new_v - mean) + (old_v - old_mean));
  }
  return m2 / (double)(win - 1u);
}

double var_cov_welford_online_f64(const double *xs, const double *ys,
                                  size_t count) {
  if (count < 2u)
    return 0.0;
  double mx = 0.0;
  double my = 0.0;
  double c = 0.0;
  for (size_t i = 0u; i < count; ++i) {
    double n = (double)(i + 1u);
    double dx = xs[i] - mx;
    mx += dx / n;
    double dy = ys[i] - my;
    my += dy / n;
    c += dx * (ys[i] - my);
  }
  return c / (double)(count - 1u);
}

double var_pebay_m3_online_f64(const double *vals, size_t count) {
  double n = 0.0;
  double mean = 0.0;
  double m2 = 0.0;
  double m3 = 0.0;
  for (size_t i = 0u; i < count; ++i) {
    double n1 = n;
    n += 1.0;
    double delta = vals[i] - mean;
    double dn = delta / n;
    double term1 = delta * dn * n1;
    mean += dn;
    m3 += term1 * dn * (n - 2.0) - 3.0 * dn * m2;
    m2 += term1;
  }
  return m3;
}

uint64_t var_integer_exact_u64(const int32_t *vals, size_t count) {
  if (count < 2u)
    return 0u;
  int64_t ref = (int64_t)vals[0];
  int64_t sum = 0;
  uint64_t sum_sq = 0u;
  for (size_t i = 0u; i < count; ++i) {
    int64_t d = (int64_t)vals[i] - ref;
    sum += d;
    sum_sq += (uint64_t)(d * d);
  }
  uint64_t n = (uint64_t)count;
  uint64_t num = n * sum_sq - (uint64_t)(sum * sum);
  return num / (n * (n - 1u));
}

int main(int argc, char **argv) {
  double xs[48];
  double ys[48];
  double ws[48];
  int32_t ivs[48];
  uint32_t base = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0u; i < 48u; ++i) {
    int32_t v = (int32_t)(base * 13u + (uint32_t)i * 7u) % 251 - 125;
    xs[i] = 1000.0 + (double)v * 0.25;
    ys[i] = 500.0 + (double)(v * 3 - (int32_t)i) * 0.125;
    ws[i] = (double)((i % 5u) + 1u);
    ivs[i] = 1000 + v;
  }
  uint64_t mix = f64_bits(var_naive_two_pass_f64(xs, 48u)) ^
                 f64_bits(var_naive_one_pass_f64(xs, 48u)) ^
                 f64_bits(var_welford_online_f64(xs, 48u)) ^
                 f64_bits(var_welford_population_f64(xs, 48u)) ^
                 f64_bits(var_welford_compensated_f64(xs, 48u)) ^
                 f64_bits(var_welford_weighted_f64(xs, ws, 48u)) ^
                 f64_bits(var_chan_merge_f64(xs, 48u)) ^
                 f64_bits(var_welford_sliding_window_f64(xs, 48u, 12u)) ^
                 f64_bits(var_cov_welford_online_f64(xs, ys, 48u)) ^
                 f64_bits(var_pebay_m3_online_f64(xs, 48u)) ^
                 var_integer_exact_u64(ivs, 48u);
  return (int)((mix ^ (mix >> 32u)) & 0x7fu) + (argv[0][0] == 0);
}
