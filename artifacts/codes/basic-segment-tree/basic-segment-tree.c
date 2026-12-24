#include <stddef.h>
#include <stdint.h>

typedef struct {
  uint64_t sum;
  uint64_t lazy;
} LazySegNode;

// Iterative bottom-up trees index by 2*i; recursive top-down trees split [l, r].
void segtree_build_iterative(const uint32_t *values, size_t n, uint64_t *tree) {
  for (size_t i = 0; i < n; ++i)
    tree[n + i] = values[i];
  for (size_t i = n; i-- > 1;)
    tree[i] = tree[i << 1] + tree[(i << 1) | 1u];
}

void segtree_build_recursive(const uint32_t *values, size_t node, size_t lo,
                             size_t hi, uint64_t *tree) {
  if (lo == hi) {
    tree[node] = values[lo];
    return;
  }
  size_t mid = lo + ((hi - lo) >> 1);
  segtree_build_recursive(values, node << 1, lo, mid, tree);
  segtree_build_recursive(values, (node << 1) | 1u, mid + 1, hi, tree);
  tree[node] = tree[node << 1] + tree[(node << 1) | 1u];
}

void segtree_update_iterative(uint64_t *tree, size_t n, size_t pos,
                              uint32_t value) {
  if (pos >= n)
    return;
  size_t idx = n + pos;
  tree[idx] = value;
  for (idx >>= 1; idx >= 1; idx >>= 1)
    tree[idx] = tree[idx << 1] + tree[(idx << 1) | 1u];
}

void segtree_update_recursive(uint64_t *tree, size_t node, size_t lo, size_t hi,
                              size_t pos, uint32_t delta) {
  if (lo == hi) {
    tree[node] += delta;
    return;
  }
  size_t mid = lo + ((hi - lo) >> 1);
  if (pos <= mid)
    segtree_update_recursive(tree, node << 1, lo, mid, pos, delta);
  else
    segtree_update_recursive(tree, (node << 1) | 1u, mid + 1, hi, pos, delta);
  tree[node] = tree[node << 1] + tree[(node << 1) | 1u];
}

uint64_t segtree_query_sum_iterative(const uint64_t *tree, size_t n, size_t l,
                                     size_t r) {
  if (l >= r || r > n)
    return 0;
  uint64_t acc = 0;
  for (l += n, r += n; l < r; l >>= 1, r >>= 1) {
    if (l & 1u)
      acc += tree[l++];
    if (r & 1u)
      acc += tree[--r];
  }
  return acc;
}

uint64_t segtree_query_sum_recursive(const uint64_t *tree, size_t node,
                                     size_t lo, size_t hi, size_t ql,
                                     size_t qr) {
  if (qr < lo || hi < ql)
    return 0;
  if (ql <= lo && hi <= qr)
    return tree[node];
  size_t mid = lo + ((hi - lo) >> 1);
  return segtree_query_sum_recursive(tree, node << 1, lo, mid, ql, qr) +
         segtree_query_sum_recursive(tree, (node << 1) | 1u, mid + 1, hi, ql,
                                     qr);
}

uint64_t segtree_query_sum_stack(const uint64_t *tree, size_t n, size_t ql,
                                 size_t qr) {
  if (n == 0 || ql > qr || qr >= n)
    return 0;
  size_t st_node[64];
  size_t st_lo[64];
  size_t st_hi[64];
  size_t top = 0;
  st_node[top] = 1;
  st_lo[top] = 0;
  st_hi[top] = n - 1;
  ++top;
  uint64_t acc = 0;
  while (top > 0) {
    --top;
    size_t node = st_node[top];
    size_t lo = st_lo[top];
    size_t hi = st_hi[top];
    if (qr < lo || hi < ql)
      continue;
    if (ql <= lo && hi <= qr) {
      acc += tree[node];
      continue;
    }
    size_t mid = lo + ((hi - lo) >> 1);
    if (top + 2 <= 64) {
      st_node[top] = node << 1;
      st_lo[top] = lo;
      st_hi[top] = mid;
      ++top;
      st_node[top] = (node << 1) | 1u;
      st_lo[top] = mid + 1;
      st_hi[top] = hi;
      ++top;
    }
  }
  return acc;
}

void segtree_build_min_iterative(const uint32_t *values, size_t n,
                                 uint32_t *tree) {
  for (size_t i = 0; i < n; ++i)
    tree[n + i] = values[i];
  for (size_t i = n; i-- > 1;) {
    uint32_t a = tree[i << 1];
    uint32_t b = tree[(i << 1) | 1u];
    tree[i] = a < b ? a : b;
  }
}

uint32_t segtree_query_min_branchless(const uint32_t *tree, size_t n, size_t l,
                                      size_t r) {
  if (l >= r || r > n)
    return UINT32_MAX;
  uint32_t best = UINT32_MAX;
  for (l += n, r += n; l < r; l >>= 1, r >>= 1) {
    if (l & 1u) {
      uint32_t v = tree[l++];
      best = v < best ? v : best;
    }
    if (r & 1u) {
      uint32_t v = tree[--r];
      best = v < best ? v : best;
    }
  }
  return best;
}

