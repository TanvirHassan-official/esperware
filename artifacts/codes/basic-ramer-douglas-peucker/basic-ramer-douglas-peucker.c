#include <stddef.h>
#include <stdint.h>

typedef struct Point {
  int32_t x;
  int32_t y;
} Point;

typedef struct Segment {
  size_t start;
  size_t end;
} Segment;

// Exact integer cross-product checks avoid sqrt/libm while contrasting control flow and layout.
static int64_t abs_i64(int64_t v) {
  return v < 0 ? -v : v;
}

static uint32_t exceeds_line_eps(Point p, Point a, Point b, int64_t eps_sq,
                                 int64_t *num_out) {
  int64_t dx = (int64_t)b.x - a.x;
  int64_t dy = (int64_t)b.y - a.y;
  int64_t len_sq = dx * dx + dy * dy;
  if (len_sq == 0) {
    int64_t px = (int64_t)p.x - a.x;
    int64_t py = (int64_t)p.y - a.y;
    int64_t d2 = px * px + py * py;
    *num_out = d2;
    return d2 > eps_sq ? 1u : 0u;
  }
  int64_t cross = ((int64_t)p.x - a.x) * dy - ((int64_t)p.y - a.y) * dx;
  int64_t c2 = cross * cross;
  *num_out = c2;
  return c2 > eps_sq * len_sq ? 1u : 0u;
}

size_t rdp_farthest_cross(const Point *pts, size_t start, size_t end,
                          int64_t eps_sq, uint32_t *split_flag) {
  int64_t max_num = -1;
  size_t idx = start;
  *split_flag = 0u;
  for (size_t i = start + 1u; i < end; ++i) {
    int64_t num = 0;
    uint32_t over = exceeds_line_eps(pts[i], pts[start], pts[end], eps_sq, &num);
    if (over != 0u && num > max_num) {
      max_num = num;
      idx = i;
      *split_flag = 1u;
    }
  }
  return idx;
}

size_t rdp_farthest_clamped(const Point *pts, size_t start, size_t end) {
  Point a = pts[start];
  Point b = pts[end];
  int64_t dx = (int64_t)b.x - a.x;
  int64_t dy = (int64_t)b.y - a.y;
  int64_t len_sq = dx * dx + dy * dy;
  int64_t max_scaled = -1;
  size_t idx = start;
  for (size_t i = start + 1u; i < end; ++i) {
    int64_t apx = (int64_t)pts[i].x - a.x;
    int64_t apy = (int64_t)pts[i].y - a.y;
    int64_t dot = apx * dx + apy * dy;
    int64_t scaled = 0;
    if (len_sq == 0 || dot <= 0) {
      scaled = (apx * apx + apy * apy) * (len_sq == 0 ? 1 : len_sq);
    } else if (dot >= len_sq) {
      int64_t bpx = (int64_t)pts[i].x - b.x;
      int64_t bpy = (int64_t)pts[i].y - b.y;
      scaled = (bpx * bpx + bpy * bpy) * len_sq;
    } else {
      int64_t cross = apx * dy - apy * dx;
      scaled = cross * cross;
    }
    if (scaled > max_scaled) {
      max_scaled = scaled;
      idx = i;
    }
  }
  return idx;
}

size_t rdp_farthest_l1_proxy(const Point *pts, size_t start, size_t end,
                             int64_t eps, uint32_t *split_flag) {
  Point a = pts[start];
  Point b = pts[end];
  int64_t dx = (int64_t)b.x - a.x;
  int64_t dy = (int64_t)b.y - a.y;
  int64_t denom = abs_i64(dx) + abs_i64(dy);
  int64_t max_num = -1;
  size_t idx = start;
  *split_flag = 0u;
  for (size_t i = start + 1u; i < end; ++i) {
    int64_t num = abs_i64(((int64_t)pts[i].x - a.x) * dy -
                          ((int64_t)pts[i].y - a.y) * dx);
    int64_t thresh = denom == 0 ? eps : eps * denom;
    if (num > thresh && num > max_num) {
      max_num = num;
      idx = i;
      *split_flag = 1u;
    }
  }
  return idx;
}

static void rdp_recurse_impl(const Point *pts, size_t start, size_t end,
                             int64_t eps_sq, uint8_t *keep) {
  if (end <= start + 1u)
    return;
  uint32_t split = 0u;
  size_t idx = rdp_farthest_cross(pts, start, end, eps_sq, &split);
  if (split != 0u) {
    keep[idx] = 1u;
    rdp_recurse_impl(pts, start, idx, eps_sq, keep);
    rdp_recurse_impl(pts, idx, end, eps_sq, keep);
  }
}

