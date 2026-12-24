#include <stddef.h>
#include <stdint.h>

#define CC_NIL 0xffffffffu
#define CC_CAP 32u
#define CC_FWD_BIT 0x80000000u

struct copy_obj {
  uint32_t child_a;
  uint32_t child_b;
  uint32_t fwd;
  uint32_t tag;
};

struct copy_soa {
  uint32_t child_a[CC_CAP];
  uint32_t child_b[CC_CAP];
  uint32_t fwd[CC_CAP];
  uint32_t tag[CC_CAP];
};

// Contrast: single forward vs branchless, Cheney BFS (index/ptr) vs DFS stack, child order, SoA, aging, high-bit fwd, tag filter.
uint32_t copy_forward_single(struct copy_obj *from, struct copy_obj *to,
                             size_t cap, uint32_t idx, size_t *free_ptr) {
  if (idx >= cap)
    return CC_NIL;
  if (from[idx].fwd != CC_NIL)
    return from[idx].fwd;
  if (*free_ptr >= cap)
    return CC_NIL;
  uint32_t dst = (uint32_t)(*free_ptr);
  *free_ptr += 1u;
  to[dst] = from[idx];
  to[dst].fwd = CC_NIL;
  from[idx].fwd = dst;
  return dst;
}

uint32_t copy_forward_branchless_idx(struct copy_obj *from, struct copy_obj *to,
                                     size_t cap, uint32_t idx,
                                     size_t *free_ptr) {
  if (idx >= cap || *free_ptr >= cap)
    return idx < cap ? from[idx].fwd : CC_NIL;
  uint32_t already = (uint32_t)(from[idx].fwd != CC_NIL);
  uint32_t dst = (uint32_t)(*free_ptr);
  uint32_t chosen = already ? from[idx].fwd : dst;
  to[dst] = from[idx];
  to[dst].fwd = CC_NIL;
  from[idx].fwd = chosen;
  *free_ptr += (size_t)(already ^ 1u);
  return chosen;
}

size_t copy_cheney_scan_bfs(struct copy_obj *from, struct copy_obj *to,
                            size_t cap, const uint32_t *roots,
                            size_t root_count) {
  size_t scan = 0;
  size_t free_ptr = 0;
  for (size_t i = 0; i < root_count; ++i)
    (void)copy_forward_single(from, to, cap, roots[i], &free_ptr);
  while (scan < free_ptr) {
    to[scan].child_a =
        copy_forward_single(from, to, cap, to[scan].child_a, &free_ptr);
    to[scan].child_b =
        copy_forward_single(from, to, cap, to[scan].child_b, &free_ptr);
    scan += 1u;
  }
  return free_ptr;
}

size_t copy_cheney_scan_ptr(struct copy_obj *from, struct copy_obj *to,
                            size_t cap, uint32_t root) {
  size_t free_ptr = 0;
  (void)copy_forward_single(from, to, cap, root, &free_ptr);
  struct copy_obj *scan = to;
  while ((size_t)(scan - to) < free_ptr) {
    scan->child_a = copy_forward_single(from, to, cap, scan->child_a, &free_ptr);
    scan->child_b = copy_forward_single(from, to, cap, scan->child_b, &free_ptr);
    ++scan;
  }
  return free_ptr;
}

size_t copy_depth_first_stack(struct copy_obj *from, struct copy_obj *to,
                              size_t cap, uint32_t root) {
  uint32_t stack[CC_CAP];
  size_t top = 0;
  size_t free_ptr = 0;
  uint32_t r = copy_forward_single(from, to, cap, root, &free_ptr);
  if (r != CC_NIL)
    stack[top++] = r;
  while (top > 0) {
    uint32_t cur = stack[--top];
    uint32_t a = copy_forward_single(from, to, cap, to[cur].child_a, &free_ptr);
    uint32_t b = copy_forward_single(from, to, cap, to[cur].child_b, &free_ptr);
    to[cur].child_a = a;
    to[cur].child_b = b;
    if (b != CC_NIL && top < CC_CAP)
      stack[top++] = b;
    if (a != CC_NIL && top < CC_CAP)
      stack[top++] = a;
  }
  return free_ptr;
}

size_t copy_minor_first_pair(struct copy_obj *from, struct copy_obj *to,
                             size_t cap, uint32_t root) {
  size_t scan = 0;
  size_t free_ptr = 0;
  (void)copy_forward_single(from, to, cap, root, &free_ptr);
  while (scan < free_ptr) {
    to[scan].child_b =
        copy_forward_single(from, to, cap, to[scan].child_b, &free_ptr);
    to[scan].child_a =
        copy_forward_single(from, to, cap, to[scan].child_a, &free_ptr);
    scan += 1u;
  }
  return free_ptr;
}

uint32_t copy_update_roots_array(struct copy_obj *from, struct copy_obj *to,
                                 size_t cap, uint32_t *roots, size_t root_count,
                                 size_t *free_ptr) {
  uint32_t sum = 0;
  for (size_t i = 0; i < root_count; ++i) {
    roots[i] = copy_forward_single(from, to, cap, roots[i], free_ptr);
    sum += roots[i] == CC_NIL ? 0u : roots[i] + 1u;
  }
  return sum;
}

