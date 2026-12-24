#include <stddef.h>
#include <stdint.h>

#define EUL_SCALE 1024

// Contrasts explicit, implicit, symplectic, predictor-corrector, and substepped Euler.
int64_t euler_rhs_decay(int64_t y, int64_t k) {
  return -(k * y) / EUL_SCALE;
}

int64_t euler_rhs_affine(int64_t t, int64_t y, int64_t k, int64_t drive) {
  int64_t ripple = ((t / 64) & 3) * 16;
  return -(k * y) / EUL_SCALE + drive + ripple;
}

int64_t euler_explicit_scalar(int64_t y0, int64_t k, int64_t dt, size_t steps) {
  int64_t y = y0;
  for (size_t i = 0; i < steps; ++i)
    y += (dt * euler_rhs_decay(y, k)) / EUL_SCALE;
  return y;
}

void euler_explicit_trace(int64_t y0, int64_t k, int64_t drive, int64_t dt,
                          int64_t *out, size_t steps) {
  int64_t y = y0;
  int64_t t = 0;
  for (size_t i = 0; i < steps; ++i) {
    out[i] = y;
    y += (dt * euler_rhs_affine(t, y, k, drive)) / EUL_SCALE;
    t += dt;
  }
}

int64_t euler_implicit_decay(int64_t y0, int64_t k, int64_t dt, size_t steps) {
  int64_t y = y0;
  int64_t den = EUL_SCALE + (k * dt) / EUL_SCALE;
  if (den == 0)
    return y;
  for (size_t i = 0; i < steps; ++i)
    y = (y * EUL_SCALE) / den;
  return y;
}

int64_t euler_implicit_fixed_point(int64_t y0, int64_t k, int64_t drive,
                                   int64_t dt, size_t steps) {
  int64_t y = y0;
  int64_t t = 0;
  for (size_t i = 0; i < steps; ++i) {
    int64_t guess = y;
    int64_t nt = t + dt;
    for (size_t it = 0; it < 4u; ++it)
      guess = y + (dt * euler_rhs_affine(nt, guess, k, drive)) / EUL_SCALE;
    y = guess;
    t = nt;
  }
  return y;
}

int64_t euler_explicit_osc(int64_t x0, int64_t v0, int64_t w2, int64_t dt,
                           size_t steps, int64_t *out_v) {
  int64_t x = x0;
  int64_t v = v0;
  for (size_t i = 0; i < steps; ++i) {
    int64_t ax = -(w2 * x) / EUL_SCALE;
    int64_t nx = x + (dt * v) / EUL_SCALE;
    int64_t nv = v + (dt * ax) / EUL_SCALE;
    x = nx;
    v = nv;
  }
  *out_v = v;
  return x;
}

int64_t euler_symplectic_osc(int64_t x0, int64_t v0, int64_t w2, int64_t dt,
                             size_t steps, int64_t *out_v) {
  int64_t x = x0;
  int64_t v = v0;
  for (size_t i = 0; i < steps; ++i) {
    int64_t ax = -(w2 * x) / EUL_SCALE;
    v += (dt * ax) / EUL_SCALE;
    x += (dt * v) / EUL_SCALE;
  }
  *out_v = v;
  return x;
}

int64_t euler_heun_corrector(int64_t y0, int64_t k, int64_t drive, int64_t dt,
                             size_t steps) {
  int64_t y = y0;
  int64_t t = 0;
  for (size_t i = 0; i < steps; ++i) {
    int64_t f0 = euler_rhs_affine(t, y, k, drive);
    int64_t pred = y + (dt * f0) / EUL_SCALE;
    int64_t f1 = euler_rhs_affine(t + dt, pred, k, drive);
    y += (dt * (f0 + f1)) / (2 * EUL_SCALE);
    t += dt;
  }
  return y;
}

int64_t euler_midpoint_step(int64_t y0, int64_t k, int64_t drive, int64_t dt,
                            size_t steps) {
  int64_t y = y0;
  int64_t t = 0;
  int64_t h = dt / 2;
  for (size_t i = 0; i < steps; ++i) {
    int64_t f0 = euler_rhs_affine(t, y, k, drive);
    int64_t ym = y + (h * f0) / EUL_SCALE;
    int64_t fm = euler_rhs_affine(t + h, ym, k, drive);
    y += (dt * fm) / EUL_SCALE;
    t += dt;
  }
  return y;
}

int64_t euler_substep_half(int64_t y0, int64_t k, int64_t dt, size_t steps) {
  int64_t y = y0;
  int64_t h = dt / 2;
  for (size_t i = 0; i < steps; ++i) {
    y += (h * euler_rhs_decay(y, k)) / EUL_SCALE;
    y += (h * euler_rhs_decay(y, k)) / EUL_SCALE;
  }
  return y;
}

int64_t euler_osc_energy(int64_t x, int64_t v, int64_t w2) {
  return (v * v) / EUL_SCALE + (w2 * ((x * x) / EUL_SCALE)) / EUL_SCALE;
}

int main(int argc, char **argv) {
  int64_t base = (int64_t)(argc & 15);
  int64_t y0 = 1024 + base * 64;
  int64_t k = 512 + base * 16;
  int64_t drive = 128 + base * 8;
  int64_t dt = 128;
  int64_t trace[16];
  euler_explicit_trace(y0, k, drive, dt, trace, 16u);
  int64_t v_exp = 0;
  int64_t v_sym = 0;
  int64_t x_exp = euler_explicit_osc(1024, base * 16, 1024, 64, 24u, &v_exp);
  int64_t x_sym = euler_symplectic_osc(1024, base * 16, 1024, 64, 24u, &v_sym);
  int64_t acc = trace[15];
  acc += euler_rhs_decay(y0, k);
  acc += euler_rhs_affine(256, y0, k, drive);
  acc += euler_explicit_scalar(y0, k, dt, 16u);
  acc += euler_implicit_decay(y0, k, dt, 16u);
  acc += euler_implicit_fixed_point(y0, k, drive, dt, 16u);
  acc += x_exp + v_exp + x_sym + v_sym;
  acc += euler_heun_corrector(y0, k, drive, dt, 16u);
  acc += euler_midpoint_step(y0, k, drive, dt, 16u);
  acc += euler_substep_half(y0, k, dt, 16u);
  acc += euler_osc_energy(x_sym, v_sym, 1024);
  acc += euler_osc_energy(x_exp, v_exp, 1024);
  uint64_t mix = (uint64_t)acc ^ (uint64_t)(argv[0][0] == 0);
  return (int)(mix & 0x7fu);
}
