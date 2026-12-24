#include <stddef.h>
#include <stdint.h>

typedef struct {
  int32_t lo;
  int32_t hi;
  int32_t max_hi;
  int32_t left;
  int32_t right;
} IntervalNode;

typedef struct {
  int32_t lo[64];
  int32_t hi[64];
  int32_t max_hi[64];
  int32_t left[64];
  int32_t right[64];
} IntervalSoa;

// Pool nodes use -1 as sentinel; variants contrast AoS vs SoA and pruning.
int interval_overlap_closed(int32_t a_lo, int32_t a_hi, int32_t b_lo,
                            int32_t b_hi) {
  if (a_lo > b_hi)
    return 0;
  if (b_lo > a_hi)
    return 0;
  return 1;
}

int interval_overlap_half_open(int32_t a_lo, int32_t a_hi, int32_t b_lo,
                               int32_t b_hi) {
  return (a_lo < b_hi) & (b_lo < a_hi);
}

int32_t interval_insert_iterative(IntervalNode *pool, int32_t root,
                                  int32_t idx) {
  pool[idx].max_hi = pool[idx].hi;
  pool[idx].left = -1;
  pool[idx].right = -1;
  if (root < 0)
    return idx;
  int32_t cur = root;
  for (;;) {
    if (pool[idx].hi > pool[cur].max_hi)
      pool[cur].max_hi = pool[idx].hi;
    if (pool[idx].lo < pool[cur].lo) {
      if (pool[cur].left < 0) {
        pool[cur].left = idx;
        return root;
      }
      cur = pool[cur].left;
    } else {
      if (pool[cur].right < 0) {
        pool[cur].right = idx;
        return root;
      }
      cur = pool[cur].right;
    }
  }
}

int32_t interval_build_balanced_recursive(IntervalNode *pool,
                                          const int32_t *order, int32_t lo,
                                          int32_t hi) {
  if (lo > hi)
    return -1;
  int32_t mid = lo + ((hi - lo) >> 1);
  int32_t idx = order[mid];
  int32_t lchild = interval_build_balanced_recursive(pool, order, lo, mid - 1);
  int32_t rchild = interval_build_balanced_recursive(pool, order, mid + 1, hi);
  pool[idx].left = lchild;
  pool[idx].right = rchild;
  int32_t m = pool[idx].hi;
  if (lchild >= 0 && pool[lchild].max_hi > m)
    m = pool[lchild].max_hi;
  if (rchild >= 0 && pool[rchild].max_hi > m)
    m = pool[rchild].max_hi;
  pool[idx].max_hi = m;
  return idx;
}

int32_t interval_refresh_max_recursive(IntervalNode *pool, int32_t idx) {
  if (idx < 0)
    return INT32_MIN;
  int32_t lm = interval_refresh_max_recursive(pool, pool[idx].left);
  int32_t rm = interval_refresh_max_recursive(pool, pool[idx].right);
  int32_t m = pool[idx].hi;
  if (lm > m)
    m = lm;
  if (rm > m)
    m = rm;
  pool[idx].max_hi = m;
  return m;
}

int32_t interval_find_first_recursive(const IntervalNode *pool, int32_t idx,
                                      int32_t qlo, int32_t qhi) {
  if (idx < 0 || pool[idx].max_hi < qlo)
    return -1;
  if (interval_overlap_closed(pool[idx].lo, pool[idx].hi, qlo, qhi))
    return idx;
  int32_t hit = interval_find_first_recursive(pool, pool[idx].left, qlo, qhi);
  if (hit >= 0)
    return hit;
  return interval_find_first_recursive(pool, pool[idx].right, qlo, qhi);
}

int32_t interval_find_first_iterative(const IntervalNode *pool, int32_t root,
                                      int32_t qlo, int32_t qhi) {
  int32_t cur = root;
  while (cur >= 0) {
    if (interval_overlap_closed(pool[cur].lo, pool[cur].hi, qlo, qhi))
      return cur;
    int32_t left = pool[cur].left;
    if (left >= 0 && pool[left].max_hi >= qlo)
      cur = left;
    else
      cur = pool[cur].right;
  }
  return -1;
}

uint32_t interval_count_overlaps_stack(const IntervalNode *pool, int32_t root,
                                       int32_t qlo, int32_t qhi) {
  if (root < 0)
    return 0;
  int32_t stack[64];
  size_t top = 0;
  stack[top++] = root;
  uint32_t count = 0;
  while (top > 0) {
    int32_t cur = stack[--top];
    if (pool[cur].max_hi < qlo)
      continue;
    if (interval_overlap_closed(pool[cur].lo, pool[cur].hi, qlo, qhi))
      ++count;
    if (pool[cur].left >= 0 && pool[pool[cur].left].max_hi >= qlo && top < 64)
      stack[top++] = pool[cur].left;
    if (pool[cur].right >= 0 && pool[cur].lo <= qhi && top < 64)
      stack[top++] = pool[cur].right;
  }
  return count;
}

uint32_t interval_count_overlaps_soa(const IntervalSoa *soa, int32_t root,
                                     int32_t qlo, int32_t qhi) {
  if (root < 0)
    return 0;
  int32_t stack[64];
  size_t top = 0;
  stack[top++] = root;
  uint32_t count = 0;
  while (top > 0) {
    int32_t cur = stack[--top];
    if (soa->max_hi[cur] < qlo)
      continue;
    if (interval_overlap_half_open(soa->lo[cur], soa->hi[cur], qlo, qhi))
      ++count;
    int32_t lc = soa->left[cur];
    int32_t rc = soa->right[cur];
    if (lc >= 0 && soa->max_hi[lc] >= qlo && top < 64)
      stack[top++] = lc;
    if (rc >= 0 && soa->lo[cur] < qhi && top < 64)
      stack[top++] = rc;
  }
  return count;
}

