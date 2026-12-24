#include <stddef.h>
#include <stdint.h>

typedef struct {
  uint32_t key;
  int32_t first_child;
  int32_t next_sibling;
  uint32_t edge_dist;
} BkNode;

typedef struct {
  uint16_t key;
  int32_t child[17];
} BkTableNode;

// Contrasts metric kernels, sibling-list vs dense child tables, and stack vs recursive queries.
uint32_t metric_hamming_loop(uint32_t a, uint32_t b) {
  uint32_t x = a ^ b;
  uint32_t d = 0;
  while (x != 0u) {
    d += x & 1u;
    x >>= 1u;
  }
  return d;
}

uint32_t metric_hamming_kernighan(uint32_t a, uint32_t b) {
  uint32_t x = a ^ b;
  uint32_t d = 0;
  while (x != 0u) {
    x &= x - 1u;
    ++d;
  }
  return d;
}

uint32_t metric_hamming_swar(uint32_t a, uint32_t b) {
  uint32_t x = a ^ b;
  x -= (x >> 1u) & 0x55555555u;
  x = (x & 0x33333333u) + ((x >> 2u) & 0x33333333u);
  x = (x + (x >> 4u)) & 0x0f0f0f0fu;
  return (x * 0x01010101u) >> 24u;
}

uint32_t metric_abs_diff_clamped(uint32_t a, uint32_t b, uint32_t cap) {
  uint32_t d = a > b ? a - b : b - a;
  return d < cap ? d : cap;
}

int32_t bk_insert_sibling(BkNode *nodes, size_t *count, size_t cap,
                          uint32_t key) {
  if (*count == 0u) {
    if (cap == 0u)
      return -1;
    nodes[0] = (BkNode){key, -1, -1, 0u};
    *count = 1u;
    return 0;
  }
  int32_t cur = 0;
  for (;;) {
    uint32_t d = metric_hamming_swar(nodes[cur].key, key);
    if (d == 0u)
      return cur;
    int32_t child = nodes[cur].first_child;
    while (child != -1 && nodes[child].edge_dist != d)
      child = nodes[child].next_sibling;
    if (child != -1) {
      cur = child;
      continue;
    }
    if (*count >= cap)
      return -1;
    int32_t idx = (int32_t)(*count)++;
    nodes[idx] = (BkNode){key, -1, nodes[cur].first_child, d};
    nodes[cur].first_child = idx;
    return idx;
  }
}

int32_t bk_insert_recursive(BkNode *nodes, size_t *count, size_t cap,
                            int32_t node_idx, uint32_t key) {
  if (*count == 0u) {
    if (cap == 0u)
      return -1;
    nodes[0] = (BkNode){key, -1, -1, 0u};
    *count = 1u;
    return 0;
  }
  uint32_t d = metric_hamming_kernighan(nodes[node_idx].key, key);
  if (d == 0u)
    return node_idx;
  int32_t child = nodes[node_idx].first_child;
  while (child != -1) {
    if (nodes[child].edge_dist == d)
      return bk_insert_recursive(nodes, count, cap, child, key);
    child = nodes[child].next_sibling;
  }
  if (*count >= cap)
    return -1;
  int32_t idx = (int32_t)(*count)++;
  nodes[idx] = (BkNode){key, -1, nodes[node_idx].first_child, d};
  nodes[node_idx].first_child = idx;
  return idx;
}

int32_t bk_insert_table(BkTableNode *nodes, size_t *count, size_t cap,
                        uint16_t key) {
  if (*count == 0u) {
    if (cap == 0u)
      return -1;
    nodes[0].key = key;
    for (size_t i = 0; i < 17u; ++i)
      nodes[0].child[i] = -1;
    *count = 1u;
    return 0;
  }
  int32_t cur = 0;
  for (;;) {
    uint32_t d = metric_hamming_swar(nodes[cur].key, key);
    if (d == 0u)
      return cur;
    int32_t next = nodes[cur].child[d];
    if (next != -1) {
      cur = next;
      continue;
    }
    if (*count >= cap)
      return -1;
    int32_t idx = (int32_t)(*count)++;
    nodes[idx].key = key;
    for (size_t i = 0; i < 17u; ++i)
      nodes[idx].child[i] = -1;
    nodes[cur].child[d] = idx;
    return idx;
  }
}

int32_t bk_find_exact_sibling(const BkNode *nodes, size_t count, uint32_t key) {
  if (count == 0u)
    return -1;
  int32_t cur = 0;
  while (cur != -1) {
    uint32_t d = metric_hamming_loop(nodes[cur].key, key);
    if (d == 0u)
      return cur;
    int32_t child = nodes[cur].first_child;
    while (child != -1 && nodes[child].edge_dist != d)
      child = nodes[child].next_sibling;
    cur = child;
  }
  return -1;
}

