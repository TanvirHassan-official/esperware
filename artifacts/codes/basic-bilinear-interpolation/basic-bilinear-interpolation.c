#include <stddef.h>
#include <stdint.h>

typedef struct {
  uint8_t r;
  uint8_t g;
  uint8_t b;
} PixelRgb;

typedef struct {
  int32_t dx;
  int32_t dy;
} BilinearGrad;

// Q8 fractional coordinates in [0, 256]; contrasts separable, weighted, and boundary forms.
int32_t bilinear_eval_separable(int32_t q00, int32_t q10, int32_t q01,
                                int32_t q11, int32_t fx, int32_t fy) {
  int32_t top = q00 + ((q10 - q00) * fx) / 256;
  int32_t bot = q01 + ((q11 - q01) * fx) / 256;
  return top + ((bot - top) * fy) / 256;
}

int32_t bilinear_eval_weighted_sum(int32_t q00, int32_t q10, int32_t q01,
                                   int32_t q11, int32_t fx, int32_t fy) {
  int32_t ix = 256 - fx;
  int32_t iy = 256 - fy;
  int64_t w00 = (int64_t)ix * iy;
  int64_t w10 = (int64_t)fx * iy;
  int64_t w01 = (int64_t)ix * fy;
  int64_t w11 = (int64_t)fx * fy;
  return (int32_t)((q00 * w00 + q10 * w10 + q01 * w01 + q11 * w11) / 65536ll);
}

int32_t bilinear_eval_horner(int32_t q00, int32_t q10, int32_t q01, int32_t q11,
                             int32_t fx, int32_t fy) {
  int32_t a = q10 - q00;
  int32_t b = q01 - q00;
  int32_t c = q00 - q10 - q01 + q11;
  int64_t term = ((int64_t)a * fx + (int64_t)b * fy) * 256ll +
                 (int64_t)c * fx * fy;
  return q00 + (int32_t)(term / 65536ll);
}

size_t bilinear_clamp_idx(int32_t i, size_t limit) {
  if (i <= 0)
    return 0u;
  if ((size_t)i >= limit)
    return limit - 1u;
  return (size_t)i;
}

size_t bilinear_mirror_idx(int32_t i, size_t limit) {
  int32_t n = (int32_t)limit;
  int32_t period = 2 * n;
  int32_t m = i % period;
  if (m < 0)
    m += period;
  return (size_t)(m < n ? m : (period - 1 - m));
}

int32_t bilinear_sample_clamp(const int32_t *grid, size_t w, size_t h,
                              int32_t x_q8, int32_t y_q8) {
  int32_t xi = x_q8 / 256;
  int32_t yi = y_q8 / 256;
  int32_t fx = x_q8 - xi * 256;
  int32_t fy = y_q8 - yi * 256;
  size_t x0 = bilinear_clamp_idx(xi, w);
  size_t x1 = bilinear_clamp_idx(xi + 1, w);
  size_t y0 = bilinear_clamp_idx(yi, h);
  size_t y1 = bilinear_clamp_idx(yi + 1, h);
  return bilinear_eval_separable(grid[y0 * w + x0], grid[y0 * w + x1],
                                 grid[y1 * w + x0], grid[y1 * w + x1], fx, fy);
}

int32_t bilinear_sample_wrap_pow2(const int32_t *grid, size_t w_pow2,
                                  size_t h_pow2, uint32_t x_q8, uint32_t y_q8) {
  uint32_t wmask = (uint32_t)(w_pow2 - 1u);
  uint32_t hmask = (uint32_t)(h_pow2 - 1u);
  uint32_t xi = x_q8 >> 8u;
  uint32_t yi = y_q8 >> 8u;
  int32_t fx = (int32_t)(x_q8 & 255u);
  int32_t fy = (int32_t)(y_q8 & 255u);
  size_t x0 = (size_t)(xi & wmask);
  size_t x1 = (size_t)((xi + 1u) & wmask);
  size_t y0 = (size_t)(yi & hmask);
  size_t y1 = (size_t)((yi + 1u) & hmask);
  return bilinear_eval_weighted_sum(grid[y0 * w_pow2 + x0],
                                    grid[y0 * w_pow2 + x1],
                                    grid[y1 * w_pow2 + x0],
                                    grid[y1 * w_pow2 + x1], fx, fy);
}

int32_t bilinear_sample_mirror(const int32_t *grid, size_t w, size_t h,
                               int32_t x_q8, int32_t y_q8) {
  int32_t xi = x_q8 / 256;
  int32_t yi = y_q8 / 256;
  int32_t fx = x_q8 - xi * 256;
  int32_t fy = y_q8 - yi * 256;
  size_t x0 = bilinear_mirror_idx(xi, w);
  size_t x1 = bilinear_mirror_idx(xi + 1, w);
  size_t y0 = bilinear_mirror_idx(yi, h);
  size_t y1 = bilinear_mirror_idx(yi + 1, h);
  return bilinear_eval_horner(grid[y0 * w + x0], grid[y0 * w + x1],
                              grid[y1 * w + x0], grid[y1 * w + x1], fx, fy);
}

uint8_t bilinear_sample_u8_fixed(const uint8_t *img, size_t w, size_t x,
                                 size_t y, uint32_t fx, uint32_t fy) {
  uint32_t ix = 256u - fx;
  uint32_t iy = 256u - fy;
  const uint8_t *r0 = img + y * w + x;
  const uint8_t *r1 = r0 + w;
  uint32_t top = (uint32_t)r0[0] * ix + (uint32_t)r0[1] * fx;
  uint32_t bot = (uint32_t)r1[0] * ix + (uint32_t)r1[1] * fx;
  return (uint8_t)((top * iy + bot * fy) >> 16u);
}

