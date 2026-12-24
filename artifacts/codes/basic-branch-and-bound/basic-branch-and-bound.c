#include <stddef.h>
#include <stdint.h>

struct bb_item {
  uint32_t weight;
  uint32_t value;
};

struct bb_node {
  uint32_t idx;
  uint32_t weight;
  uint32_t value;
  uint32_t bound;
};

// Variants contrast bound tightness, item ordering, and DFS/BFS/best-first traversal.
uint32_t bound_suffix_sum(const struct bb_item *items, size_t n, size_t idx,
                          uint32_t value) {
  uint32_t total = value;
  for (size_t i = idx; i < n; ++i)
    total += items[i].value;
  return total;
}

uint32_t bound_fractional_int(const struct bb_item *items, size_t n, size_t idx,
                              uint32_t cap, uint32_t weight, uint32_t value) {
  if (weight >= cap)
    return 0u;
  uint32_t bound = value;
  uint32_t rem = cap - weight;
  for (size_t i = idx; i < n; ++i) {
    if (items[i].weight <= rem) {
      rem -= items[i].weight;
      bound += items[i].value;
    } else {
      uint64_t frac = ((uint64_t)items[i].value * (uint64_t)rem) /
                      (uint64_t)items[i].weight;
      bound += (uint32_t)frac;
      break;
    }
  }
  return bound;
}

uint32_t bound_fractional_prefix_fast(const uint32_t *pref_w,
                                      const uint32_t *pref_v,
                                      const struct bb_item *items, size_t n,
                                      size_t idx, uint32_t cap,
                                      uint32_t weight, uint32_t value) {
  if (weight >= cap)
    return 0u;
  uint32_t rem = cap - weight;
  uint32_t base_w = pref_w[idx];
  size_t k = idx;
  while (k < n && pref_w[k + 1] - base_w <= rem)
    ++k;
  uint32_t bound = value + (pref_v[k] - pref_v[idx]);
  if (k < n) {
    uint32_t used = pref_w[k] - base_w;
    uint32_t left = rem - used;
    uint64_t frac = ((uint64_t)items[k].value * (uint64_t)left) /
                    (uint64_t)items[k].weight;
    bound += (uint32_t)frac;
  }
  return bound;
}

void sort_items_by_ratio(struct bb_item *items, size_t n) {
  for (size_t i = 1; i < n; ++i) {
    struct bb_item key = items[i];
    size_t j = i;
    while (j > 0u) {
      uint64_t lhs = (uint64_t)key.value * (uint64_t)items[j - 1u].weight;
      uint64_t rhs = (uint64_t)items[j - 1u].value * (uint64_t)key.weight;
      if (lhs <= rhs)
        break;
      items[j] = items[j - 1u];
      --j;
    }
    items[j] = key;
  }
}

void sort_items_by_value_desc(struct bb_item *items, size_t n) {
  for (size_t i = 1; i < n; ++i) {
    struct bb_item key = items[i];
    size_t j = i;
    while (j > 0u && items[j - 1u].value < key.value) {
      items[j] = items[j - 1u];
      --j;
    }
    items[j] = key;
  }
}

uint32_t greedy_lower_bound(const struct bb_item *items, size_t n,
                            uint32_t cap) {
  uint32_t w = 0u;
  uint32_t v = 0u;
  for (size_t i = 0; i < n; ++i) {
    if (w + items[i].weight <= cap) {
      w += items[i].weight;
      v += items[i].value;
    }
  }
  return v;
}

void bnb_dfs_rec_naive(const struct bb_item *items, size_t n, size_t idx,
                       uint32_t cap, uint32_t w, uint32_t v, uint32_t *best) {
  if (w <= cap && v > *best)
    *best = v;
  if (idx >= n || w >= cap)
    return;
  if (bound_suffix_sum(items, n, idx, v) <= *best)
    return;
  if (w + items[idx].weight <= cap) {
    bnb_dfs_rec_naive(items, n, idx + 1u, cap, w + items[idx].weight,
                      v + items[idx].value, best);
  }
  bnb_dfs_rec_naive(items, n, idx + 1u, cap, w, v, best);
}