uint32_t interval_stab_point_count(const IntervalNode *pool, int32_t root,
                                   int32_t pt) {
  if (root < 0)
    return 0;
  int32_t stack[64];
  size_t top = 0;
  stack[top++] = root;
  uint32_t count = 0;
  while (top > 0) {
    int32_t cur = stack[--top];
    if (pool[cur].max_hi < pt)
      continue;
    if (pool[cur].lo <= pt && pt <= pool[cur].hi)
      ++count;
    if (pool[cur].left >= 0 && pool[pool[cur].left].max_hi >= pt && top < 64)
      stack[top++] = pool[cur].left;
    if (pool[cur].right >= 0 && pool[cur].lo <= pt && top < 64)
      stack[top++] = pool[cur].right;
  }
  return count;
}

uint64_t interval_widest_overlap_scan(const int32_t *lo, const int32_t *hi,
                                      size_t n, int32_t qlo, int32_t qhi) {
  uint64_t best = 0;
  for (size_t i = 0; i < n; ++i) {
    if (interval_overlap_closed(lo[i], hi[i], qlo, qhi)) {
      int64_t span = (int64_t)hi[i] - (int64_t)lo[i];
      if (span >= 0 && (uint64_t)span > best)
        best = (uint64_t)span;
    }
  }
  return best;
}

int32_t interval_earliest_hi_overlap(const IntervalNode *pool, int32_t root,
                                     int32_t qlo, int32_t qhi) {
  if (root < 0)
    return INT32_MAX;
  int32_t stack[64];
  size_t top = 0;
  stack[top++] = root;
  int32_t best = INT32_MAX;
  while (top > 0) {
    int32_t cur = stack[--top];
    if (pool[cur].max_hi < qlo)
      continue;
    if (interval_overlap_closed(pool[cur].lo, pool[cur].hi, qlo, qhi) &&
        pool[cur].hi < best)
      best = pool[cur].hi;
    if (pool[cur].left >= 0 && pool[pool[cur].left].max_hi >= qlo && top < 64)
      stack[top++] = pool[cur].left;
    if (pool[cur].right >= 0 && pool[cur].lo <= qhi && top < 64)
      stack[top++] = pool[cur].right;
  }
  return best;
}

int main(int argc, char **argv) {
  enum { N = 32 };
  IntervalNode iter_pool[N];
  IntervalNode bal_pool[N];
  IntervalSoa soa;
  int32_t order[N];
  int32_t raw_lo[N];
  int32_t raw_hi[N];

  uint32_t seed = (uint32_t)(argc > 0 ? argc : 1);
  if (argv[0][0])
    seed += (uint32_t)(unsigned char)argv[0][0];

  int32_t iter_root = -1;
  for (int32_t i = 0; i < N; ++i) {
    int32_t lo = (int32_t)(((uint32_t)i * 7u + seed * 3u) & 0x3fu);
    int32_t len = (int32_t)(((uint32_t)i * 5u + seed) & 0x0fu) + 1;
    raw_lo[i] = lo;
    raw_hi[i] = lo + len;
    iter_pool[i].lo = lo;
    iter_pool[i].hi = lo + len;
    iter_root = interval_insert_iterative(iter_pool, iter_root, i);

    int32_t sorted_lo = i * 3 + (int32_t)(seed & 3u);
    bal_pool[i].lo = sorted_lo;
    bal_pool[i].hi = sorted_lo + len;
    order[i] = i;
  }

  int32_t bal_root =
      interval_build_balanced_recursive(bal_pool, order, 0, N - 1);
  int32_t refreshed = interval_refresh_max_recursive(bal_pool, bal_root);

  for (int32_t i = 0; i < N; ++i) {
    soa.lo[i] = bal_pool[i].lo;
    soa.hi[i] = bal_pool[i].hi;
    soa.max_hi[i] = bal_pool[i].max_hi;
    soa.left[i] = bal_pool[i].left;
    soa.right[i] = bal_pool[i].right;
  }

  int32_t qlo = (int32_t)(seed & 0x1fu) + 5;
  int32_t qhi = qlo + 14;
  int32_t pt = qlo + 6;

  uint64_t acc = (uint64_t)(uint32_t)refreshed;
  acc += (uint64_t)(uint32_t)(interval_find_first_recursive(iter_pool,
                                                            iter_root, qlo, qhi) +
                              1);
  acc += (uint64_t)(uint32_t)(interval_find_first_iterative(bal_pool, bal_root,
                                                            qlo, qhi) +
                              1);
  acc += interval_count_overlaps_stack(iter_pool, iter_root, qlo, qhi);
  acc += interval_count_overlaps_soa(&soa, bal_root, qlo, qhi);
  acc += interval_stab_point_count(bal_pool, bal_root, pt);
  acc += interval_widest_overlap_scan(raw_lo, raw_hi, N, qlo, qhi);
  acc += (uint64_t)(uint32_t)(interval_earliest_hi_overlap(bal_pool, bal_root,
                                                           qlo, qhi) &
                              0xff);

  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
