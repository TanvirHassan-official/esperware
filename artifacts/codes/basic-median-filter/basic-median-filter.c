#include <stddef.h>
#include <stdint.h>

// Variants contrast window sorting strategies, sorting networks, border handling, and stencils.
static void cas_u8(uint8_t *a, uint8_t *b) {
  uint8_t lo = *a < *b ? *a : *b;
  uint8_t hi = *a < *b ? *b : *a;
  *a = lo;
  *b = hi;
}

uint8_t median9_insertion(const uint8_t in[9]) {
  uint8_t w[9];
  for (size_t i = 0; i < 9u; ++i)
    w[i] = in[i];
  for (size_t i = 1u; i < 9u; ++i) {
    uint8_t key = w[i];
    size_t j = i;
    while (j > 0u && w[j - 1u] > key) {
      w[j] = w[j - 1u];
      j -= 1u;
    }
    w[j] = key;
  }
  return w[4];
}

uint8_t median9_sort_network(const uint8_t in[9]) {
  uint8_t w[9];
  for (size_t i = 0; i < 9u; ++i)
    w[i] = in[i];
  cas_u8(&w[1], &w[2]); cas_u8(&w[4], &w[5]); cas_u8(&w[7], &w[8]);
  cas_u8(&w[0], &w[1]); cas_u8(&w[3], &w[4]); cas_u8(&w[6], &w[7]);
  cas_u8(&w[1], &w[2]); cas_u8(&w[4], &w[5]); cas_u8(&w[7], &w[8]);
  cas_u8(&w[0], &w[3]); cas_u8(&w[5], &w[8]); cas_u8(&w[4], &w[7]);
  cas_u8(&w[3], &w[6]); cas_u8(&w[1], &w[4]); cas_u8(&w[2], &w[5]);
  cas_u8(&w[4], &w[7]); cas_u8(&w[4], &w[2]); cas_u8(&w[6], &w[4]);
  cas_u8(&w[4], &w[2]);
  return w[4];
}

uint8_t median9_partial_select(const uint8_t in[9]) {
  uint8_t w[9];
  for (size_t i = 0; i < 9u; ++i)
    w[i] = in[i];
  for (size_t i = 0; i < 5u; ++i) {
    size_t min_idx = i;
    for (size_t j = i + 1u; j < 9u; ++j) {
      if (w[j] < w[min_idx])
        min_idx = j;
    }
    uint8_t t = w[i];
    w[i] = w[min_idx];
    w[min_idx] = t;
  }
  return w[4];
}

uint8_t median9_quickselect(const uint8_t in[9]) {
  uint8_t w[9];
  for (size_t i = 0; i < 9u; ++i)
    w[i] = in[i];
  size_t lo = 0u;
  size_t hi = 8u;
  while (lo < hi) {
    uint8_t pivot = w[hi];
    size_t store = lo;
    for (size_t i = lo; i < hi; ++i) {
      if (w[i] < pivot) {
        uint8_t t = w[store];
        w[store] = w[i];
        w[i] = t;
        store += 1u;
      }
    }
    uint8_t t = w[store];
    w[store] = w[hi];
    w[hi] = t;
    if (store == 4u)
      break;
    if (store < 4u)
      lo = store + 1u;
    else
      hi = store - 1u;
  }
  return w[4];
}

uint8_t median9_histogram(const uint8_t in[9]) {
  uint8_t hist[256];
  for (size_t i = 0; i < 256u; ++i)
    hist[i] = 0u;
  for (size_t i = 0; i < 9u; ++i)
    hist[in[i]] += 1u;
  uint32_t acc = 0u;
  for (size_t b = 0; b < 256u; ++b) {
    acc += hist[b];
    if (acc >= 5u)
      return (uint8_t)b;
  }
  return 0u;
}

static uint8_t median3(uint8_t a, uint8_t b, uint8_t c) {
  cas_u8(&a, &b);
  cas_u8(&b, &c);
  cas_u8(&a, &b);
  return b;
}

uint8_t median5_cross(uint8_t c, uint8_t n, uint8_t s, uint8_t w, uint8_t e) {
  cas_u8(&n, &s);
  cas_u8(&w, &e);
  cas_u8(&n, &w);
  cas_u8(&s, &e);
  return median3(c, s, w);
}

uint32_t median3x3_separable(const uint8_t *src, uint8_t *dst, size_t w,
                             size_t h, uint8_t *scratch) {
  for (size_t y = 0; y < h; ++y) {
    for (size_t x = 0; x < w; ++x) {
      size_t xl = x > 0u ? x - 1u : 0u;
      size_t xr = x + 1u < w ? x + 1u : w - 1u;
      scratch[y * w + x] =
          median3(src[y * w + xl], src[y * w + x], src[y * w + xr]);
    }
  }
  uint32_t acc = 0u;
  for (size_t y = 0; y < h; ++y) {
    size_t yu = y > 0u ? y - 1u : 0u;
    size_t yd = y + 1u < h ? y + 1u : h - 1u;
    for (size_t x = 0; x < w; ++x) {
      uint8_t m =
          median3(scratch[yu * w + x], scratch[y * w + x], scratch[yd * w + x]);
      dst[y * w + x] = m;
      acc += m;
    }
  }
  return acc;
}

