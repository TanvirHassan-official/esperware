#include <stddef.h>
#include <stdint.h>

#define RK_SCALE 1024

// Contrasts RK2 midpoint, Heun, Ralston, RK3, RK4 classic, and RK4 3/8-rule stages.
int64_t rk_rhs_decay(int64_t y, int64_t k, int64_t bias) {
  return -(k * y) / RK_SCALE + bias;
}

int64_t rk_rhs_osc_accel(int64_t x, int64_t w2) {
  return -(w2 * x) / RK_SCALE;
}

int64_t rk_step_rk2_midpoint(int64_t y, int64_t k, int64_t bias, int64_t h) {
  int64_t k1 = rk_rhs_decay(y, k, bias);
  int64_t ym = y + (h * k1) / (2 * RK_SCALE);
  int64_t k2 = rk_rhs_decay(ym, k, bias);
  return y + (h * k2) / RK_SCALE;
}

int64_t rk_step_rk2_heun(int64_t y, int64_t k, int64_t bias, int64_t h) {
  int64_t k1 = rk_rhs_decay(y, k, bias);
  int64_t y1 = y + (h * k1) / RK_SCALE;
  int64_t k2 = rk_rhs_decay(y1, k, bias);
  return y + (h * (k1 + k2)) / (2 * RK_SCALE);
}

int64_t rk_step_rk2_ralston(int64_t y, int64_t k, int64_t bias, int64_t h) {
  int64_t k1 = rk_rhs_decay(y, k, bias);
  int64_t y1 = y + (2 * h * k1) / (3 * RK_SCALE);
  int64_t k2 = rk_rhs_decay(y1, k, bias);
  return y + (h * (k1 + 3 * k2)) / (4 * RK_SCALE);
}

int64_t rk_step_rk3_kutta(int64_t y, int64_t k, int64_t bias, int64_t h) {
  int64_t k1 = rk_rhs_decay(y, k, bias);
  int64_t k2 = rk_rhs_decay(y + (h * k1) / (2 * RK_SCALE), k, bias);
  int64_t k3 = rk_rhs_decay(y + (h * (2 * k2 - k1)) / RK_SCALE, k, bias);
  return y + (h * (k1 + 4 * k2 + k3)) / (6 * RK_SCALE);
}

int64_t rk_step_rk4_classic(int64_t y, int64_t k, int64_t bias, int64_t h) {
  int64_t k1 = rk_rhs_decay(y, k, bias);
  int64_t k2 = rk_rhs_decay(y + (h * k1) / (2 * RK_SCALE), k, bias);
  int64_t k3 = rk_rhs_decay(y + (h * k2) / (2 * RK_SCALE), k, bias);
  int64_t k4 = rk_rhs_decay(y + (h * k3) / RK_SCALE, k, bias);
  return y + (h * (k1 + 2 * k2 + 2 * k3 + k4)) / (6 * RK_SCALE);
}

int64_t rk_step_rk4_38_rule(int64_t y, int64_t k, int64_t bias, int64_t h) {
  int64_t k1 = rk_rhs_decay(y, k, bias);
  int64_t k2 = rk_rhs_decay(y + (h * k1) / (3 * RK_SCALE), k, bias);
  int64_t k3 = rk_rhs_decay(y + (h * (3 * k2 - k1)) / (3 * RK_SCALE), k, bias);
  int64_t k4 = rk_rhs_decay(y + (h * (k1 - k2 + k3)) / RK_SCALE, k, bias);
  return y + (h * (k1 + 3 * k2 + 3 * k3 + k4)) / (8 * RK_SCALE);
}

int64_t rk_integrate_rk4_scalar(int64_t y0, int64_t k, int64_t bias, int64_t h,
                                size_t steps) {
  int64_t y = y0;
  for (size_t i = 0; i < steps; ++i)
    y = rk_step_rk4_classic(y, k, bias, h);
  return y;
}

void rk_integrate_rk4_trace(int64_t y0, int64_t k, int64_t bias, int64_t h,
                            int64_t *out, size_t steps) {
  int64_t y = y0;
  for (size_t i = 0; i < steps; ++i) {
    out[i] = y;
    y = rk_step_rk4_classic(y, k, bias, h);
  }
}

int64_t rk_integrate_rk4_osc(int64_t x0, int64_t v0, int64_t w2, int64_t h,
                             size_t steps, int64_t *out_v) {
  int64_t x = x0;
  int64_t v = v0;
  for (size_t i = 0; i < steps; ++i) {
    int64_t kx1 = v;
    int64_t kv1 = rk_rhs_osc_accel(x, w2);
    int64_t kx2 = v + (h * kv1) / (2 * RK_SCALE);
    int64_t kv2 = rk_rhs_osc_accel(x + (h * kx1) / (2 * RK_SCALE), w2);
    int64_t kx3 = v + (h * kv2) / (2 * RK_SCALE);
    int64_t kv3 = rk_rhs_osc_accel(x + (h * kx2) / (2 * RK_SCALE), w2);
    int64_t kx4 = v + (h * kv3) / RK_SCALE;
    int64_t kv4 = rk_rhs_osc_accel(x + (h * kx3) / RK_SCALE, w2);
    x += (h * (kx1 + 2 * kx2 + 2 * kx3 + kx4)) / (6 * RK_SCALE);
    v += (h * (kv1 + 2 * kv2 + 2 * kv3 + kv4)) / (6 * RK_SCALE);
  }
  *out_v = v;
  return x;
}

int main(int argc, char **argv) {
  int64_t base = (int64_t)(argc & 15);
  int64_t y0 = 2048 + base * 32;
  int64_t k = 512 + base * 16;
  int64_t bias = 128 + base * 4;
  int64_t h = 128;
  int64_t trace[16];
  rk_integrate_rk4_trace(y0, k, bias, h, trace, 16u);
  int64_t out_v = 0;
  int64_t out_x = rk_integrate_rk4_osc(1024, base * 24, 1024, 64, 24u, &out_v);
  int64_t acc = trace[15] + out_x + out_v;
  acc += rk_rhs_decay(y0, k, bias);
  acc += rk_rhs_osc_accel(y0, 1024);
  acc += rk_step_rk2_midpoint(y0, k, bias, h);
  acc += rk_step_rk2_heun(y0, k, bias, h);
  acc += rk_step_rk2_ralston(y0, k, bias, h);
  acc += rk_step_rk3_kutta(y0, k, bias, h);
  acc += rk_step_rk4_classic(y0, k, bias, h);
  acc += rk_step_rk4_38_rule(y0, k, bias, h);
  acc += rk_integrate_rk4_scalar(y0, k, bias, h, 16u);
  uint64_t mix = (uint64_t)acc ^ (uint64_t)(argv[0][0] == 0);
  return (int)(mix & 0x7fu);
}
