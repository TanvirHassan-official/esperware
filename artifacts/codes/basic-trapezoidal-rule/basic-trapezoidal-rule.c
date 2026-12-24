#include <stddef.h>
#include <stdint.h>

#define TRAP_SCALE 1024

// Contrasts endpoint/pairwise/pointer/unrolled composite loops, Romberg, and midpoint.
int64_t trap_eval_poly(const int64_t *coeffs, size_t count, int64_t x) {
  int64_t acc = 0;
  for (size_t i = count; i > 0u; --i)
    acc = (acc * x) / TRAP_SCALE + coeffs[i - 1u];
  return acc;
}

int64_t trap_single_panel(int64_t y0, int64_t y1, int64_t dx) {
  return ((y0 + y1) * dx) / (2 * TRAP_SCALE);
}

int64_t trap_composite_endpoints(const int64_t *ys, size_t count, int64_t dx) {
  if (count < 2u)
    return 0;
  int64_t sum = ys[0] + ys[count - 1u];
  for (size_t i = 1u; i + 1u < count; ++i)
    sum += 2 * ys[i];
  return (sum * dx) / (2 * TRAP_SCALE);
}

int64_t trap_composite_pairwise(const int64_t *ys, size_t count, int64_t dx) {
  int64_t sum = 0;
  for (size_t i = 0; i + 1u < count; ++i)
    sum += ys[i] + ys[i + 1u];
  return (sum * dx) / (2 * TRAP_SCALE);
}

int64_t trap_composite_pointer(const int64_t *ys, size_t count, int64_t dx) {
  if (count < 2u)
    return 0;
  const int64_t *end = ys + count - 1u;
  int64_t sum = *ys + *end;
  for (const int64_t *p = ys + 1u; p != end; ++p)
    sum += 2 * (*p);
  return (sum * dx) / (2 * TRAP_SCALE);
}

int64_t trap_composite_unrolled2(const int64_t *ys, size_t count, int64_t dx) {
  if (count < 2u)
    return 0;
  int64_t sum = ys[0] + ys[count - 1u];
  size_t i = 1u;
  size_t limit = count - 1u;
  for (; i + 1u < limit; i += 2u)
    sum += 2 * (ys[i] + ys[i + 1u]);
  for (; i < limit; ++i)
    sum += 2 * ys[i];
  return (sum * dx) / (2 * TRAP_SCALE);
}

int64_t trap_nonuniform_grid(const int64_t *xs, const int64_t *ys,
                             size_t count) {
  int64_t area = 0;
  for (size_t i = 0; i + 1u < count; ++i)
    area += ((xs[i + 1u] - xs[i]) * (ys[i] + ys[i + 1u])) / (2 * TRAP_SCALE);
  return area;
}

int64_t trap_func_uniform(const int64_t *coeffs, size_t deg_len, int64_t a,
                          int64_t b, size_t panels) {
  if (panels == 0u)
    return 0;
  int64_t dx = (b - a) / (int64_t)panels;
  int64_t sum = trap_eval_poly(coeffs, deg_len, a) +
                trap_eval_poly(coeffs, deg_len, b);
  for (size_t i = 1u; i < panels; ++i)
    sum += 2 * trap_eval_poly(coeffs, deg_len, a + (int64_t)i * dx);
  return (sum * dx) / (2 * TRAP_SCALE);
}

void trap_cumulative_prefix(const int64_t *ys, int64_t *out, size_t count,
                            int64_t dx) {
  if (count == 0u)
    return;
  int64_t acc = 0;
  out[0] = 0;
  for (size_t i = 1u; i < count; ++i) {
    acc += ((ys[i - 1u] + ys[i]) * dx) / (2 * TRAP_SCALE);
    out[i] = acc;
  }
}

int64_t trap_refine_reuse(const int64_t *coeffs, size_t deg_len, int64_t a,
                          int64_t b, size_t coarse_panels, int64_t *out_coarse) {
  if (coarse_panels == 0u) {
    *out_coarse = 0;
    return 0;
  }
  int64_t dx = (b - a) / (int64_t)coarse_panels;
  int64_t t_coarse = trap_func_uniform(coeffs, deg_len, a, b, coarse_panels);
  int64_t mid_sum = 0;
  for (size_t i = 0; i < coarse_panels; ++i) {
    int64_t xm = a + (int64_t)i * dx + dx / 2;
    mid_sum += trap_eval_poly(coeffs, deg_len, xm);
  }
  *out_coarse = t_coarse;
  return t_coarse / 2 + (mid_sum * dx) / (2 * TRAP_SCALE);
}

int64_t trap_romberg_extrap(int64_t t_coarse, int64_t t_fine) {
  return (4 * t_fine - t_coarse) / 3;
}

int64_t trap_midpoint_compare(const int64_t *coeffs, size_t deg_len, int64_t a,
                              int64_t b, size_t panels) {
  if (panels == 0u)
    return 0;
  int64_t dx = (b - a) / (int64_t)panels;
  int64_t sum = 0;
  for (size_t i = 0; i < panels; ++i) {
    int64_t xm = a + (int64_t)i * dx + dx / 2;
    sum += trap_eval_poly(coeffs, deg_len, xm);
  }
  return (sum * dx) / TRAP_SCALE;
}

int main(int argc, char **argv) {
  int64_t base = (int64_t)(argc & 15);
  int64_t coeffs[4] = {1024 + base * 16, 512, 256, 128};
  int64_t xs[33];
  int64_t ys[33];
  int64_t prefix[33];
  int64_t dx = 64;
  for (size_t i = 0; i < 33u; ++i) {
    xs[i] = (int64_t)i * dx;
    ys[i] = trap_eval_poly(coeffs, 4u, xs[i]);
  }
  trap_cumulative_prefix(ys, prefix, 33u, dx);
  int64_t coarse = 0;
  int64_t fine = trap_refine_reuse(coeffs, 4u, 0, 2048, 16u, &coarse);
  int64_t acc = prefix[32];
  acc += trap_single_panel(ys[0], ys[1], dx);
  acc += trap_composite_endpoints(ys, 33u, dx);
  acc += trap_composite_pairwise(ys, 33u, dx);
  acc += trap_composite_pointer(ys, 33u, dx);
  acc += trap_composite_unrolled2(ys, 33u, dx);
  acc += trap_nonuniform_grid(xs, ys, 33u);
  acc += trap_func_uniform(coeffs, 4u, 0, 2048, 32u);
  acc += coarse + fine;
  acc += trap_romberg_extrap(coarse, fine);
  acc += trap_midpoint_compare(coeffs, 4u, 0, 2048, 32u);
  uint64_t mix = (uint64_t)acc ^ (uint64_t)(argv[0][0] == 0);
  return (int)(mix & 0x7fu);
}
