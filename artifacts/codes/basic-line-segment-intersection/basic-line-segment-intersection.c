#include <stddef.h>
#include <stdint.h>

typedef struct {
  int32_t x;
  int32_t y;
} Point2i;

typedef struct {
  Point2i a;
  Point2i b;
} Segment2i;

// Contrasts orientation tests, bbox pruning, SoA batching, and pair counts.
int orient_sign(Point2i a, Point2i b, Point2i c) {
  int64_t cross = (int64_t)(b.x - a.x) * (int64_t)(c.y - a.y) -
                  (int64_t)(b.y - a.y) * (int64_t)(c.x - a.x);
  return (cross > 0) - (cross < 0);
}

int point_on_segment(Point2i a, Point2i b, Point2i p) {
  if (orient_sign(a, b, p) != 0)
    return 0;
  int32_t minx = a.x < b.x ? a.x : b.x;
  int32_t maxx = a.x > b.x ? a.x : b.x;
  int32_t miny = a.y < b.y ? a.y : b.y;
  int32_t maxy = a.y > b.y ? a.y : b.y;
  return p.x >= minx && p.x <= maxx && p.y >= miny && p.y <= maxy;
}

int segments_intersect_proper(Segment2i s1, Segment2i s2) {
  int o1 = orient_sign(s1.a, s1.b, s2.a);
  int o2 = orient_sign(s1.a, s1.b, s2.b);
  int o3 = orient_sign(s2.a, s2.b, s1.a);
  int o4 = orient_sign(s2.a, s2.b, s1.b);
  return (o1 * o2 < 0) && (o3 * o4 < 0);
}

int segments_intersect_full(Segment2i s1, Segment2i s2) {
  int o1 = orient_sign(s1.a, s1.b, s2.a);
  int o2 = orient_sign(s1.a, s1.b, s2.b);
  int o3 = orient_sign(s2.a, s2.b, s1.a);
  int o4 = orient_sign(s2.a, s2.b, s1.b);
  if (o1 != o2 && o3 != o4)
    return 1;
  if (o1 == 0 && point_on_segment(s1.a, s1.b, s2.a))
    return 1;
  if (o2 == 0 && point_on_segment(s1.a, s1.b, s2.b))
    return 1;
  if (o3 == 0 && point_on_segment(s2.a, s2.b, s1.a))
    return 1;
  if (o4 == 0 && point_on_segment(s2.a, s2.b, s1.b))
    return 1;
  return 0;
}

int segments_intersect_bbox_first(Segment2i s1, Segment2i s2) {
  int32_t s1_minx = s1.a.x < s1.b.x ? s1.a.x : s1.b.x;
  int32_t s1_maxx = s1.a.x > s1.b.x ? s1.a.x : s1.b.x;
  int32_t s2_minx = s2.a.x < s2.b.x ? s2.a.x : s2.b.x;
  int32_t s2_maxx = s2.a.x > s2.b.x ? s2.a.x : s2.b.x;
  if (s1_maxx < s2_minx || s2_maxx < s1_minx)
    return 0;
  int32_t s1_miny = s1.a.y < s1.b.y ? s1.a.y : s1.b.y;
  int32_t s1_maxy = s1.a.y > s1.b.y ? s1.a.y : s1.b.y;
  int32_t s2_miny = s2.a.y < s2.b.y ? s2.a.y : s2.b.y;
  int32_t s2_maxy = s2.a.y > s2.b.y ? s2.a.y : s2.b.y;
  if (s1_maxy < s2_miny || s2_maxy < s1_miny)
    return 0;
  return segments_intersect_full(s1, s2);
}

int segments_intersect_branchless(Segment2i s1, Segment2i s2) {
  int o1 = orient_sign(s1.a, s1.b, s2.a);
  int o2 = orient_sign(s1.a, s1.b, s2.b);
  int o3 = orient_sign(s2.a, s2.b, s1.a);
  int o4 = orient_sign(s2.a, s2.b, s1.b);
  int proper = ((o1 * o2) < 0) & ((o3 * o4) < 0);
  int t1 = (int)(o1 == 0 && point_on_segment(s1.a, s1.b, s2.a));
  int t2 = (int)(o2 == 0 && point_on_segment(s1.a, s1.b, s2.b));
  int t3 = (int)(o3 == 0 && point_on_segment(s2.a, s2.b, s1.a));
  int t4 = (int)(o4 == 0 && point_on_segment(s2.a, s2.b, s1.b));
  return proper | t1 | t2 | t3 | t4;
}

