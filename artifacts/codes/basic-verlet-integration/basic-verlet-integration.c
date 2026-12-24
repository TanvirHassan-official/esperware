#include <stddef.h>
#include <stdint.h>

#define VRL_SCALE 1024

typedef struct {
  int64_t x;
  int64_t v;
  int64_t a;
} ParticleAoS;

// Contrasts position/velocity Verlet, leapfrog, Beeman, and AoS vs SoA layouts.
int64_t verlet_accel_spring(int64_t x, int64_t k) {
  return -(k * x) / VRL_SCALE;
}

int64_t verlet_accel_gravity_drag(int64_t v, int64_t g, int64_t drag) {
  return g - (drag * v) / VRL_SCALE;
}

int64_t verlet_position_step(int64_t x, int64_t x_prev, int64_t a,
                             int64_t dt2_q10) {
  return 2 * x - x_prev + (a * dt2_q10) / VRL_SCALE;
}

int64_t verlet_position_loop(int64_t x0, int64_t v0, int64_t k, int64_t dt,
                             size_t steps) {
  int64_t dt2 = (dt * dt) / VRL_SCALE;
  int64_t a0 = verlet_accel_spring(x0, k);
  int64_t x_prev = x0 - (v0 * dt) / VRL_SCALE + (a0 * dt2) / (2 * VRL_SCALE);
  int64_t x = x0;
  for (size_t i = 0; i < steps; ++i) {
    int64_t a = verlet_accel_spring(x, k);
    int64_t next = verlet_position_step(x, x_prev, a, dt2);
    x_prev = x;
    x = next;
  }
  return x;
}

int64_t verlet_velocity_step(int64_t *x, int64_t *v, int64_t *a, int64_t k,
                             int64_t dt) {
  int64_t dt2 = (dt * dt) / VRL_SCALE;
  int64_t nx = *x + (*v * dt) / VRL_SCALE + (*a * dt2) / (2 * VRL_SCALE);
  int64_t na = verlet_accel_spring(nx, k);
  int64_t nv = *v + ((*a + na) * dt) / (2 * VRL_SCALE);
  *x = nx;
  *v = nv;
  *a = na;
  return nx;
}

int64_t verlet_velocity_loop(int64_t x0, int64_t v0, int64_t k, int64_t dt,
                             size_t steps, int64_t *out_v) {
  int64_t x = x0;
  int64_t v = v0;
  int64_t a = verlet_accel_spring(x, k);
  for (size_t i = 0; i < steps; ++i)
    verlet_velocity_step(&x, &v, &a, k, dt);
  *out_v = v;
  return x;
}

int64_t verlet_leapfrog_loop(int64_t x0, int64_t v0, int64_t k, int64_t dt,
                             size_t steps, int64_t *out_v) {
  int64_t x = x0;
  int64_t v_half = v0 + (verlet_accel_spring(x0, k) * dt) / (2 * VRL_SCALE);
  for (size_t i = 0; i < steps; ++i) {
    x += (v_half * dt) / VRL_SCALE;
    int64_t a = verlet_accel_spring(x, k);
    v_half += (a * dt) / VRL_SCALE;
  }
  int64_t a_end = verlet_accel_spring(x, k);
  *out_v = v_half - (a_end * dt) / (2 * VRL_SCALE);
  return x;
}

int64_t verlet_beeman_loop(int64_t x0, int64_t v0, int64_t k, int64_t dt,
                           size_t steps, int64_t *out_v) {
  int64_t dt2 = (dt * dt) / VRL_SCALE;
  int64_t x = x0;
  int64_t v = v0;
  int64_t a_cur = verlet_accel_spring(x, k);
  int64_t a_prev = a_cur;
  for (size_t i = 0; i < steps; ++i) {
    int64_t nx = x + (v * dt) / VRL_SCALE +
                 ((4 * a_cur - a_prev) * dt2) / (6 * VRL_SCALE);
    int64_t a_next = verlet_accel_spring(nx, k);
    int64_t nv = v + ((2 * a_next + 5 * a_cur - a_prev) * dt) / (6 * VRL_SCALE);
    x = nx;
    v = nv;
    a_prev = a_cur;
    a_cur = a_next;
  }
  *out_v = v;
  return x;
}

