#include <stddef.h>
#include <stdint.h>

static const int64_t GD_Q = 1024;

// Q10 fixed-point gradient descent variants: batch, SGD, mini-batch, momentum, Nesterov, AdaGrad, L1/L2, clip.
int64_t gd_predict_dot(const int64_t *w, int64_t bias, const int64_t *x,
                       size_t dim) {
  int64_t sum = bias;
  for (size_t d = 0; d < dim; ++d)
    sum += (w[d] * x[d]) / GD_Q;
  return sum;
}

int64_t gd_mse_loss(const int64_t *xs, const int64_t *ys, size_t n, size_t dim,
                    const int64_t *w, int64_t bias) {
  int64_t total = 0;
  for (size_t i = 0; i < n; ++i) {
    int64_t err = gd_predict_dot(w, bias, xs + i * dim, dim) - ys[i];
    total += (err * err) / GD_Q;
  }
  return (n == 0u) ? 0 : total / (int64_t)n;
}

void gd_batch_step(const int64_t *xs, const int64_t *ys, size_t n, size_t dim,
                   int64_t *w, int64_t *bias, int64_t lr) {
  int64_t grad_w[8];
  for (size_t d = 0; d < dim; ++d)
    grad_w[d] = 0;
  int64_t grad_b = 0;
  for (size_t i = 0; i < n; ++i) {
    const int64_t *xi = xs + i * dim;
    int64_t err = gd_predict_dot(w, *bias, xi, dim) - ys[i];
    for (size_t d = 0; d < dim; ++d)
      grad_w[d] += (err * xi[d]) / GD_Q;
    grad_b += err;
  }
  if (n == 0u)
    return;
  for (size_t d = 0; d < dim; ++d)
    w[d] -= (lr * (grad_w[d] / (int64_t)n)) / GD_Q;
  *bias -= (lr * (grad_b / (int64_t)n)) / GD_Q;
}

void gd_sgd_step(const int64_t *x, int64_t y, size_t dim, int64_t *w,
                 int64_t *bias, int64_t lr) {
  int64_t err = gd_predict_dot(w, *bias, x, dim) - y;
  for (size_t d = 0; d < dim; ++d) {
    int64_t g = (err * x[d]) / GD_Q;
    w[d] -= (lr * g) / GD_Q;
  }
  *bias -= (lr * err) / GD_Q;
}

void gd_minibatch_step(const int64_t *xs, const int64_t *ys, size_t start,
                       size_t bs, size_t dim, int64_t *w, int64_t *bias,
                       int64_t lr) {
  gd_batch_step(xs + start * dim, ys + start, bs, dim, w, bias, lr);
}

void gd_momentum_step(const int64_t *xs, const int64_t *ys, size_t n,
                      size_t dim, int64_t *w, int64_t *vel, int64_t *bias,
                      int64_t lr, int64_t beta) {
  int64_t grad_w[8];
  for (size_t d = 0; d < dim; ++d)
    grad_w[d] = 0;
  int64_t grad_b = 0;
  for (size_t i = 0; i < n; ++i) {
    const int64_t *xi = xs + i * dim;
    int64_t err = gd_predict_dot(w, *bias, xi, dim) - ys[i];
    for (size_t d = 0; d < dim; ++d)
      grad_w[d] += (err * xi[d]) / GD_Q;
    grad_b += err;
  }
  for (size_t d = 0; d < dim; ++d) {
    int64_t g = (n == 0u) ? 0 : grad_w[d] / (int64_t)n;
    vel[d] = (beta * vel[d] + lr * g) / GD_Q;
    w[d] -= vel[d];
  }
  *bias -= (n == 0u) ? 0 : (lr * (grad_b / (int64_t)n)) / GD_Q;
}

void gd_nesterov_step(const int64_t *xs, const int64_t *ys, size_t n,
                      size_t dim, int64_t *w, int64_t *vel, int64_t *bias,
                      int64_t lr, int64_t beta) {
  int64_t look[8];
  for (size_t d = 0; d < dim; ++d)
    look[d] = w[d] - (beta * vel[d]) / GD_Q;
  int64_t grad_w[8];
  for (size_t d = 0; d < dim; ++d)
    grad_w[d] = 0;
  for (size_t i = 0; i < n; ++i) {
    const int64_t *xi = xs + i * dim;
    int64_t err = gd_predict_dot(look, *bias, xi, dim) - ys[i];
    for (size_t d = 0; d < dim; ++d)
      grad_w[d] += (err * xi[d]) / GD_Q;
  }
  for (size_t d = 0; d < dim; ++d) {
    int64_t g = (n == 0u) ? 0 : grad_w[d] / (int64_t)n;
    vel[d] = (beta * vel[d] + lr * g) / GD_Q;
    w[d] -= vel[d];
  }
}

uint64_t gd_isqrt_u64(uint64_t n) {
  uint64_t res = 0u;
  uint64_t bit = 1ull << 62u;
  while (bit > n)
    bit >>= 2u;
  while (bit != 0u) {
    if (n >= res + bit) {
      n -= res + bit;
      res = (res >> 1u) + bit;
    } else {
      res >>= 1u;
    }
    bit >>= 2u;
  }
  return res;
}

