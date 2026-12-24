#include <stddef.h>
#include <stdint.h>

// Contrasts loop, magic-bits, and lookup-table Morton encoding plus dilated arithmetic and range ops.
uint32_t morton2d_encode_loop(uint16_t x, uint16_t y) {
  uint32_t code = 0u;
  for (uint32_t i = 0u; i < 16u; ++i) {
    code |= (((uint32_t)x >> i) & 1u) << (2u * i);
    code |= (((uint32_t)y >> i) & 1u) << (2u * i + 1u);
  }
  return code;
}

uint32_t morton2d_encode_magic_bits(uint16_t x, uint16_t y) {
  uint32_t xx = x;
  uint32_t yy = y;
  xx = (xx | (xx << 8u)) & 0x00ff00ffu;
  xx = (xx | (xx << 4u)) & 0x0f0f0f0fu;
  xx = (xx | (xx << 2u)) & 0x33333333u;
  xx = (xx | (xx << 1u)) & 0x55555555u;
  yy = (yy | (yy << 8u)) & 0x00ff00ffu;
  yy = (yy | (yy << 4u)) & 0x0f0f0f0fu;
  yy = (yy | (yy << 2u)) & 0x33333333u;
  yy = (yy | (yy << 1u)) & 0x55555555u;
  return xx | (yy << 1u);
}

uint32_t morton2d_encode_nibble_lut(uint16_t x, uint16_t y) {
  static const uint16_t spread[16] = {
      0x00u, 0x01u, 0x04u, 0x05u, 0x10u, 0x11u, 0x14u, 0x15u,
      0x40u, 0x41u, 0x44u, 0x45u, 0x50u, 0x51u, 0x54u, 0x55u};
  uint32_t xx = (uint32_t)spread[x & 0xfu] |
                ((uint32_t)spread[(x >> 4u) & 0xfu] << 8u) |
                ((uint32_t)spread[(x >> 8u) & 0xfu] << 16u) |
                ((uint32_t)spread[(x >> 12u) & 0xfu] << 24u);
  uint32_t yy = (uint32_t)spread[y & 0xfu] |
                ((uint32_t)spread[(y >> 4u) & 0xfu] << 8u) |
                ((uint32_t)spread[(y >> 8u) & 0xfu] << 16u) |
                ((uint32_t)spread[(y >> 12u) & 0xfu] << 24u);
  return xx | (yy << 1u);
}

uint32_t morton2d_encode_unrolled(uint16_t x, uint16_t y) {
  uint32_t code = 0u;
  for (uint32_t i = 0u; i < 16u; i += 4u) {
    code |= (((uint32_t)x >> i) & 1u) << (2u * i);
    code |= (((uint32_t)y >> i) & 1u) << (2u * i + 1u);
    code |= (((uint32_t)x >> (i + 1u)) & 1u) << (2u * (i + 1u));
    code |= (((uint32_t)y >> (i + 1u)) & 1u) << (2u * (i + 1u) + 1u);
    code |= (((uint32_t)x >> (i + 2u)) & 1u) << (2u * (i + 2u));
    code |= (((uint32_t)y >> (i + 2u)) & 1u) << (2u * (i + 2u) + 1u);
    code |= (((uint32_t)x >> (i + 3u)) & 1u) << (2u * (i + 3u));
    code |= (((uint32_t)y >> (i + 3u)) & 1u) << (2u * (i + 3u) + 1u);
  }
  return code;
}

void morton2d_decode_loop(uint32_t code, uint16_t *out_x, uint16_t *out_y) {
  uint32_t x = 0u;
  uint32_t y = 0u;
  for (uint32_t i = 0u; i < 16u; ++i) {
    x |= ((code >> (2u * i)) & 1u) << i;
    y |= ((code >> (2u * i + 1u)) & 1u) << i;
  }
  *out_x = (uint16_t)x;
  *out_y = (uint16_t)y;
}

void morton2d_decode_magic_bits(uint32_t code, uint16_t *out_x,
                                uint16_t *out_y) {
  uint32_t x = code & 0x55555555u;
  uint32_t y = (code >> 1u) & 0x55555555u;
  x = (x | (x >> 1u)) & 0x33333333u;
  x = (x | (x >> 2u)) & 0x0f0f0f0fu;
  x = (x | (x >> 4u)) & 0x00ff00ffu;
  x = (x | (x >> 8u)) & 0x0000ffffu;
  y = (y | (y >> 1u)) & 0x33333333u;
  y = (y | (y >> 2u)) & 0x0f0f0f0fu;
  y = (y | (y >> 4u)) & 0x00ff00ffu;
  y = (y | (y >> 8u)) & 0x0000ffffu;
  *out_x = (uint16_t)x;
  *out_y = (uint16_t)y;
}

uint32_t morton3d_encode_loop(uint16_t x, uint16_t y, uint16_t z) {
  uint32_t code = 0u;
  for (uint32_t i = 0u; i < 10u; ++i) {
    code |= (((uint32_t)x >> i) & 1u) << (3u * i);
    code |= (((uint32_t)y >> i) & 1u) << (3u * i + 1u);
    code |= (((uint32_t)z >> i) & 1u) << (3u * i + 2u);
  }
  return code;
}

uint32_t morton3d_encode_magic_bits(uint16_t x, uint16_t y, uint16_t z) {
  uint32_t coords[3] = {(uint32_t)x & 0x3ffu, (uint32_t)y & 0x3ffu,
                        (uint32_t)z & 0x3ffu};
  for (size_t i = 0u; i < 3u; ++i) {
    uint32_t v = coords[i];
    v = (v | (v << 16u)) & 0x030000ffu;
    v = (v | (v << 8u)) & 0x0300f00fu;
    v = (v | (v << 4u)) & 0x030c30c3u;
    v = (v | (v << 2u)) & 0x09249249u;
    coords[i] = v;
  }
  return coords[0] | (coords[1] << 1u) | (coords[2] << 2u);
}