int64_t verlet_aos_step(ParticleAoS *particles, size_t count, int64_t k,
                        int64_t dt) {
  int64_t dt2 = (dt * dt) / VRL_SCALE;
  int64_t sum = 0;
  for (size_t i = 0; i < count; ++i) {
    ParticleAoS *p = &particles[i];
    int64_t nx = p->x + (p->v * dt) / VRL_SCALE + (p->a * dt2) / (2 * VRL_SCALE);
    int64_t na = verlet_accel_spring(nx, k);
    p->v += ((p->a + na) * dt) / (2 * VRL_SCALE);
    p->x = nx;
    p->a = na;
    sum += nx;
  }
  return sum;
}

int64_t verlet_soa_step(int64_t *xs, int64_t *vs, int64_t *as, size_t count,
                        int64_t k, int64_t dt) {
  int64_t dt2 = (dt * dt) / VRL_SCALE;
  int64_t sum = 0;
  for (size_t i = 0; i < count; ++i) {
    int64_t nx = xs[i] + (vs[i] * dt) / VRL_SCALE + (as[i] * dt2) / (2 * VRL_SCALE);
    int64_t na = verlet_accel_spring(nx, k);
    vs[i] += ((as[i] + na) * dt) / (2 * VRL_SCALE);
    xs[i] = nx;
    as[i] = na;
    sum += nx;
  }
  return sum;
}

int64_t verlet_clamp_box(int64_t x0, int64_t x_prev0, int64_t g, int64_t drag,
                         int64_t dt, int64_t lo, int64_t hi, size_t steps) {
  int64_t dt2 = (dt * dt) / VRL_SCALE;
  int64_t x = x0;
  int64_t x_prev = x_prev0;
  for (size_t i = 0; i < steps; ++i) {
    int64_t v = ((x - x_prev) * VRL_SCALE) / dt;
    int64_t a = verlet_accel_gravity_drag(v, g, drag);
    int64_t nx = verlet_position_step(x, x_prev, a, dt2);
    x_prev = x;
    if (nx < lo) {
      int64_t over = lo - nx;
      nx = lo + over / 2;
      x_prev = lo;
    } else if (nx > hi) {
      int64_t over = nx - hi;
      nx = hi - over / 2;
      x_prev = hi;
    }
    x = nx;
  }
  return x;
}

int64_t verlet_mechanical_energy(int64_t x, int64_t v, int64_t k) {
  return (v * v) / (2 * VRL_SCALE) +
         (k * ((x * x) / VRL_SCALE)) / (2 * VRL_SCALE);
}

int main(int argc, char **argv) {
  int64_t base = (int64_t)(argc & 15);
  int64_t x0 = 1024 + base * 16;
  int64_t v0 = 64 * (base - 7);
  int64_t k = 1024 + base * 32;
  int64_t dt = 64;
  ParticleAoS aos[16];
  int64_t xs[16];
  int64_t vs[16];
  int64_t as[16];
  for (size_t i = 0; i < 16u; ++i) {
    int64_t px = x0 + (int64_t)i * 32;
    int64_t pv = v0 - (int64_t)i * 8;
    int64_t pa = verlet_accel_spring(px, k);
    aos[i] = (ParticleAoS){px, pv, pa};
    xs[i] = px;
    vs[i] = pv;
    as[i] = pa;
  }
  int64_t v_vv = 0;
  int64_t v_lf = 0;
  int64_t v_bm = 0;
  int64_t x_vv = verlet_velocity_loop(x0, v0, k, dt, 24u, &v_vv);
  int64_t x_lf = verlet_leapfrog_loop(x0, v0, k, dt, 24u, &v_lf);
  int64_t x_bm = verlet_beeman_loop(x0, v0, k, dt, 24u, &v_bm);
  int64_t acc = x_vv + v_vv + x_lf + v_lf + x_bm + v_bm;
  acc += verlet_position_loop(x0, v0, k, dt, 24u);
  acc += verlet_aos_step(aos, 16u, k, dt);
  acc += verlet_soa_step(xs, vs, as, 16u, k, dt);
  acc += verlet_clamp_box(512, 480, -256, 32, dt, 0, 2048, 24u);
  acc += verlet_mechanical_energy(x_vv, v_vv, k);
  acc += verlet_mechanical_energy(x_lf, v_lf, k);
  uint64_t mix = (uint64_t)acc ^ (uint64_t)(argv[0][0] == 0);
  return (int)(mix & 0x7fu);
}
