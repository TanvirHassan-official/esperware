#include <stddef.h>
#include <stdint.h>

// Variants contrast histogram privatization, unrolling, clipping, tiling, and LUT remapping.
void he_hist_direct(const uint8_t *src, size_t count, uint32_t hist[256]) {
  for (size_t i = 0; i < 256u; ++i)
    hist[i] = 0u;
  for (size_t i = 0; i < count; ++i)
    hist[src[i]] += 1u;
}

void he_hist_unroll4(const uint8_t *src, size_t count, uint32_t hist[256]) {
  for (size_t i = 0; i < 256u; ++i)
    hist[i] = 0u;
  size_t i = 0;
  for (; i + 4u <= count; i += 4u) {
    hist[src[i]] += 1u;
    hist[src[i + 1u]] += 1u;
    hist[src[i + 2u]] += 1u;
    hist[src[i + 3u]] += 1u;
  }
  for (; i < count; ++i)
    hist[src[i]] += 1u;
}

void he_hist_privatized4(const uint8_t *src, size_t count, uint32_t hist[256]) {
  uint32_t h0[256];
  uint32_t h1[256];
  uint32_t h2[256];
  uint32_t h3[256];
  for (size_t i = 0; i < 256u; ++i) {
    h0[i] = 0u; h1[i] = 0u; h2[i] = 0u; h3[i] = 0u;
  }
  size_t i = 0;
  for (; i + 4u <= count; i += 4u) {
    h0[src[i]] += 1u;
    h1[src[i + 1u]] += 1u;
    h2[src[i + 2u]] += 1u;
    h3[src[i + 3u]] += 1u;
  }
  for (; i < count; ++i)
    h0[src[i]] += 1u;
  for (size_t b = 0; b < 256u; ++b)
    hist[b] = h0[b] + h1[b] + h2[b] + h3[b];
}

void he_hist_pointer_walk(const uint8_t *src, size_t count,
                          uint32_t hist[256]) {
  for (size_t i = 0; i < 256u; ++i)
    hist[i] = 0u;
  const uint8_t *end = src + count;
  for (const uint8_t *p = src; p != end; ++p)
    hist[*p] += 1u;
}

void he_cdf_inclusive(const uint32_t hist[256], uint32_t cdf[256]) {
  uint32_t running = 0u;
  for (size_t i = 0; i < 256u; ++i) {
    running += hist[i];
    cdf[i] = running;
  }
}

uint32_t he_cdf_min_nonzero(const uint32_t cdf[256]) {
  uint32_t found = 0u;
  uint32_t min_val = 0u;
  for (size_t i = 0; i < 256u; ++i) {
    uint32_t hit = (found == 0u && cdf[i] != 0u) ? 1u : 0u;
    min_val = hit != 0u ? cdf[i] : min_val;
    found |= hit;
  }
  return min_val;
}

void he_build_lut_global(const uint32_t cdf[256], size_t total,
                         uint8_t lut[256]) {
  uint32_t cdf_min = he_cdf_min_nonzero(cdf);
  if (total <= cdf_min) {
    for (size_t i = 0; i < 256u; ++i)
      lut[i] = (uint8_t)i;
    return;
  }
  uint64_t denom = (uint64_t)(total - cdf_min);
  for (size_t i = 0; i < 256u; ++i) {
    uint64_t num = cdf[i] > cdf_min ? (uint64_t)(cdf[i] - cdf_min) : 0u;
    uint64_t mapped = (num * 255u + denom / 2u) / denom;
    lut[i] = mapped > 255u ? 255u : (uint8_t)mapped;
  }
}

void he_build_lut_clipped(const uint32_t hist[256], size_t total,
                          uint32_t clip_limit, uint8_t lut[256]) {
  uint32_t clipped[256];
  uint32_t excess = 0u;
  for (size_t i = 0; i < 256u; ++i) {
    if (hist[i] > clip_limit) {
      excess += hist[i] - clip_limit;
      clipped[i] = clip_limit;
    } else {
      clipped[i] = hist[i];
    }
  }
  uint32_t share = excess / 256u;
  uint32_t rem = excess % 256u;
  for (size_t i = 0; i < 256u; ++i)
    clipped[i] += share + (i < rem ? 1u : 0u);
  uint32_t cdf[256];
  he_cdf_inclusive(clipped, cdf);
  he_build_lut_global(cdf, total, lut);
}

