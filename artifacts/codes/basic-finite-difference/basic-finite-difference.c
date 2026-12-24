#include <stddef.h>
#include <stdint.h>

#define FD_SCALE 1024

// Contrasts forward, backward, central, 5-point, Richardson, and 1D/2D stencils.
int64_t fd_eval_poly(const int64_t *coeffs, size_t count, int64_t x) {
  int64_t acc = 0;
  for (size_t i = count; i > 0u; --i)
    acc = (acc * x) / FD_SCALE + coeffs[i - 1u];
  return acc;
}

int64_t fd_forward_1st(const int64_t *coeffs, size_t count, int64_t x,
                       int64_t h) {
  if (h == 0)
    return 0;
  int64_t f0 = fd_eval_poly(coeffs, count, x);
  int64_t f1 = fd_eval_poly(coeffs, count, x + h);
  return ((f1 - f0) * FD_SCALE) / h;
}

int64_t fd_backward_1st(const int64_t *coeffs, size_t count, int64_t x,
                        int64_t h) {
  if (h == 0)
    return 0;
  int64_t f0 = fd_eval_poly(coeffs, count, x);
  int64_t fm1 = fd_eval_poly(coeffs, count, x - h);
  return ((f0 - fm1) * FD_SCALE) / h;
}

int64_t fd_central_1st(const int64_t *coeffs, size_t count, int64_t x,
                       int64_t h) {
  if (h == 0)
    return 0;
  int64_t fp = fd_eval_poly(coeffs, count, x + h);
  int64_t fm = fd_eval_poly(coeffs, count, x - h);
  return ((fp - fm) * FD_SCALE) / (2 * h);
}

int64_t fd_central_2nd(const int64_t *coeffs, size_t count, int64_t x,
                       int64_t h) {
  if (h == 0)
    return 0;
  int64_t fm = fd_eval_poly(coeffs, count, x - h);
  int64_t f0 = fd_eval_poly(coeffs, count, x);
  int64_t fp = fd_eval_poly(coeffs, count, x + h);
  int64_t h2 = (h * h) / FD_SCALE;
  if (h2 == 0)
    return 0;
  return ((fp - 2 * f0 + fm) * FD_SCALE) / h2;
}

int64_t fd_five_point_1st(const int64_t *coeffs, size_t count, int64_t x,
                          int64_t h) {
  if (h == 0)
    return 0;
  int64_t fm2 = fd_eval_poly(coeffs, count, x - 2 * h);
  int64_t fm1 = fd_eval_poly(coeffs, count, x - h);
  int64_t fp1 = fd_eval_poly(coeffs, count, x + h);
  int64_t fp2 = fd_eval_poly(coeffs, count, x + 2 * h);
  return ((-fp2 + 8 * fp1 - 8 * fm1 + fm2) * FD_SCALE) / (12 * h);
}

int64_t fd_five_point_2nd(const int64_t *coeffs, size_t count, int64_t x,
                          int64_t h) {
  if (h == 0)
    return 0;
  int64_t fm2 = fd_eval_poly(coeffs, count, x - 2 * h);
  int64_t fm1 = fd_eval_poly(coeffs, count, x - h);
  int64_t f0 = fd_eval_poly(coeffs, count, x);
  int64_t fp1 = fd_eval_poly(coeffs, count, x + h);
  int64_t fp2 = fd_eval_poly(coeffs, count, x + 2 * h);
  int64_t h2 = (h * h) / FD_SCALE;
  if (h2 == 0)
    return 0;
  return ((-fp2 + 16 * fp1 - 30 * f0 + 16 * fm1 - fm2) * FD_SCALE) / (12 * h2);
}

void fd_array_forward(const int64_t *ys, int64_t *out, size_t count,
                      int64_t h) {
  if (count < 2u || h == 0)
    return;
  for (size_t i = 0; i + 1u < count; ++i)
    out[i] = ((ys[i + 1u] - ys[i]) * FD_SCALE) / h;
  out[count - 1u] = out[count - 2u];
}