int32_t bilinear_sample_row_cached(const int32_t *grid, size_t w, size_t x,
                                   size_t y, int32_t fx, int32_t fy) {
  const int32_t *row0 = grid + y * w;
  const int32_t *row1 = row0 + w;
  int32_t v0 = row0[x] + ((row0[x + 1u] - row0[x]) * fx) / 256;
  int32_t v1 = row1[x] + ((row1[x + 1u] - row1[x]) * fx) / 256;
  return v0 + ((v1 - v0) * fy) / 256;
}

PixelRgb bilinear_sample_aos_rgb(const PixelRgb *img, size_t w, size_t x,
                                 size_t y, uint32_t fx, uint32_t fy) {
  const PixelRgb *p00 = &img[y * w + x];
  const PixelRgb *p10 = p00 + 1;
  const PixelRgb *p01 = p00 + w;
  const PixelRgb *p11 = p01 + 1;
  uint32_t ix = 256u - fx;
  uint32_t iy = 256u - fy;
  uint32_t w00 = ix * iy;
  uint32_t w10 = fx * iy;
  uint32_t w01 = ix * fy;
  uint32_t w11 = fx * fy;
  PixelRgb out;
  out.r = (uint8_t)((p00->r * w00 + p10->r * w10 + p01->r * w01 + p11->r * w11) >> 16u);
  out.g = (uint8_t)((p00->g * w00 + p10->g * w10 + p01->g * w01 + p11->g * w11) >> 16u);
  out.b = (uint8_t)((p00->b * w00 + p10->b * w10 + p01->b * w01 + p11->b * w11) >> 16u);
  return out;
}

PixelRgb bilinear_sample_soa_rgb(const uint8_t *r, const uint8_t *g,
                                 const uint8_t *b, size_t w, size_t x, size_t y,
                                 uint32_t fx, uint32_t fy) {
  PixelRgb out;
  out.r = bilinear_sample_u8_fixed(r, w, x, y, fx, fy);
  out.g = bilinear_sample_u8_fixed(g, w, x, y, fx, fy);
  out.b = bilinear_sample_u8_fixed(b, w, x, y, fx, fy);
  return out;
}

BilinearGrad bilinear_gradient_xy(int32_t q00, int32_t q10, int32_t q01,
                                  int32_t q11, int32_t fx, int32_t fy) {
  BilinearGrad grad;
  grad.dx = ((q10 - q00) * (256 - fy) + (q11 - q01) * fy) / 256;
  grad.dy = ((q01 - q00) * (256 - fx) + (q11 - q10) * fx) / 256;
  return grad;
}

int main(int argc, char **argv) {
  int32_t grid[64];
  uint8_t img_r[64];
  uint8_t img_g[64];
  uint8_t img_b[64];
  PixelRgb aos[64];
  int32_t seed = argc & 31;
  for (size_t i = 0; i < 64u; ++i) {
    grid[i] = (int32_t)((i * 7u + (size_t)seed) & 255u) * 4;
    img_r[i] = (uint8_t)((i * 5u + (size_t)seed) & 255u);
    img_g[i] = (uint8_t)((i * 11u + (size_t)seed) & 255u);
    img_b[i] = (uint8_t)((i * 13u + (size_t)seed) & 255u);
    aos[i] = (PixelRgb){img_r[i], img_g[i], img_b[i]};
  }
  int32_t fx = 64 + (seed * 3);
  int32_t fy = 96 + (seed * 2);
  int32_t acc = 0;
  acc += bilinear_eval_separable(grid[9], grid[10], grid[17], grid[18], fx, fy);
  acc += bilinear_eval_weighted_sum(grid[9], grid[10], grid[17], grid[18], fx, fy);
  acc += bilinear_eval_horner(grid[9], grid[10], grid[17], grid[18], fx, fy);
  acc += bilinear_sample_clamp(grid, 8u, 8u, 3 * 256 + fx, 2 * 256 + fy);
  acc += bilinear_sample_wrap_pow2(grid, 8u, 8u, (uint32_t)(7 * 256 + fx),
                                   (uint32_t)(7 * 256 + fy));
  acc += bilinear_sample_mirror(grid, 8u, 8u, 7 * 256 + fx, 1 * 256 + fy);
  acc += (int32_t)bilinear_sample_u8_fixed(img_r, 8u, 2u, 3u, (uint32_t)fx,
                                           (uint32_t)fy);
  acc += bilinear_sample_row_cached(grid, 8u, 2u, 3u, fx, fy);
  PixelRgb p_aos = bilinear_sample_aos_rgb(aos, 8u, 2u, 3u, (uint32_t)fx,
                                           (uint32_t)fy);
  PixelRgb p_soa = bilinear_sample_soa_rgb(img_r, img_g, img_b, 8u, 2u, 3u,
                                           (uint32_t)fx, (uint32_t)fy);
  BilinearGrad g = bilinear_gradient_xy(grid[9], grid[10], grid[17], grid[18],
                                        fx, fy);
  acc += (int32_t)(p_aos.r + p_aos.g + p_aos.b);
  acc += (int32_t)(p_soa.r + p_soa.g + p_soa.b);
  acc += g.dx + g.dy;
  uint32_t mix = (uint32_t)acc ^ (uint32_t)(argv[0][0] == 0);
  return (int)(mix & 0x7fu);
}