uint32_t he_apply_lut_index(const uint8_t *src, uint8_t *dst, size_t count,
                            const uint8_t lut[256]) {
  uint32_t acc = 0u;
  for (size_t i = 0; i < count; ++i) {
    uint8_t v = lut[src[i]];
    dst[i] = v;
    acc += v;
  }
  return acc;
}

uint32_t he_apply_lut_unroll4(const uint8_t *src, uint8_t *dst, size_t count,
                              const uint8_t lut[256]) {
  uint32_t acc = 0u;
  size_t i = 0;
  for (; i + 4u <= count; i += 4u) {
    uint8_t v0 = lut[src[i]];
    uint8_t v1 = lut[src[i + 1u]];
    uint8_t v2 = lut[src[i + 2u]];
    uint8_t v3 = lut[src[i + 3u]];
    dst[i] = v0;
    dst[i + 1u] = v1;
    dst[i + 2u] = v2;
    dst[i + 3u] = v3;
    acc += (uint32_t)v0 + v1 + v2 + v3;
  }
  for (; i < count; ++i) {
    uint8_t v = lut[src[i]];
    dst[i] = v;
    acc += v;
  }
  return acc;
}

uint32_t he_equalize_tiled(const uint8_t *src, uint8_t *dst, size_t w, size_t h,
                           size_t tile_w, size_t tile_h) {
  uint32_t hist[256];
  uint32_t cdf[256];
  uint8_t lut[256];
  uint32_t acc = 0u;
  for (size_t ty = 0; ty < h; ty += tile_h) {
    size_t y_end = ty + tile_h < h ? ty + tile_h : h;
    for (size_t tx = 0; tx < w; tx += tile_w) {
      size_t x_end = tx + tile_w < w ? tx + tile_w : w;
      for (size_t b = 0; b < 256u; ++b)
        hist[b] = 0u;
      size_t area = 0;
      for (size_t y = ty; y < y_end; ++y) {
        for (size_t x = tx; x < x_end; ++x) {
          hist[src[y * w + x]] += 1u;
          area += 1u;
        }
      }
      he_cdf_inclusive(hist, cdf);
      he_build_lut_global(cdf, area, lut);
      for (size_t y = ty; y < y_end; ++y) {
        for (size_t x = tx; x < x_end; ++x) {
          uint8_t v = lut[src[y * w + x]];
          dst[y * w + x] = v;
          acc += v;
        }
      }
    }
  }
  return acc;
}

uint32_t he_contrast_stretch(const uint8_t *src, uint8_t *dst, size_t count) {
  if (count == 0u)
    return 0u;
  uint8_t vmin = 255u;
  uint8_t vmax = 0u;
  for (size_t i = 0; i < count; ++i) {
    if (src[i] < vmin) vmin = src[i];
    if (src[i] > vmax) vmax = src[i];
  }
  uint32_t span = (uint32_t)(vmax - vmin);
  uint32_t acc = 0u;
  for (size_t i = 0; i < count; ++i) {
    uint8_t v = span == 0u ? src[i]
                           : (uint8_t)(((uint32_t)(src[i] - vmin) * 255u) / span);
    dst[i] = v;
    acc += v;
  }
  return acc;
}

int main(int argc, char **argv) {
  enum { W = 16, H = 16, N = W * H };
  uint8_t src[N];
  uint8_t dst[N];
  uint32_t hist[256];
  uint32_t cdf[256];
  uint8_t lut[256];
  uint32_t seed = (uint32_t)(argc + (unsigned char)argv[0][0]);
  for (size_t i = 0; i < N; ++i)
    src[i] = (uint8_t)(40u + ((i * 13u + seed * 7u) & 63u));
  uint32_t sum = 0u;
  he_hist_direct(src, N, hist);
  sum += hist[64];
  he_hist_unroll4(src, N, hist);
  sum += hist[72];
  he_hist_privatized4(src, N, hist);
  sum += hist[80];
  he_hist_pointer_walk(src, N, hist);
  he_cdf_inclusive(hist, cdf);
  sum += he_cdf_min_nonzero(cdf);
  he_build_lut_global(cdf, N, lut);
  sum += he_apply_lut_index(src, dst, N, lut);
  he_build_lut_clipped(hist, N, 6u, lut);
  sum += he_apply_lut_unroll4(src, dst, N, lut);
  sum += he_equalize_tiled(src, dst, W, H, 8u, 8u);
  sum += he_contrast_stretch(src, dst, N);
  return (int)(sum & 0x7fu) + (argv[0][0] == 0);
}