uint32_t median3x3_clamp_border(const uint8_t *src, uint8_t *dst, size_t w,
                                size_t h) {
  uint32_t acc = 0u;
  uint8_t win[9];
  for (size_t y = 0; y < h; ++y) {
    size_t y0 = y > 0u ? y - 1u : 0u;
    size_t y2 = y + 1u < h ? y + 1u : h - 1u;
    for (size_t x = 0; x < w; ++x) {
      size_t x0 = x > 0u ? x - 1u : 0u;
      size_t x2 = x + 1u < w ? x + 1u : w - 1u;
      win[0] = src[y0 * w + x0]; win[1] = src[y0 * w + x]; win[2] = src[y0 * w + x2];
      win[3] = src[y * w + x0];  win[4] = src[y * w + x];  win[5] = src[y * w + x2];
      win[6] = src[y2 * w + x0]; win[7] = src[y2 * w + x]; win[8] = src[y2 * w + x2];
      uint8_t m = median9_sort_network(win);
      dst[y * w + x] = m;
      acc += m;
    }
  }
  return acc;
}

uint32_t median3x3_interior_only(const uint8_t *src, uint8_t *dst, size_t w,
                                 size_t h) {
  for (size_t i = 0; i < w * h; ++i)
    dst[i] = src[i];
  uint32_t acc = 0u;
  uint8_t win[9];
  for (size_t y = 1u; y + 1u < h; ++y) {
    for (size_t x = 1u; x + 1u < w; ++x) {
      win[0] = src[(y - 1u) * w + x - 1u];
      win[1] = src[(y - 1u) * w + x];
      win[2] = src[(y - 1u) * w + x + 1u];
      win[3] = src[y * w + x - 1u];
      win[4] = src[y * w + x];
      win[5] = src[y * w + x + 1u];
      win[6] = src[(y + 1u) * w + x - 1u];
      win[7] = src[(y + 1u) * w + x];
      win[8] = src[(y + 1u) * w + x + 1u];
      uint8_t m = median9_insertion(win);
      dst[y * w + x] = m;
      acc += m;
    }
  }
  return acc;
}

uint32_t median3x3_row_ptrs(const uint8_t *src, uint8_t *dst, size_t w,
                            size_t h) {
  uint32_t acc = 0u;
  uint8_t win[9];
  for (size_t y = 1u; y + 1u < h; ++y) {
    const uint8_t *r0 = src + (y - 1u) * w;
    const uint8_t *r1 = r0 + w;
    const uint8_t *r2 = r1 + w;
    uint8_t *out = dst + y * w;
    for (size_t x = 1u; x + 1u < w; ++x) {
      win[0] = r0[x - 1u]; win[1] = r0[x]; win[2] = r0[x + 1u];
      win[3] = r1[x - 1u]; win[4] = r1[x]; win[5] = r1[x + 1u];
      win[6] = r2[x - 1u]; win[7] = r2[x]; win[8] = r2[x + 1u];
      uint8_t m = median9_sort_network(win);
      out[x] = m;
      acc += m;
    }
  }
  return acc;
}

uint32_t median1d_window5(const uint8_t *src, uint8_t *dst, size_t count) {
  uint32_t acc = 0u;
  for (size_t i = 0; i < count; ++i) {
    size_t i0 = i >= 2u ? i - 2u : 0u;
    size_t i1 = i >= 1u ? i - 1u : 0u;
    size_t i3 = i + 1u < count ? i + 1u : count - 1u;
    size_t i4 = i + 2u < count ? i + 2u : count - 1u;
    uint8_t m = median5_cross(src[i0], src[i1], src[i], src[i3], src[i4]);
    dst[i] = m;
    acc += m;
  }
  return acc;
}

uint32_t median3x3_sad_checksum(const uint8_t *src, const uint8_t *filtered,
                                size_t count) {
  uint32_t sad = 0u;
  for (size_t i = 0; i < count; ++i) {
    uint32_t a = src[i];
    uint32_t b = filtered[i];
    sad += a > b ? a - b : b - a;
  }
  return sad;
}

int main(int argc, char **argv) {
  enum { W = 12, H = 12, N = W * H };
  uint8_t src[N];
  uint8_t dst[N];
  uint8_t scratch[N];
  uint32_t seed = (uint32_t)(argc + (unsigned char)argv[0][0]);
  for (size_t i = 0; i < N; ++i) {
    uint8_t base = (uint8_t)((i * 17u + seed * 11u) & 127u);
    src[i] = (i % 19u == 0u) ? 255u : base;
  }
  uint8_t win[9];
  for (size_t i = 0; i < 9u; ++i)
    win[i] = src[15u + i];
  uint32_t sum = 0u;
  sum += median9_insertion(win);
  sum += median9_sort_network(win);
  sum += median9_partial_select(win);
  sum += median9_quickselect(win);
  sum += median9_histogram(win);
  sum += median5_cross(win[4], win[1], win[7], win[3], win[5]);
  sum += median3x3_separable(src, dst, W, H, scratch);
  sum += median3x3_clamp_border(src, dst, W, H);
  sum += median3x3_interior_only(src, dst, W, H);
  sum += median3x3_row_ptrs(src, dst, W, H);
  sum += median1d_window5(src, dst, N);
  sum += median3x3_sad_checksum(src, dst, N);
  return (int)(sum & 0x7fu) + (argv[0][0] == 0);
}