void bnb_dfs_rec_fractional(const struct bb_item *items, size_t n, size_t idx,
                            uint32_t cap, uint32_t w, uint32_t v,
                            uint32_t *best) {
  if (w <= cap && v > *best)
    *best = v;
  if (idx >= n || w >= cap)
    return;
  if (bound_fractional_int(items, n, idx, cap, w, v) <= *best)
    return;
  if (w + items[idx].weight <= cap) {
    bnb_dfs_rec_fractional(items, n, idx + 1u, cap, w + items[idx].weight,
                           v + items[idx].value, best);
  }
  if (bound_fractional_int(items, n, idx + 1u, cap, w, v) > *best)
    bnb_dfs_rec_fractional(items, n, idx + 1u, cap, w, v, best);
}

uint32_t bnb_dfs_iter_stack(const struct bb_item *items, size_t n,
                            uint32_t cap) {
  struct bb_node st[64];
  size_t sp = 0;
  uint32_t best = greedy_lower_bound(items, n, cap);
  st[sp++] = (struct bb_node){0u, 0u, 0u,
                              bound_fractional_int(items, n, 0u, cap, 0u, 0u)};
  while (sp > 0u) {
    struct bb_node cur = st[--sp];
    if (cur.value > best)
      best = cur.value;
    if (cur.idx >= n || cur.bound <= best)
      continue;
    uint32_t b_ex = bound_fractional_int(items, n, cur.idx + 1u, cap,
                                         cur.weight, cur.value);
    if (b_ex > best && sp < 64u)
      st[sp++] = (struct bb_node){cur.idx + 1u, cur.weight, cur.value, b_ex};
    uint32_t nw = cur.weight + items[cur.idx].weight;
    if (nw <= cap && sp < 64u) {
      uint32_t nv = cur.value + items[cur.idx].value;
      if (nv > best)
        best = nv;
      uint32_t b_in = bound_fractional_int(items, n, cur.idx + 1u, cap, nw, nv);
      if (b_in > best)
        st[sp++] = (struct bb_node){cur.idx + 1u, nw, nv, b_in};
    }
  }
  return best;
}

uint32_t bnb_bfs_queue(const struct bb_item *items, size_t n, uint32_t cap) {
  struct bb_node q[256];
  size_t head = 0, tail = 0;
  uint32_t best = greedy_lower_bound(items, n, cap);
  q[tail++] = (struct bb_node){0u, 0u, 0u,
                               bound_fractional_int(items, n, 0u, cap, 0u, 0u)};
  while (head != tail) {
    struct bb_node cur = q[head];
    head = (head + 1u) & 255u;
    if (cur.idx >= n || cur.bound <= best)
      continue;
    uint32_t nw = cur.weight + items[cur.idx].weight;
    if (nw <= cap) {
      uint32_t nv = cur.value + items[cur.idx].value;
      if (nv > best)
        best = nv;
      uint32_t b_in = bound_fractional_int(items, n, cur.idx + 1u, cap, nw, nv);
      if (b_in > best && ((tail + 1u) & 255u) != head) {
        q[tail] = (struct bb_node){cur.idx + 1u, nw, nv, b_in};
        tail = (tail + 1u) & 255u;
      }
    }
    uint32_t b_ex = bound_fractional_int(items, n, cur.idx + 1u, cap,
                                         cur.weight, cur.value);
    if (b_ex > best && ((tail + 1u) & 255u) != head) {
      q[tail] = (struct bb_node){cur.idx + 1u, cur.weight, cur.value, b_ex};
      tail = (tail + 1u) & 255u;
    }
  }
  return best;
}

uint32_t bnb_best_first_heap(const struct bb_item *items, size_t n,
                             uint32_t cap) {
  struct bb_node heap[256];
  size_t sz = 0;
  uint32_t best = greedy_lower_bound(items, n, cap);
  heap[sz++] = (struct bb_node){0u, 0u, 0u,
                                bound_fractional_int(items, n, 0u, cap, 0u, 0u)};
  while (sz > 0u) {
    struct bb_node cur = heap[0];
    heap[0] = heap[--sz];
    size_t p = 0;
    while (p * 2u + 1u < sz) {
      size_t ch = p * 2u + 1u;
      if (ch + 1u < sz && heap[ch + 1u].bound > heap[ch].bound)
        ++ch;
      if (heap[p].bound >= heap[ch].bound)
        break;
      struct bb_node tmp = heap[p];
      heap[p] = heap[ch];
      heap[ch] = tmp;
      p = ch;
    }
    if (cur.bound <= best || cur.idx >= n)
      continue;
    for (uint32_t take = 0u; take < 2u; ++take) {
      uint32_t nw = cur.weight + (take != 0u ? items[cur.idx].weight : 0u);
      uint32_t nv = cur.value + (take != 0u ? items[cur.idx].value : 0u);
      if (nw > cap)
        continue;
      if (nv > best)
        best = nv;
      uint32_t b = bound_fractional_int(items, n, cur.idx + 1u, cap, nw, nv);
      if (b > best && sz < 256u) {
        size_t c = sz++;
        heap[c] = (struct bb_node){cur.idx + 1u, nw, nv, b};
        while (c > 0u && heap[(c - 1u) / 2u].bound < heap[c].bound) {
          struct bb_node tmp = heap[c];
          heap[c] = heap[(c - 1u) / 2u];
          heap[(c - 1u) / 2u] = tmp;
          c = (c - 1u) / 2u;
        }
      }
    }
  }
  return best;
}

