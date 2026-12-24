#include <stddef.h>
#include <stdint.h>

typedef struct Seg2 {
  int32_t x0;
  int32_t y0;
  int32_t x1;
  int32_t y1;
} Seg2;

// Variants contrast case encoding, switch vs LUT, saddle disambiguation, and row caching.
static int32_t interp_edge(int32_t v0, int32_t v1, int32_t iso) {
  int32_t diff = v1 - v0;
  if (diff == 0)
    return 128;
  int32_t t = ((iso - v0) * 256) / diff;
  if (t < 0) t = 0;
  if (t > 256) t = 256;
  return t;
}

uint8_t ms_case_index_branch(int32_t tl, int32_t tr, int32_t br, int32_t bl,
                             int32_t iso) {
  uint8_t code = 0u;
  if (bl >= iso) code |= 1u;
  if (br >= iso) code |= 2u;
  if (tr >= iso) code |= 4u;
  if (tl >= iso) code |= 8u;
  return code;
}

uint8_t ms_case_index_branchless(int32_t tl, int32_t tr, int32_t br, int32_t bl,
                                 int32_t iso) {
  uint32_t c0 = bl >= iso ? 1u : 0u;
  uint32_t c1 = br >= iso ? 2u : 0u;
  uint32_t c2 = tr >= iso ? 4u : 0u;
  uint32_t c3 = tl >= iso ? 8u : 0u;
  return (uint8_t)(c0 | c1 | c2 | c3);
}

uint32_t ms_count_segments_switch(uint8_t code) {
  switch (code & 15u) {
  case 0:
  case 15:
    return 0u;
  case 5:
  case 10:
    return 2u;
  default:
    return 1u;
  }
}

uint32_t ms_count_segments_lut(uint8_t code) {
  static const uint8_t lut[16] = {
      0u, 1u, 1u, 1u, 1u, 2u, 1u, 1u,
      1u, 1u, 2u, 1u, 1u, 1u, 1u, 0u};
  return lut[code & 15u];
}

size_t ms_emit_midpoint_cell(uint8_t code, int32_t cx, int32_t cy, Seg2 *out) {
  int32_t x = cx * 256;
  int32_t y = cy * 256;
  int32_t mx = x + 128;
  int32_t my = y + 128;
  int32_t x1 = x + 256;
  int32_t y1 = y + 256;
  switch (code & 15u) {
  case 1: case 14: out[0] = (Seg2){x, my, mx, y1}; return 1u;
  case 2: case 13: out[0] = (Seg2){mx, y1, x1, my}; return 1u;
  case 3: case 12: out[0] = (Seg2){x, my, x1, my}; return 1u;
  case 4: case 11: out[0] = (Seg2){mx, y, x1, my}; return 1u;
  case 6: case 9:  out[0] = (Seg2){mx, y, mx, y1}; return 1u;
  case 7: case 8:  out[0] = (Seg2){x, my, mx, y}; return 1u;
  case 5:
    out[0] = (Seg2){x, my, mx, y};
    out[1] = (Seg2){mx, y1, x1, my};
    return 2u;
  case 10:
    out[0] = (Seg2){x, my, mx, y1};
    out[1] = (Seg2){mx, y, x1, my};
    return 2u;
  default:
    return 0u;
  }
}

size_t ms_emit_linear_cell(int32_t tl, int32_t tr, int32_t br, int32_t bl,
                           int32_t iso, int32_t cx, int32_t cy, Seg2 *out) {
  uint8_t code = ms_case_index_branchless(tl, tr, br, bl, iso);
  int32_t x = cx * 256;
  int32_t y = cy * 256;
  int32_t top_x = x + interp_edge(tl, tr, iso);
  int32_t bot_x = x + interp_edge(bl, br, iso);
  int32_t left_y = y + interp_edge(tl, bl, iso);
  int32_t right_y = y + interp_edge(tr, br, iso);
  int32_t x1 = x + 256;
  int32_t y1 = y + 256;
  switch (code) {
  case 1: case 14: out[0] = (Seg2){x, left_y, bot_x, y1}; return 1u;
  case 2: case 13: out[0] = (Seg2){bot_x, y1, x1, right_y}; return 1u;
  case 3: case 12: out[0] = (Seg2){x, left_y, x1, right_y}; return 1u;
  case 4: case 11: out[0] = (Seg2){top_x, y, x1, right_y}; return 1u;
  case 6: case 9:  out[0] = (Seg2){top_x, y, bot_x, y1}; return 1u;
  case 7: case 8:  out[0] = (Seg2){x, left_y, top_x, y}; return 1u;
  case 5:
    out[0] = (Seg2){x, left_y, top_x, y};
    out[1] = (Seg2){bot_x, y1, x1, right_y};
    return 2u;
  case 10:
    out[0] = (Seg2){x, left_y, bot_x, y1};
    out[1] = (Seg2){top_x, y, x1, right_y};
    return 2u;
  default:
    return 0u;
  }
}