void fd_array_central(const int64_t *ys, int64_t *out, size_t count,
                      int64_t h) {
  if (count < 3u || h == 0)
    return;
  out[0] = ((ys[1] - ys[0]) * FD_SCALE) / h;
  for (size_t i = 1u; i + 1u < count; ++i)
    out[i] = ((ys[i + 1u] - ys[i - 1u]) * FD_SCALE) / (2 * h);
  out[count - 1u] = ((ys[count - 1u] - ys[count - 2u]) * FD_SCALE) / h;
}

int64_t fd_array_central_pointer(const int64_t *ys, size_t count, int64_t h) {
  if (count < 3u || h == 0)
    return 0;
  int64_t sum = 0;
  const int64_t *end = ys + count - 1u;
  for (const int64_t *p = ys + 1u; p != end; ++p)
    sum += ((*(p + 1) - *(p - 1)) * FD_SCALE) / (2 * h);
  return sum;
}

int64_t fd_laplacian_1d(const int64_t *ys, int64_t *out, size_t count) {
  if (count < 3u)
    return 0;
  int64_t sum = 0;
  out[0] = 0;
  for (size_t i = 1u; i + 1u < count; ++i) {
    int64_t lap = ys[i - 1u] - 2 * ys[i] + ys[i + 1u];
    out[i] = lap;
    sum += lap;
  }
  out[count - 1u] = 0;
  return sum;
}

int64_t fd_laplacian_2d(const int64_t *grid, size_t rows, size_t cols,
                        int64_t *out) {
  int64_t sum = 0;
  for (size_t r = 0; r < rows; ++r) {
    for (size_t c = 0; c < cols; ++c) {
      size_t idx = r * cols + c;
      if (r == 0u || c == 0u || r + 1u == rows || c + 1u == cols) {
        out[idx] = 0;
        continue;
      }
      int64_t lap = grid[idx - cols] + grid[idx + cols] + grid[idx - 1u] +
                    grid[idx + 1u] - 4 * grid[idx];
      out[idx] = lap;
      sum += lap;
    }
  }
  return sum;
}

int64_t fd_richardson_1st(const int64_t *coeffs, size_t count, int64_t x,
                          int64_t h) {
  int64_t d1 = fd_central_1st(coeffs, count, x, h);
  int64_t d2 = fd_central_1st(coeffs, count, x, 2 * h);
  return (4 * d1 - d2) / 3;
}

int main(int argc, char **argv) {
  int64_t base = (int64_t)(argc & 15);
  int64_t coeffs[4] = {512, 1024 + base * 16, -256, 384};
  int64_t x = 1024 + base * 32;
  int64_t h = 128;
  int64_t ys[32];
  int64_t df[32];
  int64_t dc[32];
  int64_t lap1[32];
  for (size_t i = 0; i < 32u; ++i)
    ys[i] = fd_eval_poly(coeffs, 4u, (int64_t)i * 64);
  int64_t grid[64];
  int64_t lap2[64];
  for (size_t r = 0; r < 8u; ++r) {
    for (size_t c = 0; c < 8u; ++c)
      grid[r * 8u + c] = (int64_t)((r + 1u) * (r + 1u) + (c + 1u) * (c + 1u)) *
                         (16 + base);
  }
  fd_array_forward(ys, df, 32u, 64);
  fd_array_central(ys, dc, 32u, 64);
  int64_t acc = df[10] + dc[10];
  acc += fd_forward_1st(coeffs, 4u, x, h);
  acc += fd_backward_1st(coeffs, 4u, x, h);
  acc += fd_central_1st(coeffs, 4u, x, h);
  acc += fd_central_2nd(coeffs, 4u, x, h);
  acc += fd_five_point_1st(coeffs, 4u, x, h);
  acc += fd_five_point_2nd(coeffs, 4u, x, h);
  acc += fd_array_central_pointer(ys, 32u, 64);
  acc += fd_laplacian_1d(ys, lap1, 32u);
  acc += fd_laplacian_2d(grid, 8u, 8u, lap2);
  acc += fd_richardson_1st(coeffs, 4u, x, h);
  uint64_t mix = (uint64_t)acc ^ (uint64_t)(argv[0][0] == 0);
  return (int)(mix & 0x7fu);
}
