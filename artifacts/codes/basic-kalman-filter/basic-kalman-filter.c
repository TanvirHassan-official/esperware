#include <stddef.h>
#include <stdint.h>

static const int64_t KF_Q = 1024;

typedef struct {
  int64_t x;
  int64_t p;
} Kf1DState;

typedef struct {
  int64_t pos;
  int64_t vel;
  int64_t p00;
  int64_t p01;
  int64_t p10;
  int64_t p11;
} Kf2DState;

// Q10 fixed-point Kalman filter: 1D scalar, Joseph form, 2D constant-velocity, alpha-beta, RTS smoother.
int64_t kf1d_predict_state(int64_t x, int64_t a, int64_t b, int64_t u) {
  return (a * x + b * u) / KF_Q;
}

int64_t kf1d_predict_cov(int64_t p, int64_t a, int64_t q) {
  int64_t aa = (a * a) / KF_Q;
  return (aa * p) / KF_Q + q;
}

int64_t kf1d_innovation(int64_t z, int64_t h, int64_t x) {
  return z - (h * x) / KF_Q;
}

int64_t kf1d_gain(int64_t p, int64_t h, int64_t r) {
  int64_t ph = (p * h) / KF_Q;
  int64_t s = (ph * h) / KF_Q + r;
  if (s == 0)
    return 0;
  return (ph * KF_Q) / s;
}

int64_t kf1d_update_cov_joseph(int64_t p, int64_t k, int64_t h, int64_t r) {
  int64_t imkh = KF_Q - (k * h) / KF_Q;
  int64_t term1 = (((imkh * imkh) / KF_Q) * p) / KF_Q;
  int64_t term2 = (((k * k) / KF_Q) * r) / KF_Q;
  return term1 + term2;
}

Kf1DState kf1d_step_standard(Kf1DState st, int64_t z, int64_t a, int64_t h,
                            int64_t q, int64_t r) {
  int64_t x_pred = kf1d_predict_state(st.x, a, 0, 0);
  int64_t p_pred = kf1d_predict_cov(st.p, a, q);
  int64_t innov = kf1d_innovation(z, h, x_pred);
  int64_t k = kf1d_gain(p_pred, h, r);
  Kf1DState out;
  out.x = x_pred + (k * innov) / KF_Q;
  out.p = ((KF_Q - (k * h) / KF_Q) * p_pred) / KF_Q;
  return out;
}

Kf1DState kf1d_step_joseph(Kf1DState st, int64_t z, int64_t a, int64_t h,
                          int64_t q, int64_t r) {
  int64_t x_pred = kf1d_predict_state(st.x, a, 0, 0);
  int64_t p_pred = kf1d_predict_cov(st.p, a, q);
  int64_t innov = kf1d_innovation(z, h, x_pred);
  int64_t k = kf1d_gain(p_pred, h, r);
  Kf1DState out;
  out.x = x_pred + (k * innov) / KF_Q;
  out.p = kf1d_update_cov_joseph(p_pred, k, h, r);
  return out;
}

Kf2DState kf2d_predict_state(Kf2DState st, int64_t dt) {
  st.pos += (st.vel * dt) / KF_Q;
  return st;
}

Kf2DState kf2d_predict_cov(Kf2DState st, int64_t dt, int64_t q_pos,
                           int64_t q_vel) {
  int64_t fp00 = st.p00 + (dt * st.p10) / KF_Q;
  int64_t fp01 = st.p01 + (dt * st.p11) / KF_Q;
  int64_t fp10 = st.p10;
  int64_t fp11 = st.p11;
  st.p00 = fp00 + (fp01 * dt) / KF_Q + q_pos;
  st.p01 = fp01;
  st.p10 = fp10 + (fp11 * dt) / KF_Q;
  st.p11 = fp11 + q_vel;
  return st;
}

Kf2DState kf2d_update_pos(Kf2DState st, int64_t z_pos, int64_t r_pos) {
  int64_t s = st.p00 + r_pos;
  if (s == 0)
    return st;
  int64_t k0 = (st.p00 * KF_Q) / s;
  int64_t k1 = (st.p10 * KF_Q) / s;
  int64_t innov = z_pos - st.pos;
  st.pos += (k0 * innov) / KF_Q;
  st.vel += (k1 * innov) / KF_Q;
  int64_t p00 = st.p00;
  int64_t p01 = st.p01;
  st.p00 -= (k0 * p00) / KF_Q;
  st.p01 -= (k0 * p01) / KF_Q;
  st.p10 -= (k1 * p00) / KF_Q;
  st.p11 -= (k1 * p01) / KF_Q;
  return st;
}

Kf2DState kf2d_alpha_beta(Kf2DState st, int64_t z_pos, int64_t dt,
                          int64_t alpha, int64_t beta) {
  st.pos += (st.vel * dt) / KF_Q;
  int64_t innov = z_pos - st.pos;
  st.pos += (alpha * innov) / KF_Q;
  if (dt != 0)
    st.vel += ((beta * innov) / dt);
  return st;
}

int64_t kf1d_smooth_rts(int64_t x_filt, int64_t p_filt, int64_t x_next_smooth,
                        int64_t a, int64_t q) {
  int64_t x_pred = (a * x_filt) / KF_Q;
  int64_t p_pred = kf1d_predict_cov(p_filt, a, q);
  if (p_pred == 0)
    return x_filt;
  int64_t c = (((p_filt * a) / KF_Q) * KF_Q) / p_pred;
  return x_filt + (c * (x_next_smooth - x_pred)) / KF_Q;
}

int main(int argc, char **argv) {
  int64_t zs[16];
  int64_t seed = (int64_t)(argc & 15);
  for (size_t i = 0; i < 16u; ++i)
    zs[i] = (int64_t)(i * 256u) + ((int64_t)((i * 5u + (size_t)seed) & 7u) - 3) * 32;
  Kf1DState s_std = {0, KF_Q};
  Kf1DState s_jos = {0, KF_Q};
  Kf2DState s_2d = {0, 0, KF_Q, 0, 0, KF_Q};
  Kf2DState s_ab = {0, 0, 0, 0, 0, 0};
  int64_t acc = 0;
  for (size_t i = 0; i < 16u; ++i) {
    s_std = kf1d_step_standard(s_std, zs[i], KF_Q, KF_Q, 64, 256);
    s_jos = kf1d_step_joseph(s_jos, zs[i], KF_Q, KF_Q, 64, 256);
    s_2d = kf2d_predict_state(s_2d, 512);
    s_2d = kf2d_predict_cov(s_2d, 512, 32, 32);
    s_2d = kf2d_update_pos(s_2d, zs[i], 256);
    s_ab = kf2d_alpha_beta(s_ab, zs[i], 512, 512, 128);
    acc += s_std.x + s_jos.p + s_2d.pos + s_2d.vel + s_ab.pos;
  }
  acc += kf1d_smooth_rts(s_std.x, s_std.p, zs[15], KF_Q, 64);
  uint64_t mix = (uint64_t)acc ^ (uint64_t)(argv[0][0] == 0);
  return (int)(mix & 0x7fu);
}