size_t ms_saddle_center_resolve(int32_t tl, int32_t tr, int32_t br, int32_t bl,
                                int32_t iso, int32_t cx, int32_t cy,
                                Seg2 *out) {
  uint8_t code = ms_case_index_branchless(tl, tr, br, bl, iso);
  if (code != 5u && code != 10u)
    return ms_emit_linear_cell(tl, tr, br, bl, iso, cx, cy, out);
  int32_t x = cx * 256;
  int32_t y = cy * 256;
  int32_t top_x = x + interp_edge(tl, tr, iso);
  int32_t bot_x = x + interp_edge(bl, br, iso);
  int32_t left_y = y + interp_edge(tl, bl, iso);
  int32_t right_y = y + interp_edge(tr, br, iso);
  int32_t center_hi = (tl + tr + br + bl) >= 4 * iso;
  int32_t join_tl_br = (code == 5u) ? center_hi : !center_hi;
  if (join_tl_br) {
    out[0] = (Seg2){x, left_y, bot_x, y + 256};
    out[1] = (Seg2){top_x, y, x + 256, right_y};
  } else {
    out[0] = (Seg2){x, left_y, top_x, y};
    out[1] = (Seg2){bot_x, y + 256, x + 256, right_y};
  }
  return 2u;
}

uint32_t ms_row_major_sweep(const int32_t *field, size_t w, size_t h,
                            int32_t iso) {
  uint32_t total = 0;
  for (size_t y = 0; y + 1u < h; ++y) {
    for (size_t x = 0; x + 1u < w; ++x) {
      int32_t tl = field[y * w + x];
      int32_t tr = field[y * w + x + 1u];
      int32_t bl = field[(y + 1u) * w + x];
      int32_t br = field[(y + 1u) * w + x + 1u];
      uint8_t code = ms_case_index_branch(tl, tr, br, bl, iso);
      total += ms_count_segments_switch(code);
    }
  }
  return total;
}

uint32_t ms_row_cache_sweep(const int32_t *field, size_t w, size_t h,
                            int32_t iso) {
  uint32_t total = 0;
  for (size_t y = 0; y + 1u < h; ++y) {
    const int32_t *r0 = field + y * w;
    const int32_t *r1 = r0 + w;
    uint32_t tl = r0[0] >= iso ? 1u : 0u;
    uint32_t bl = r1[0] >= iso ? 1u : 0u;
    for (size_t x = 0; x + 1u < w; ++x) {
      uint32_t tr = r0[x + 1u] >= iso ? 1u : 0u;
      uint32_t br = r1[x + 1u] >= iso ? 1u : 0u;
      uint8_t code = (uint8_t)(bl | (br << 1) | (tr << 2) | (tl << 3));
      total += ms_count_segments_lut(code);
      tl = tr;
      bl = br;
    }
  }
  return total;
}

size_t ms_pack_cell_nibbles(const int32_t *field, size_t w, size_t h,
                            int32_t iso, uint8_t *packed, size_t packed_cap) {
  size_t cell = 0;
  for (size_t y = 0; y + 1u < h; ++y) {
    for (size_t x = 0; x + 1u < w; ++x) {
      size_t byte_idx = cell >> 1;
      if (byte_idx >= packed_cap)
        return cell;
      uint8_t code = ms_case_index_branchless(
          field[y * w + x], field[y * w + x + 1u],
          field[(y + 1u) * w + x + 1u], field[(y + 1u) * w + x], iso);
      if ((cell & 1u) == 0u)
        packed[byte_idx] = code;
      else
        packed[byte_idx] |= (uint8_t)(code << 4);
      cell += 1u;
    }
  }
  return cell;
}