uint32_t segtree_query_xor_iterative(const uint32_t *values, size_t n, size_t l,
                                     size_t r, uint32_t *tree) {
  if (l >= r || r > n)
    return 0;
  for (size_t i = 0; i < n; ++i)
    tree[n + i] = values[i];
  for (size_t i = n; i-- > 1;)
    tree[i] = tree[i << 1] ^ tree[(i << 1) | 1u];
  uint32_t acc = 0;
  for (l += n, r += n; l < r; l >>= 1, r >>= 1) {
    if (l & 1u)
      acc ^= tree[l++];
    if (r & 1u)
      acc ^= tree[--r];
  }
  return acc;
}

void segtree_push_lazy_range_add(LazySegNode *tree, size_t node, size_t lo,
                                 size_t hi) {
  uint64_t tag = tree[node].lazy;
  if (tag == 0 || lo == hi)
    return;
  size_t mid = lo + ((hi - lo) >> 1);
  size_t left = node << 1;
  size_t right = left | 1u;
  tree[left].sum += tag * (uint64_t)(mid - lo + 1);
  tree[left].lazy += tag;
  tree[right].sum += tag * (uint64_t)(hi - mid);
  tree[right].lazy += tag;
  tree[node].lazy = 0;
}

uint64_t segtree_range_add_query_lazy(LazySegNode *tree, size_t node, size_t lo,
                                      size_t hi, size_t ql, size_t qr,
                                      uint64_t delta) {
  if (qr < lo || hi < ql)
    return 0;
  if (ql <= lo && hi <= qr) {
    tree[node].sum += delta * (uint64_t)(hi - lo + 1);
    tree[node].lazy += delta;
    return tree[node].sum;
  }
  segtree_push_lazy_range_add(tree, node, lo, hi);
  size_t mid = lo + ((hi - lo) >> 1);
  uint64_t ls =
      segtree_range_add_query_lazy(tree, node << 1, lo, mid, ql, qr, delta);
  uint64_t rs = segtree_range_add_query_lazy(tree, (node << 1) | 1u, mid + 1,
                                             hi, ql, qr, delta);
  tree[node].sum = tree[node << 1].sum + tree[(node << 1) | 1u].sum;
  return ls + rs;
}

size_t segtree_first_prefix_at_least(const uint64_t *tree, size_t n,
                                     uint64_t target) {
  if (n == 0 || tree[1] < target)
    return n;
  size_t node = 1;
  size_t lo = 0;
  size_t hi = n - 1;
  while (lo < hi) {
    size_t mid = lo + ((hi - lo) >> 1);
    size_t left = node << 1;
    if (tree[left] >= target) {
      node = left;
      hi = mid;
    } else {
      target -= tree[left];
      node = left | 1u;
      lo = mid + 1;
    }
  }
  return lo;
}

int main(int argc, char **argv) {
  enum { N = 32 };
  uint32_t values[N];
  uint64_t iter_sum[2 * N];
  uint64_t rec_sum[4 * N];
  uint32_t min_tree[2 * N];
  uint32_t xor_tree[2 * N];
  LazySegNode lazy_tree[4 * N];

  uint32_t seed = (uint32_t)(argc > 0 ? argc : 1);
  if (argv[0][0])
    seed += (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < N; ++i)
    values[i] = ((seed * 37u + (uint32_t)i * 19u) & 0xffu) + 1u;
  for (size_t i = 0; i < 4 * N; ++i) {
    rec_sum[i] = 0;
    lazy_tree[i].sum = 0;
    lazy_tree[i].lazy = 0;
  }

  segtree_build_iterative(values, N, iter_sum);
  segtree_build_recursive(values, 1, 0, N - 1, rec_sum);
  segtree_update_iterative(iter_sum, N, seed % N, (seed & 0x3fu) + 5u);
  segtree_update_recursive(rec_sum, 1, 0, N - 1, (seed + 7u) % N, 13u);

  size_t l = (size_t)(seed % 11u);
  size_t r = l + 10u;
  uint64_t acc = segtree_query_sum_iterative(iter_sum, N, l, r);
  acc += segtree_query_sum_recursive(rec_sum, 1, 0, N - 1, l, r - 1);
  acc += segtree_query_sum_stack(rec_sum, N, l, r - 1);

  segtree_build_min_iterative(values, N, min_tree);
  acc += segtree_query_min_branchless(min_tree, N, l, r);
  acc += segtree_query_xor_iterative(values, N, l, r, xor_tree);

  for (size_t i = 0; i < N; ++i)
    acc += segtree_range_add_query_lazy(lazy_tree, 1, 0, N - 1, i, i, values[i]);
  acc += segtree_range_add_query_lazy(lazy_tree, 1, 0, N - 1, l, r - 1, 9u);
  acc += segtree_first_prefix_at_least(rec_sum, N, (seed & 0x7fu) * 5u + 1u);

  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