size_t rdp_recursive_keep_mask(const Point *pts, size_t count, int64_t eps_sq,
                               uint8_t *keep) {
  for (size_t i = 0; i < count; ++i)
    keep[i] = 0u;
  if (count == 0)
    return 0u;
  keep[0] = 1u;
  keep[count - 1u] = 1u;
  rdp_recurse_impl(pts, 0u, count - 1u, eps_sq, keep);
  size_t kept = 0;
  for (size_t i = 0; i < count; ++i)
    kept += keep[i];
  return kept;
}

size_t rdp_iterative_stack(const Point *pts, size_t count, int64_t eps_sq,
                           uint8_t *keep, Segment *stack, size_t stack_cap) {
  for (size_t i = 0; i < count; ++i)
    keep[i] = 0u;
  if (count < 2u || stack_cap == 0)
    return count;
  keep[0] = 1u;
  keep[count - 1u] = 1u;
  size_t top = 0;
  stack[top++] = (Segment){0u, count - 1u};
  while (top > 0) {
    Segment seg = stack[--top];
    if (seg.end <= seg.start + 1u)
      continue;
    uint32_t split = 0u;
    size_t idx = rdp_farthest_cross(pts, seg.start, seg.end, eps_sq, &split);
    if (split != 0u) {
      keep[idx] = 1u;
      if (top + 2u <= stack_cap) {
        stack[top++] = (Segment){seg.start, idx};
        stack[top++] = (Segment){idx, seg.end};
      }
    }
  }
  size_t kept = 0;
  for (size_t i = 0; i < count; ++i)
    kept += keep[i];
  return kept;
}

size_t rdp_iterative_large_first(const Point *pts, size_t count, int64_t eps_sq,
                                 uint8_t *keep, Segment *stack,
                                 size_t stack_cap) {
  for (size_t i = 0; i < count; ++i)
    keep[i] = 0u;
  if (count < 2u || stack_cap == 0)
    return count;
  keep[0] = 1u;
  keep[count - 1u] = 1u;
  size_t top = 0;
  stack[top++] = (Segment){0u, count - 1u};
  while (top > 0) {
    Segment seg = stack[--top];
    if (seg.end <= seg.start + 1u)
      continue;
    uint32_t split = 0u;
    size_t idx = rdp_farthest_cross(pts, seg.start, seg.end, eps_sq, &split);
    if (split != 0u && top + 2u <= stack_cap) {
      keep[idx] = 1u;
      size_t left_len = idx - seg.start;
      size_t right_len = seg.end - idx;
      if (left_len >= right_len) {
        stack[top++] = (Segment){seg.start, idx};
        stack[top++] = (Segment){idx, seg.end};
      } else {
        stack[top++] = (Segment){idx, seg.end};
        stack[top++] = (Segment){seg.start, idx};
      }
    }
  }
  size_t kept = 0;
  for (size_t i = 0; i < count; ++i)
    kept += keep[i];
  return kept;
}

size_t rdp_bitset_keep(const Point *pts, size_t count, int64_t eps_sq,
                       uint32_t *bits, size_t word_cap, Segment *stack,
                       size_t stack_cap) {
  for (size_t i = 0; i < word_cap; ++i)
    bits[i] = 0u;
  if (count < 2u || word_cap * 32u < count || stack_cap == 0)
    return 0u;
  bits[0] |= 1u;
  bits[(count - 1u) >> 5] |= 1u << ((count - 1u) & 31u);
  size_t top = 0;
  stack[top++] = (Segment){0u, count - 1u};
  while (top > 0) {
    Segment seg = stack[--top];
    uint32_t split = 0u;
    size_t idx = rdp_farthest_cross(pts, seg.start, seg.end, eps_sq, &split);
    if (split != 0u && top + 2u <= stack_cap) {
      bits[idx >> 5] |= 1u << (idx & 31u);
      stack[top++] = (Segment){seg.start, idx};
      stack[top++] = (Segment){idx, seg.end};
    }
  }
  size_t kept = 0;
  for (size_t i = 0; i < count; ++i)
    kept += (bits[i >> 5] >> (i & 31u)) & 1u;
  return kept;
}