uint32_t bnb_best_first_scan(const struct bb_item *items, size_t n,
                             uint32_t cap) {
  struct bb_node pool[256];
  size_t sz = 0;
  uint32_t best = greedy_lower_bound(items, n, cap);
  pool[sz++] = (struct bb_node){0u, 0u, 0u,
                                bound_fractional_int(items, n, 0u, cap, 0u, 0u)};
  while (sz > 0u) {
    size_t bi = 0;
    for (size_t i = 1; i < sz; ++i) {
      if (pool[i].bound > pool[bi].bound)
        bi = i;
    }
    struct bb_node cur = pool[bi];
    pool[bi] = pool[--sz];
    if (cur.bound <= best || cur.idx >= n)
      continue;
    uint32_t nw = cur.weight + items[cur.idx].weight;
    uint32_t nv = cur.value + items[cur.idx].value;
    if (nw <= cap && nv > best)
      best = nv;
    if (nw <= cap && sz < 256u) {
      uint32_t b = bound_fractional_int(items, n, cur.idx + 1u, cap, nw, nv);
      if (b > best)
        pool[sz++] = (struct bb_node){cur.idx + 1u, nw, nv, b};
    }
    if (sz < 256u) {
      uint32_t b = bound_fractional_int(items, n, cur.idx + 1u, cap, cur.weight,
                                        cur.value);
      if (b > best)
        pool[sz++] = (struct bb_node){cur.idx + 1u, cur.weight, cur.value, b};
    }
  }
  return best;
}

int main(int argc, char **argv) {
  const size_t n = 12;
  struct bb_item by_ratio[12];
  struct bb_item by_val[12];
  uint32_t seed = (uint32_t)argc * 23u + (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < n; ++i) {
    uint32_t w = 3u + ((seed + (uint32_t)i * 7u) % 13u);
    uint32_t v = 5u + ((seed * 3u + (uint32_t)i * 11u) % 29u);
    by_ratio[i] = (struct bb_item){w, v};
    by_val[i] = (struct bb_item){w, v};
  }
  sort_items_by_ratio(by_ratio, n);
  sort_items_by_value_desc(by_val, n);
  uint32_t pref_w[13], pref_v[13];
  pref_w[0] = 0u;
  pref_v[0] = 0u;
  for (size_t i = 0; i < n; ++i) {
    pref_w[i + 1u] = pref_w[i] + by_ratio[i].weight;
    pref_v[i + 1u] = pref_v[i] + by_ratio[i].value;
  }
  uint32_t cap = 32u + (seed & 15u);
  uint32_t b1 = bound_suffix_sum(by_ratio, n, 0u, 0u);
  uint32_t b2 = bound_fractional_int(by_ratio, n, 0u, cap, 0u, 0u);
  uint32_t b3 = bound_fractional_prefix_fast(pref_w, pref_v, by_ratio, n, 0u,
                                             cap, 0u, 0u);
  uint32_t glb = greedy_lower_bound(by_ratio, n, cap);
  uint32_t r1 = glb;
  uint32_t r2 = glb;
  bnb_dfs_rec_naive(by_val, n, 0u, cap, 0u, 0u, &r1);
  bnb_dfs_rec_fractional(by_ratio, n, 0u, cap, 0u, 0u, &r2);
  uint32_t r3 = bnb_dfs_iter_stack(by_ratio, n, cap);
  uint32_t r4 = bnb_bfs_queue(by_ratio, n, cap);
  uint32_t r5 = bnb_best_first_heap(by_ratio, n, cap);
  uint32_t r6 = bnb_best_first_scan(by_ratio, n, cap);
  uint32_t acc = b1 + b2 + b3 + glb + r1 + r2 + r3 + r4 + r5 + r6;
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