uint32_t ms_edge_crossing_counts(const int32_t *field, size_t w, size_t h,
                                 int32_t iso) {
  uint32_t horiz = 0;
  uint32_t vert = 0;
  for (size_t y = 0; y < h; ++y) {
    const int32_t *row = field + y * w;
    for (size_t x = 0; x + 1u < w; ++x) {
      uint32_t a = row[x] >= iso ? 1u : 0u;
      uint32_t b = row[x + 1u] >= iso ? 1u : 0u;
      horiz += a ^ b;
    }
  }
  for (size_t y = 0; y + 1u < h; ++y) {
    const int32_t *r0 = field + y * w;
    const int32_t *r1 = r0 + w;
    for (size_t x = 0; x < w; ++x) {
      uint32_t a = r0[x] >= iso ? 1u : 0u;
      uint32_t b = r1[x] >= iso ? 1u : 0u;
      vert += a ^ b;
    }
  }
  return (horiz << 16) ^ vert;
}

uint32_t ms_contour_bbox_checksum(const int32_t *field, size_t w, size_t h,
                                  int32_t iso) {
  int32_t min_x = 0x7fffffff;
  int32_t max_x = -0x7fffffff;
  int32_t min_y = 0x7fffffff;
  int32_t max_y = -0x7fffffff;
  uint32_t count = 0;
  Seg2 segs[2];
  for (size_t y = 0; y + 1u < h; ++y) {
    for (size_t x = 0; x + 1u < w; ++x) {
      size_t n = ms_saddle_center_resolve(
          field[y * w + x], field[y * w + x + 1u],
          field[(y + 1u) * w + x + 1u], field[(y + 1u) * w + x], iso,
          (int32_t)x, (int32_t)y, segs);
      for (size_t i = 0; i < n; ++i) {
        if (segs[i].x0 < min_x) min_x = segs[i].x0;
        if (segs[i].x0 > max_x) max_x = segs[i].x0;
        if (segs[i].x1 < min_x) min_x = segs[i].x1;
        if (segs[i].x1 > max_x) max_x = segs[i].x1;
        if (segs[i].y0 < min_y) min_y = segs[i].y0;
        if (segs[i].y0 > max_y) max_y = segs[i].y0;
        if (segs[i].y1 < min_y) min_y = segs[i].y1;
        if (segs[i].y1 > max_y) max_y = segs[i].y1;
        count += 1u;
      }
    }
  }
  if (count == 0u)
    return 0u;
  return count + (uint32_t)((max_x - min_x) + (max_y - min_y));
}

int main(int argc, char **argv) {
  enum { W = 12, H = 12 };
  int32_t field[W * H];
  uint8_t packed[128];
  Seg2 segs[2];
  int32_t seed = (int32_t)((unsigned)argc + (unsigned char)argv[0][0]) & 7;
  for (size_t y = 0; y < H; ++y) {
    for (size_t x = 0; x < W; ++x) {
      int32_t dx = (int32_t)x - (5 + (seed & 1));
      int32_t dy = (int32_t)y - (5 + ((seed >> 1) & 1));
      field[y * W + x] = 64 - (dx * dx + dy * dy) * 3 + seed;
    }
  }
  int32_t iso = 24 + (seed & 3) * 4;
  uint32_t sum = 0;
  uint8_t c0 = ms_case_index_branch(field[0], field[1], field[W + 1], field[W], iso);
  uint8_t c1 = ms_case_index_branchless(field[2], field[3], field[W + 3], field[W + 2], iso);
  sum += ms_count_segments_switch(c0) + ms_count_segments_lut(c1);
  size_t nm = ms_emit_midpoint_cell(5u, 2, 3, segs);
  for (size_t i = 0; i < nm; ++i)
    sum += (uint32_t)(segs[i].x0 + segs[i].y1);
  size_t nl = ms_emit_linear_cell(10, 40, 12, 36, 24, 1, 1, segs);
  for (size_t i = 0; i < nl; ++i)
    sum += (uint32_t)(segs[i].x1 + segs[i].y0);
  size_t ns = ms_saddle_center_resolve(40, 10, 38, 12, 24, 2, 2, segs);
  for (size_t i = 0; i < ns; ++i)
    sum += (uint32_t)(segs[i].x0 ^ segs[i].y0);
  sum += ms_row_major_sweep(field, W, H, iso);
  sum += ms_row_cache_sweep(field, W, H, iso);
  size_t np = ms_pack_cell_nibbles(field, W, H, iso, packed, 128);
  for (size_t i = 0; i < (np + 1u) / 2u; ++i)
    sum += packed[i];
  sum += ms_edge_crossing_counts(field, W, H, iso);
  sum += ms_contour_bbox_checksum(field, W, H, iso);
  return (int)(sum & 0x7fu) + (argv[0][0] == 0);
}