void morton3d_decode_magic_bits(uint32_t code, uint16_t *out_x, uint16_t *out_y,
                                uint16_t *out_z) {
  uint32_t out[3];
  for (uint32_t i = 0u; i < 3u; ++i) {
    uint32_t v = (code >> i) & 0x09249249u;
    v = (v | (v >> 2u)) & 0x030c30c3u;
    v = (v | (v >> 4u)) & 0x0300f00fu;
    v = (v | (v >> 8u)) & 0x030000ffu;
    v = (v | (v >> 16u)) & 0x000003ffu;
    out[i] = v;
  }
  *out_x = (uint16_t)out[0];
  *out_y = (uint16_t)out[1];
  *out_z = (uint16_t)out[2];
}

uint32_t morton2d_add_dilated(uint32_t a, uint32_t b) {
  uint32_t mx = 0x55555555u;
  uint32_t my = 0xaaaaaaaau;
  uint32_t sx = ((a | my) + (b & mx)) & mx;
  uint32_t sy = ((a | mx) + (b & my)) & my;
  return sx | sy;
}

uint32_t morton2d_sub_dilated(uint32_t a, uint32_t b) {
  uint32_t mx = 0x55555555u;
  uint32_t my = 0xaaaaaaaau;
  uint32_t dx = ((a & mx) - (b & mx)) & mx;
  uint32_t dy = ((a & my) - (b & my)) & my;
  return dx | dy;
}

int morton2d_cmp_msb_first(uint16_t ax, uint16_t ay, uint16_t bx, uint16_t by) {
  uint32_t dx = (uint32_t)ax ^ (uint32_t)bx;
  uint32_t dy = (uint32_t)ay ^ (uint32_t)by;
  if (dx == 0u && dy == 0u)
    return 0;
  // In Z-order, y occupies the higher bit within each equal bit-plane.
  if (dy >= dx && (dy > dx || (dy & (dx >> 1u)) != 0u)) {
    uint32_t m = dy;
    m |= m >> 1u;
    m |= m >> 2u;
    m |= m >> 4u;
    m |= m >> 8u;
    m = m - (m >> 1u);
    if ((m & dx) == 0u)
      return ay < by ? -1 : 1;
  }
  if (dx >= dy) {
    uint32_t m = dx;
    m |= m >> 1u;
    m |= m >> 2u;
    m |= m >> 4u;
    m |= m >> 8u;
    m = m - (m >> 1u);
    if ((m & dy) == 0u)
      return ax < bx ? -1 : 1;
  }
  return ay < by ? -1 : 1;
}

uint32_t morton2d_common_prefix_depth(uint32_t a, uint32_t b) {
  uint32_t diff = a ^ b;
  if (diff == 0u)
    return 16u;
  uint32_t lz = 0u;
  while ((diff & 0x80000000u) == 0u) {
    diff <<= 1u;
    ++lz;
  }
  return lz >> 1u;
}

uint32_t morton2d_range_count(const uint32_t *codes, size_t count,
                              uint32_t min_code, uint32_t max_code) {
  uint32_t hits = 0u;
  for (size_t i = 0u; i < count; ++i) {
    if (codes[i] >= min_code && codes[i] <= max_code)
      ++hits;
  }
  return hits;
}

int main(int argc, char **argv) {
  enum { N = 48 };
  uint16_t xs[N];
  uint16_t ys[N];
  uint16_t zs[N];
  uint32_t codes[N];
  uint32_t seed =
      (uint32_t)argc * 0x85ebca6bu + (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0u; i < N; ++i) {
    seed = seed * 1664525u + 1013904223u;
    xs[i] = (uint16_t)(seed & 0xffffu);
    seed = seed * 1664525u + 1013904223u;
    ys[i] = (uint16_t)(seed & 0xffffu);
    seed = seed * 1664525u + 1013904223u;
    zs[i] = (uint16_t)(seed & 0x3ffu);
    codes[i] = morton2d_encode_magic_bits(xs[i], ys[i]);
  }

  uint32_t acc = 0u;
  uint16_t dx = 0u;
  uint16_t dy = 0u;
  uint16_t dz = 0u;
  for (size_t i = 0u; i < 8u; ++i) {
    acc ^= morton2d_encode_loop(xs[i], ys[i]);
    acc ^= morton2d_encode_nibble_lut(xs[i], ys[i]);
    acc ^= morton2d_encode_unrolled(xs[i], ys[i]);
    morton2d_decode_loop(codes[i], &dx, &dy);
    acc += (uint32_t)dx + (uint32_t)dy;
    morton2d_decode_magic_bits(codes[i + 8u], &dx, &dy);
    acc += (uint32_t)dx + (uint32_t)dy;
  }

  uint32_t c3_a = morton3d_encode_loop(xs[0], ys[0], zs[0]);
  uint32_t c3_b = morton3d_encode_magic_bits(xs[1], ys[1], zs[1]);
  morton3d_decode_magic_bits(c3_a ^ c3_b, &dx, &dy, &dz);
  acc += (uint32_t)dx + (uint32_t)dy + (uint32_t)dz;
  acc ^= morton2d_add_dilated(codes[0], codes[1]);
  acc ^= morton2d_sub_dilated(codes[2], codes[3]);
  acc += (uint32_t)(morton2d_cmp_msb_first(xs[4], ys[4], xs[5], ys[5]) + 1);
  acc += morton2d_common_prefix_depth(codes[6], codes[7]);
  acc += morton2d_range_count(codes, N, codes[8] & 0x0fffffffu,
                              codes[9] | 0xf0000000u);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