uint32_t bk_range_count_stack(const BkNode *nodes, size_t count, uint32_t query,
                              uint32_t radius) {
  if (count == 0u)
    return 0u;
  int32_t stack[64];
  size_t top = 0u;
  stack[top++] = 0;
  uint32_t hits = 0u;
  while (top > 0u) {
    int32_t cur = stack[--top];
    uint32_t d = metric_hamming_swar(nodes[cur].key, query);
    if (d <= radius)
      ++hits;
    uint32_t lo = d > radius ? d - radius : 0u;
    uint32_t hi = d + radius;
    for (int32_t c = nodes[cur].first_child; c != -1;
         c = nodes[c].next_sibling) {
      if (nodes[c].edge_dist >= lo && nodes[c].edge_dist <= hi && top < 64u)
        stack[top++] = c;
    }
  }
  return hits;
}

uint32_t bk_range_count_recursive(const BkNode *nodes, int32_t node_idx,
                                  uint32_t query, uint32_t radius) {
  if (node_idx < 0)
    return 0u;
  uint32_t d = metric_hamming_kernighan(nodes[node_idx].key, query);
  uint32_t hits = d <= radius ? 1u : 0u;
  uint32_t lo = d > radius ? d - radius : 0u;
  uint32_t hi = d + radius;
  for (int32_t c = nodes[node_idx].first_child; c != -1;
       c = nodes[c].next_sibling) {
    if (nodes[c].edge_dist >= lo && nodes[c].edge_dist <= hi)
      hits += bk_range_count_recursive(nodes, c, query, radius);
  }
  return hits;
}

uint32_t bk_range_count_table(const BkTableNode *nodes, size_t count,
                              uint16_t query, uint32_t radius) {
  if (count == 0u)
    return 0u;
  int32_t stack[64];
  size_t top = 0u;
  stack[top++] = 0;
  uint32_t hits = 0u;
  while (top > 0u) {
    int32_t cur = stack[--top];
    uint32_t d = metric_hamming_swar(nodes[cur].key, query);
    if (d <= radius)
      ++hits;
    uint32_t lo = d > radius ? d - radius : 1u;
    if (lo == 0u)
      lo = 1u;
    uint32_t hi = d + radius;
    if (hi > 16u)
      hi = 16u;
    for (uint32_t e = lo; e <= hi; ++e) {
      int32_t child = nodes[cur].child[e];
      if (child != -1 && top < 64u)
        stack[top++] = child;
    }
  }
  return hits;
}

uint32_t bk_range_linear_scan(const uint32_t *keys, size_t count,
                              uint32_t query, uint32_t radius) {
  uint32_t hits = 0u;
  for (size_t i = 0; i < count; ++i) {
    if (metric_hamming_swar(keys[i], query) <= radius)
      ++hits;
  }
  return hits;
}

uint32_t bk_nearest_bounded_stack(const BkNode *nodes, size_t count,
                                  uint32_t query, uint32_t max_radius) {
  if (count == 0u)
    return max_radius + 1u;
  int32_t stack[64];
  size_t top = 0u;
  stack[top++] = 0;
  uint32_t best = max_radius;
  while (top > 0u) {
    int32_t cur = stack[--top];
    uint32_t d = metric_hamming_swar(nodes[cur].key, query);
    if (d < best)
      best = d;
    uint32_t lo = d > best ? d - best : 0u;
    uint32_t hi = d + best;
    for (int32_t c = nodes[cur].first_child; c != -1;
         c = nodes[c].next_sibling) {
      if (nodes[c].edge_dist >= lo && nodes[c].edge_dist <= hi && top < 64u)
        stack[top++] = c;
    }
  }
  return best;
}

int main(int argc, char **argv) {
  enum { N = 48 };
  uint32_t keys[N];
  uint32_t seed = (uint32_t)argc * 0x9e3779b1u + (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < N; ++i) {
    seed = seed * 1664525u + 1013904223u;
    keys[i] = (seed >> 16u) & 0xffffu;
  }

  BkNode sib_iter[N];
  BkNode sib_rec[N];
  BkTableNode tbl[N];
  size_t c_iter = 0u;
  size_t c_rec = 0u;
  size_t c_tbl = 0u;
  uint32_t acc = 0u;
  for (size_t i = 0; i < N; ++i) {
    acc += (uint32_t)bk_insert_sibling(sib_iter, &c_iter, N, keys[i]);
    acc += (uint32_t)bk_insert_recursive(sib_rec, &c_rec, N, 0, keys[i]);
    acc += (uint32_t)bk_insert_table(tbl, &c_tbl, N, (uint16_t)keys[i]);
  }

  uint32_t query = keys[argc % N] ^ 0x00f0u;
  uint32_t radius = 4u + ((uint32_t)argc & 3u);
  acc += metric_hamming_loop(keys[0], query);
  acc += metric_hamming_kernighan(keys[1], query);
  acc += metric_hamming_swar(keys[2], query);
  acc += metric_abs_diff_clamped(keys[3], query, 127u);
  acc += (uint32_t)(bk_find_exact_sibling(sib_iter, c_iter, keys[N / 2]) + 1);
  acc += bk_range_count_stack(sib_iter, c_iter, query, radius);
  acc += bk_range_count_recursive(sib_rec, 0, query, radius);
  acc += bk_range_count_table(tbl, c_tbl, (uint16_t)query, radius);
  acc += bk_range_linear_scan(keys, N, query, radius);
  acc += bk_nearest_bounded_stack(sib_iter, c_iter, query, 16u);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