size_t copy_compact_tagged_soa(struct copy_soa *from, struct copy_soa *to,
                               size_t count, const uint32_t *roots,
                               size_t root_count) {
  size_t free_ptr = 0;
  for (size_t i = 0; i < root_count; ++i) {
    uint32_t idx = roots[i];
    if (idx < count && from->fwd[idx] == CC_NIL && free_ptr < count) {
      to->child_a[free_ptr] = from->child_a[idx];
      to->child_b[free_ptr] = from->child_b[idx];
      to->tag[free_ptr] = from->tag[idx];
      to->fwd[free_ptr] = CC_NIL;
      from->fwd[idx] = (uint32_t)free_ptr;
      free_ptr += 1u;
    }
  }
  return free_ptr;
}

uint32_t copy_with_age_promote(const struct copy_obj *from, size_t count,
                               struct copy_obj *survivor,
                               struct copy_obj *tenured, uint32_t threshold) {
  size_t s_ptr = 0;
  size_t t_ptr = 0;
  for (size_t i = 0; i < count; ++i) {
    if ((from[i].tag & 0xffu) >= threshold)
      tenured[t_ptr++] = from[i];
    else
      survivor[s_ptr++] = from[i];
  }
  return (uint32_t)(t_ptr * 16u + s_ptr);
}

uint32_t copy_check_forwarded_mask(uint32_t *tags, size_t count,
                                   uint32_t start) {
  uint32_t moved = 0;
  for (size_t i = 0; i < count; ++i) {
    uint32_t idx = (start + (uint32_t)i) % (uint32_t)count;
    if ((tags[idx] & CC_FWD_BIT) != 0)
      moved += tags[idx] & 0xffu;
    else
      tags[idx] |= CC_FWD_BIT;
  }
  return moved;
}

uint32_t copy_swap_semispace_metrics(size_t cap, size_t copied,
                                     size_t prev_copied) {
  uint32_t reclaimed = cap > copied ? (uint32_t)(cap - copied) : 0u;
  uint32_t delta = copied >= prev_copied ? (uint32_t)(copied - prev_copied)
                                         : (uint32_t)(prev_copied - copied);
  return reclaimed * 3u + delta;
}

size_t copy_evacuate_filter_tag(const struct copy_obj *from,
                                struct copy_obj *to, size_t count,
                                uint32_t mask) {
  size_t dst = 0;
  for (size_t i = 0; i < count; ++i) {
    if ((from[i].tag & mask) != 0)
      to[dst++] = from[i];
  }
  return dst;
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  struct copy_obj from_a[CC_CAP], from_b[CC_CAP], from_c[CC_CAP], from_d[CC_CAP];
  struct copy_obj to_a[CC_CAP], to_b[CC_CAP], to_c[CC_CAP], to_d[CC_CAP];
  struct copy_obj surv[CC_CAP], tenured[CC_CAP];
  struct copy_soa soa_from, soa_to;
  uint32_t roots[4];
  uint32_t tags[CC_CAP];

  for (size_t i = 0; i < CC_CAP; ++i) {
    uint32_t a = (i * 2u + 1u + (seed & 1u)) % CC_CAP;
    uint32_t b = (i * 2u + 2u + (seed & 3u)) % CC_CAP;
    if (i > 15u)
      a = CC_NIL;
    if (i > 18u)
      b = CC_NIL;
    struct copy_obj o = {a, b, CC_NIL, (uint32_t)((i + seed) & 0x0fu)};
    from_a[i] = o;
    from_b[i] = o;
    from_c[i] = o;
    from_d[i] = o;
    soa_from.child_a[i] = a;
    soa_from.child_b[i] = b;
    soa_from.fwd[i] = CC_NIL;
    soa_from.tag[i] = o.tag;
    tags[i] = o.tag | ((i & 3u) == 0u ? CC_FWD_BIT : 0u);
  }
  for (size_t i = 0; i < 4u; ++i)
    roots[i] = (uint32_t)((i * 3u + seed) % 16u);

  uint32_t acc = 0;
  size_t c1 = copy_cheney_scan_bfs(from_a, to_a, CC_CAP, roots, 4u);
  size_t c2 = copy_cheney_scan_ptr(from_b, to_b, CC_CAP, roots[0]);
  size_t c3 = copy_depth_first_stack(from_c, to_c, CC_CAP, roots[1]);
  size_t c4 = copy_minor_first_pair(from_d, to_d, CC_CAP, roots[2]);
  size_t fp = 0;
  acc += copy_forward_single(from_b, to_b, CC_CAP, roots[2], &fp);
  acc += copy_forward_branchless_idx(from_b, to_b, CC_CAP, roots[3], &fp);
  acc += copy_update_roots_array(from_c, to_c, CC_CAP, roots, 4u, &fp);
  acc += (uint32_t)(c1 + c2 + c3 + c4);
  acc += (uint32_t)copy_compact_tagged_soa(&soa_from, &soa_to, CC_CAP, roots, 4u);
  acc += copy_with_age_promote(to_a, c1, surv, tenured, 6u);
  acc += copy_check_forwarded_mask(tags, CC_CAP, seed % CC_CAP);
  acc += copy_swap_semispace_metrics(CC_CAP, c1, c2);
  acc += (uint32_t)copy_evacuate_filter_tag(to_b, surv, c2, 1u);

  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