size_t rdp_soa_farthest(const int32_t *xs, const int32_t *ys, size_t start,
                        size_t end) {
  int64_t dx = (int64_t)xs[end] - xs[start];
  int64_t dy = (int64_t)ys[end] - ys[start];
  int64_t max_c2 = -1;
  size_t idx = start;
  for (size_t i = start + 1u; i < end; ++i) {
    int64_t cross = ((int64_t)xs[i] - xs[start]) * dy -
                    ((int64_t)ys[i] - ys[start]) * dx;
    int64_t c2 = cross * cross;
    if (c2 > max_c2) {
      max_c2 = c2;
      idx = i;
    }
  }
  return idx;
}

size_t rdp_early_exit_split(const Point *pts, size_t start, size_t end,
                            int64_t eps_sq, uint32_t *split_flag) {
  *split_flag = 0u;
  for (size_t i = start + 1u; i < end; ++i) {
    int64_t num = 0;
    if (exceeds_line_eps(pts[i], pts[start], pts[end], eps_sq, &num) != 0u) {
      *split_flag = 1u;
      return i;
    }
  }
  return start;
}

size_t rdp_drop_collinear(const Point *pts, size_t count, Point *out) {
  if (count <= 2u) {
    for (size_t i = 0; i < count; ++i)
      out[i] = pts[i];
    return count;
  }
  size_t n = 0;
  out[n++] = pts[0];
  for (size_t i = 1u; i + 1u < count; ++i) {
    Point a = out[n - 1u];
    Point b = pts[i];
    Point c = pts[i + 1u];
    int64_t cross = ((int64_t)b.x - a.x) * ((int64_t)c.y - a.y) -
                    ((int64_t)b.y - a.y) * ((int64_t)c.x - a.x);
    if (cross != 0)
      out[n++] = b;
  }
  out[n++] = pts[count - 1u];
  return n;
}

size_t rdp_compact_kept(const Point *pts, const uint8_t *keep, size_t count,
                        Point *out) {
  size_t n = 0;
  for (size_t i = 0; i < count; ++i) {
    if (keep[i] != 0u)
      out[n++] = pts[i];
  }
  return n;
}

uint32_t rdp_tolerance_sweep(const Point *pts, size_t count,
                             const int64_t *eps_sq_list, size_t n_eps,
                             uint8_t *keep, Segment *stack, size_t stack_cap) {
  uint32_t total = 0;
  for (size_t i = 0; i < n_eps; ++i)
    total += (uint32_t)rdp_iterative_stack(pts, count, eps_sq_list[i], keep,
                                           stack, stack_cap);
  return total;
}

int main(int argc, char **argv) {
  enum { N = 48 };
  Point pts[N];
  Point out[N];
  int32_t xs[N];
  int32_t ys[N];
  uint8_t keep[N];
  uint32_t bits[2];
  Segment stack[N * 2];
  int32_t seed = (int32_t)((unsigned)argc + (unsigned char)argv[0][0]) & 15;
  for (size_t i = 0; i < N; ++i) {
    int32_t wave = (int32_t)(((i * 7u + (size_t)seed) & 15u)) - 7;
    pts[i].x = (int32_t)(i * 3u);
    pts[i].y = 32 + wave * (i % 5u == 0 ? 3 : 1);
    xs[i] = pts[i].x;
    ys[i] = pts[i].y;
  }
  int64_t eps_sq_list[4] = {4, 25, 100, 256};
  uint32_t flag = 0;
  uint32_t sum = 0;
  sum += (uint32_t)rdp_farthest_cross(pts, 0, N - 1, 25, &flag) + flag;
  sum += (uint32_t)rdp_farthest_clamped(pts, 0, N - 1);
  sum += (uint32_t)rdp_farthest_l1_proxy(pts, 0, N - 1, 5, &flag) + flag;
  sum += (uint32_t)rdp_recursive_keep_mask(pts, N, 25, keep);
  sum += (uint32_t)rdp_iterative_stack(pts, N, 25, keep, stack, N * 2);
  sum += (uint32_t)rdp_iterative_large_first(pts, N, 25, keep, stack, N * 2);
  sum += (uint32_t)rdp_bitset_keep(pts, N, 25, bits, 2, stack, N * 2);
  sum += (uint32_t)rdp_soa_farthest(xs, ys, 0, N - 1);
  sum += (uint32_t)rdp_early_exit_split(pts, 0, N - 1, 25, &flag) + flag;
  sum += (uint32_t)rdp_drop_collinear(pts, N, out);
  size_t nc = rdp_compact_kept(pts, keep, N, out);
  for (size_t i = 0; i < nc; ++i)
    sum += (uint32_t)(out[i].x + out[i].y);
  sum += rdp_tolerance_sweep(pts, N, eps_sq_list, 4, keep, stack, N * 2);
  return (int)(sum & 0x7fu) + (argv[0][0] == 0);
}
