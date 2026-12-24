#include <stddef.h>
#include <stdint.h>

// Contrasts 1-indexed Eytzinger construction, branching, bit-ops, and unrolling.
size_t eytzinger_build_recursive(const int32_t *sorted, size_t count,
                                 int32_t *layout, size_t k, size_t pos) {
  if (k <= count) {
    pos = eytzinger_build_recursive(sorted, count, layout, k << 1, pos);
    layout[k] = sorted[pos++];
    pos = eytzinger_build_recursive(sorted, count, layout, (k << 1) | 1u, pos);
  }
  return pos;
}

size_t eytzinger_build_iterative(const int32_t *sorted, size_t count,
                                 int32_t *layout) {
  size_t stack[64];
  size_t sp = 0;
  size_t k = 1u;
  size_t pos = 0;
  while (k <= count || sp > 0) {
    while (k <= count) {
      stack[sp++] = k;
      k <<= 1;
    }
    k = stack[--sp];
    layout[k] = sorted[pos++];
    k = (k << 1) | 1u;
  }
  return pos;
}

size_t eytzinger_search_branched(const int32_t *layout, size_t count,
                                 int32_t target) {
  size_t k = 1u;
  while (k <= count) {
    int32_t v = layout[k];
    if (v == target)
      return k;
    if (v < target)
      k = 2u * k + 1u;
    else
      k = 2u * k;
  }
  return 0;
}

size_t eytzinger_search_branchless(const int32_t *layout, size_t count,
                                   int32_t target) {
  size_t k = 1u;
  while (k <= count)
    k = 2u * k + (layout[k] < target ? 1u : 0u);
  // Strip trailing right-turn bits to recover the last left-turn ancestor.
  while ((k & 1u) != 0u)
    k >>= 1;
  k >>= 1;
  return (k > 0 && layout[k] == target) ? k : 0;
}

size_t eytzinger_search_bitshift_child(const int32_t *layout, size_t count,
                                       int32_t target) {
  size_t k = 1u;
  while (k <= count)
    k = (k << 1) | (size_t)(layout[k] < target);
  while ((k & 1u) != 0u)
    k >>= 1;
  k >>= 1;
  return (k > 0 && layout[k] == target) ? k : 0;
}

size_t eytzinger_search_pointer_offset(const int32_t *layout, size_t count,
                                       int32_t target) {
  const int32_t *base = layout;
  size_t k = 1u;
  while (k <= count) {
    int32_t v = *(base + k);
    if (v == target)
      return k;
    k = v < target ? (k << 1) + 1u : (k << 1);
  }
  return 0;
}

size_t eytzinger_search_unrolled_two(const int32_t *layout, size_t count,
                                     int32_t target) {
  size_t k = 1u;
  while (k <= count) {
    k = (k << 1) | (size_t)(layout[k] < target);
    if (k <= count)
      k = (k << 1) | (size_t)(layout[k] < target);
  }
  while ((k & 1u) != 0u)
    k >>= 1;
  k >>= 1;
  return (k > 0 && layout[k] == target) ? k : 0;
}

size_t eytzinger_search_full_tree(const int32_t *layout, size_t count,
                                  int32_t target) {
  size_t k = 1u;
  while (k <= count) {
    int32_t v = layout[k];
    if (target < v)
      k <<= 1;
    else if (target > v)
      k = (k << 1) + 1u;
    else
      return k;
  }
  return 0;
}

size_t eytzinger_search_lower_bound(const int32_t *layout, size_t count,
                                    int32_t target) {
  size_t k = 1u;
  size_t best = 0;
  while (k <= count) {
    if (layout[k] < target) {
      k = (k << 1) | 1u;
    } else {
      best = k;
      k <<= 1;
    }
  }
  return best;
}

size_t eytzinger_search_upper_bound(const int32_t *layout, size_t count,
                                    int32_t target) {
  size_t k = 1u;
  size_t best = 0;
  while (k <= count) {
    if (layout[k] <= target) {
      k = (k << 1) | 1u;
    } else {
      best = k;
      k <<= 1;
    }
  }
  return best;
}

size_t eytzinger_search_descending(const int32_t *layout, size_t count,
                                   int32_t target) {
  size_t k = 1u;
  while (k <= count) {
    int32_t v = layout[k];
    if (v == target)
      return k;
    k = v > target ? (k << 1) | 1u : (k << 1);
  }
  return 0;
}

size_t eytzinger_search_unsigned_keys(const uint32_t *layout, size_t count,
                                      uint32_t target) {
  size_t k = 1u;
  while (k <= count)
    k = (k << 1) | (size_t)(layout[k] < target);
  while ((k & 1u) != 0u)
    k >>= 1;
  k >>= 1;
  return (k > 0 && layout[k] == target) ? k : 0;
}

int main(int argc, char **argv) {
  enum { N = 63 };
  int32_t sorted[N];
  int32_t desc[N];
  int32_t layout_rec[N + 1];
  int32_t layout_iter[N + 1];
  int32_t layout_desc[N + 1];
  uint32_t layout_u[N + 1];

  layout_rec[0] = 0;
  layout_iter[0] = 0;
  layout_desc[0] = 0;
  layout_u[0] = 0;

  int32_t base = (int32_t)((unsigned)argc & 0x1fu);
  for (size_t i = 0; i < N; ++i) {
    int32_t v = base + (int32_t)(i * 2u);
    sorted[i] = v;
    desc[N - 1u - i] = v;
  }

  size_t acc = 0;
  acc += eytzinger_build_recursive(sorted, N, layout_rec, 1u, 0);
  acc += eytzinger_build_iterative(sorted, N, layout_iter);
  acc += eytzinger_build_iterative(desc, N, layout_desc);

  for (size_t i = 1u; i <= N; ++i)
    layout_u[i] = (uint32_t)layout_rec[i];

  int32_t target = sorted[(size_t)argc % N];
  uint32_t utarget = (uint32_t)sorted[((size_t)argc + 11u) % N];

  acc += eytzinger_search_branched(layout_rec, N, target);
  acc += eytzinger_search_branchless(layout_iter, N, target);
  acc += eytzinger_search_bitshift_child(layout_rec, N, target);
  acc += eytzinger_search_pointer_offset(layout_iter, N, target);
  acc += eytzinger_search_unrolled_two(layout_rec, N, target);
  acc += eytzinger_search_full_tree(layout_iter, N, target);
  acc += eytzinger_search_lower_bound(layout_rec, N, target);
  acc += eytzinger_search_upper_bound(layout_iter, N, target);
  acc += eytzinger_search_descending(layout_desc, N, target);
  acc += eytzinger_search_unsigned_keys(layout_u, N, utarget);

  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