void gd_adagrad_step(const int64_t *x, int64_t y, size_t dim, int64_t *w,
                     int64_t *accum, int64_t *bias, int64_t lr) {
  int64_t err = gd_predict_dot(w, *bias, x, dim) - y;
  for (size_t d = 0; d < dim; ++d) {
    int64_t g = (err * x[d]) / GD_Q;
    accum[d] += (g * g) / GD_Q;
    int64_t denom = (int64_t)gd_isqrt_u64((uint64_t)(accum[d] * GD_Q)) + 1;
    w[d] -= (lr * g) / denom;
  }
  *bias -= (lr * err) / GD_Q;
}

void gd_l2_ridge_step(const int64_t *xs, const int64_t *ys, size_t n,
                      size_t dim, int64_t *w, int64_t *bias, int64_t lr,
                      int64_t lambda) {
  int64_t prev[8];
  for (size_t d = 0; d < dim; ++d)
    prev[d] = w[d];
  gd_batch_step(xs, ys, n, dim, w, bias, lr);
  for (size_t d = 0; d < dim; ++d)
    w[d] -= (lr * ((lambda * prev[d]) / GD_Q)) / GD_Q;
}

void gd_l1_lasso_step(const int64_t *xs, const int64_t *ys, size_t n,
                      size_t dim, int64_t *w, int64_t *bias, int64_t lr,
                      int64_t lambda) {
  int64_t prev[8];
  for (size_t d = 0; d < dim; ++d)
    prev[d] = w[d];
  gd_batch_step(xs, ys, n, dim, w, bias, lr);
  for (size_t d = 0; d < dim; ++d) {
    int64_t sgn = (prev[d] > 0) ? GD_Q : ((prev[d] < 0) ? -GD_Q : 0);
    w[d] -= (lr * ((lambda * sgn) / GD_Q)) / GD_Q;
  }
}

void gd_clip_step(const int64_t *x, int64_t y, size_t dim, int64_t *w,
                  int64_t *bias, int64_t lr, int64_t max_grad) {
  int64_t err = gd_predict_dot(w, *bias, x, dim) - y;
  for (size_t d = 0; d < dim; ++d) {
    int64_t g = (err * x[d]) / GD_Q;
    if (g > max_grad)
      g = max_grad;
    else if (g < -max_grad)
      g = -max_grad;
    w[d] -= (lr * g) / GD_Q;
  }
  *bias -= (lr * err) / GD_Q;
}

int main(int argc, char **argv) {
  const size_t n = 16u;
  const size_t dim = 3u;
  int64_t xs[48], ys[16];
  int64_t w1[3] = {0, 0, 0}, w2[3] = {0, 0, 0}, w3[3] = {0, 0, 0};
  int64_t w4[3] = {0, 0, 0}, w5[3] = {0, 0, 0}, w6[3] = {0, 0, 0};
  int64_t w7[3] = {0, 0, 0}, w8[3] = {0, 0, 0}, w9[3] = {0, 0, 0};
  int64_t v4[3] = {0, 0, 0}, v5[3] = {0, 0, 0}, acc6[3] = {0, 0, 0};
  int64_t b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0, b7 = 0, b8 = 0, b9 = 0;
  int64_t seed = (int64_t)(argc & 7);
  for (size_t i = 0; i < n; ++i) {
    for (size_t d = 0; d < dim; ++d)
      xs[i * dim + d] = (int64_t)(((i + d + (size_t)seed) & 7u) - 3) * 256;
    ys[i] = xs[i * dim] + xs[i * dim + 1u] / 2 - xs[i * dim + 2u] / 4 + 128;
  }
  for (size_t it = 0; it < 4u; ++it) {
    gd_batch_step(xs, ys, n, dim, w1, &b1, 128);
    gd_sgd_step(xs + it * dim, ys[it], dim, w2, &b2, 128);
    gd_minibatch_step(xs, ys, (it * 4u) & 12u, 4u, dim, w3, &b3, 128);
    gd_momentum_step(xs, ys, n, dim, w4, v4, &b4, 128, 768);
    gd_nesterov_step(xs, ys, n, dim, w5, v5, &b5, 128, 768);
    gd_adagrad_step(xs + it * dim, ys[it], dim, w6, acc6, &b6, 256);
    gd_l2_ridge_step(xs, ys, n, dim, w7, &b7, 128, 64);
    gd_l1_lasso_step(xs, ys, n, dim, w8, &b8, 128, 64);
    gd_clip_step(xs + it * dim, ys[it], dim, w9, &b9, 128, 512);
  }
  int64_t total = gd_mse_loss(xs, ys, n, dim, w1, b1);
  total += b1 + b2 + b3 + b4 + b5 + b6 + b7 + b8 + b9;
  for (size_t d = 0; d < dim; ++d)
    total += w1[d] + w2[d] + w3[d] + w4[d] + w5[d] + w6[d] + w7[d] + w8[d] + w9[d];
  uint64_t mix = (uint64_t)total ^ (uint64_t)(argv[0][0] == 0);
  return (int)(mix & 0x7fu);
}