int segments_parallel_overlap(Segment2i s1, Segment2i s2) {
  if (orient_sign(s1.a, s1.b, s2.a) != 0 ||
      orient_sign(s1.a, s1.b, s2.b) != 0)
    return 0;
  int32_t s1_minx = s1.a.x < s1.b.x ? s1.a.x : s1.b.x;
  int32_t s1_maxx = s1.a.x > s1.b.x ? s1.a.x : s1.b.x;
  int32_t s2_minx = s2.a.x < s2.b.x ? s2.a.x : s2.b.x;
  int32_t s2_maxx = s2.a.x > s2.b.x ? s2.a.x : s2.b.x;
  int32_t s1_miny = s1.a.y < s1.b.y ? s1.a.y : s1.b.y;
  int32_t s1_maxy = s1.a.y > s1.b.y ? s1.a.y : s1.b.y;
  int32_t s2_miny = s2.a.y < s2.b.y ? s2.a.y : s2.b.y;
  int32_t s2_maxy = s2.a.y > s2.b.y ? s2.a.y : s2.b.y;
  return (s1_minx <= s2_maxx && s2_minx <= s1_maxx) &&
         (s1_miny <= s2_maxy && s2_miny <= s1_maxy);
}

int segments_intersect_axis_aligned(Segment2i h, Segment2i v) {
  if (h.a.y != h.b.y || v.a.x != v.b.x)
    return 0;
  int32_t h_minx = h.a.x < h.b.x ? h.a.x : h.b.x;
  int32_t h_maxx = h.a.x > h.b.x ? h.a.x : h.b.x;
  int32_t v_miny = v.a.y < v.b.y ? v.a.y : v.b.y;
  int32_t v_maxy = v.a.y > v.b.y ? v.a.y : v.b.y;
  return v.a.x >= h_minx && v.a.x <= h_maxx && h.a.y >= v_miny &&
         h.a.y <= v_maxy;
}

size_t segments_intersect_soa(const int32_t *ax, const int32_t *ay,
                              const int32_t *bx, const int32_t *by, size_t n) {
  size_t hits = 0;
  for (size_t i = 0; i < n; ++i) {
    Segment2i s1 = {{ax[i], ay[i]}, {bx[i], by[i]}};
    for (size_t j = i + 1; j < n; ++j) {
      Segment2i s2 = {{ax[j], ay[j]}, {bx[j], by[j]}};
      hits += (size_t)segments_intersect_proper(s1, s2);
    }
  }
  return hits;
}

int segments_intersect_any_early(const Segment2i *segs, size_t n) {
  for (size_t i = 0; i < n; ++i) {
    for (size_t j = i + 1; j < n; ++j) {
      if (segments_intersect_bbox_first(segs[i], segs[j]))
        return 1;
    }
  }
  return 0;
}

size_t segments_intersect_count_pairs(const Segment2i *segs, size_t n) {
  size_t hits = 0;
  for (size_t i = 0; i < n; ++i) {
    for (size_t j = i + 1; j < n; ++j)
      hits += (size_t)segments_intersect_full(segs[i], segs[j]);
  }
  return hits;
}

size_t segments_intersect_count_pruned(const Segment2i *segs, size_t n) {
  size_t hits = 0;
  for (size_t i = 0; i < n; ++i) {
    for (size_t j = i + 1; j < n; ++j)
      hits += (size_t)segments_intersect_bbox_first(segs[i], segs[j]);
  }
  return hits;
}

int main(int argc, char **argv) {
  enum { N = 16 };
  Segment2i segs[N];
  int32_t ax[N];
  int32_t ay[N];
  int32_t bx[N];
  int32_t by[N];
  int32_t seed = (int32_t)argc * 11 + (int32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < N; ++i) {
    ax[i] = ((seed + (int32_t)i * 37) & 127) - 64;
    ay[i] = ((seed * 3 + (int32_t)i * 23) & 127) - 64;
    bx[i] = ((seed * 5 + (int32_t)i * 41) & 127) - 64;
    by[i] = ((seed * 7 + (int32_t)i * 17) & 127) - 64;
    segs[i].a.x = ax[i];
    segs[i].a.y = ay[i];
    segs[i].b.x = bx[i];
    segs[i].b.y = by[i];
  }

  Segment2i h = {{-20, 0}, {20, 0}};
  Segment2i v = {{seed & 15, -20}, {seed & 15, 20}};
  Segment2i c1 = {{0, 0}, {30, 30}};
  Segment2i c2 = {{10, 10}, {40, 40}};

  uint32_t acc = 0;
  acc += (uint32_t)(orient_sign(segs[0].a, segs[0].b, segs[1].a) + 2);
  acc += (uint32_t)point_on_segment(h.a, h.b, v.a);
  acc += (uint32_t)segments_intersect_proper(segs[0], segs[1]);
  acc += (uint32_t)segments_intersect_full(segs[1], segs[2]);
  acc += (uint32_t)segments_intersect_bbox_first(segs[2], segs[3]);
  acc += (uint32_t)segments_intersect_branchless(segs[0], segs[2]);
  acc += (uint32_t)segments_parallel_overlap(c1, c2);
  acc += (uint32_t)segments_intersect_axis_aligned(h, v);
  acc += (uint32_t)segments_intersect_soa(ax, ay, bx, by, N);
  acc += (uint32_t)segments_intersect_any_early(segs, N);
  acc += (uint32_t)segments_intersect_count_pairs(segs, N);
  acc += (uint32_t)segments_intersect_count_pruned(segs, N);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
