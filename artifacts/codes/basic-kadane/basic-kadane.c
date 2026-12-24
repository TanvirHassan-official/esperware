#include <stddef.h>
#include <stdint.h>

// Variants contrast branch vs branchless (cmov & xor-mask), pointer walk
// (zero-clamp & non-empty), bounds tracking, prefix-min dual, circular wrap,
// min subarray, max product, one-skip DP, divide-conquer (scan & monoid),
// bounded deque, and 2D compressed rows.
struct dc_segment {
  int64_t total;
  int64_t prefix;
  int64_t suffix;
  int64_t best;
};

static int64_t max_i64(int64_t a, int64_t b) { return a > b ? a : b; }

static int64_t max_i64_cmov(int64_t a, int64_t b) {
  int64_t diff = b - a;
  return a + (int64_t)(b > a) * diff;
}

static int64_t max_i64_xormask(int64_t a, int64_t b) {
  uint64_t ua = (uint64_t)a;
  uint64_t ub = (uint64_t)b;
  uint64_t mask = UINT64_C(0) - (uint64_t)(b > a);
  return (int64_t)(ua ^ ((ua ^ ub) & mask));
}

int64_t kadane_classic_branch(const int32_t *values, size_t count) {
  int64_t best = 0;
  int64_t curr = 0;
  for (size_t i = 0; i < count; ++i) {
    curr += values[i];
    if (curr < 0)
      curr = 0;
    if (curr > best)
      best = curr;
  }
  return best;
}

int64_t kadane_branchless_select(const int32_t *values, size_t count) {
  int64_t best = 0;
  int64_t curr = 0;
  for (size_t i = 0; i < count; ++i) {
    curr = max_i64_cmov(0, curr + values[i]);
    best = max_i64_cmov(best, curr);
  }
  return best;
}

int64_t kadane_pointer_walk(const int32_t *values, size_t count) {
  int64_t best = 0;
  int64_t curr = 0;
  const int32_t *p = values;
  const int32_t *end = values + count;
  while (p != end) {
    curr += *p++;
    if (curr < 0)
      curr = 0;
    if (curr > best)
      best = curr;
  }
  return best;
}

int64_t kadane_non_empty_all_neg(const int32_t *values, size_t count) {
  if (count == 0u)
    return 0;
  int64_t curr = values[0];
  int64_t best = curr;
  for (size_t i = 1u; i < count; ++i) {
    int64_t v = values[i];
    curr = curr + v > v ? curr + v : v;
    if (curr > best)
      best = curr;
  }
  return best;
}

int64_t kadane_track_bounds_hash(const int32_t *values, size_t count) {
  if (count == 0u)
    return 0;
  int64_t curr = values[0];
  int64_t best = curr;
  size_t start = 0u;
  size_t best_l = 0u;
  size_t best_r = 0u;
  for (size_t i = 1u; i < count; ++i) {
    int64_t v = values[i];
    if (v > curr + v) {
      curr = v;
      start = i;
    } else {
      curr += v;
    }
    if (curr > best) {
      best = curr;
      best_l = start;
      best_r = i;
    }
  }
  return best ^ (int64_t)((best_l << 6u) | best_r);
}

int64_t kadane_prefix_min_diff(const int32_t *values, size_t count) {
  if (count == 0u)
    return 0;
  int64_t pref = 0;
  int64_t min_pref = 0;
  int64_t best = values[0];
  for (size_t i = 0; i < count; ++i) {
    pref += values[i];
    int64_t cand = pref - min_pref;
    if (cand > best)
      best = cand;
    if (pref < min_pref)
      min_pref = pref;
  }
  return best;
}

int64_t kadane_circular_wrap(const int32_t *values, size_t count) {
  if (count == 0u)
    return 0;
  int64_t total = 0;
  int64_t cur_max = values[0];
  int64_t best_max = cur_max;
  int64_t cur_min = values[0];
  int64_t best_min = cur_min;
  total += values[0];
  for (size_t i = 1u; i < count; ++i) {
    int64_t v = values[i];
    total += v;
    cur_max = cur_max + v > v ? cur_max + v : v;
    best_max = max_i64(best_max, cur_max);
    cur_min = cur_min + v < v ? cur_min + v : v;
    if (cur_min < best_min)
      best_min = cur_min;
  }
  if (best_max < 0)
    return best_max;
  return max_i64(best_max, total - best_min);
}

int64_t kadane_min_subarray(const int32_t *values, size_t count) {
  if (count == 0u)
    return 0;
  int64_t curr = values[0];
  int64_t best = curr;
  for (size_t i = 1u; i < count; ++i) {
    int64_t v = values[i];
    curr = curr + v < v ? curr + v : v;
    if (curr < best)
      best = curr;
  }
  return best;
}

int64_t kadane_at_most_one_skip(const int32_t *values, size_t count) {
  if (count == 0u)
    return 0;
  int64_t keep = values[0];
  int64_t skip = 0;
  int64_t best = keep;
  for (size_t i = 1u; i < count; ++i) {
    int64_t v = values[i];
    int64_t next_skip = max_i64(keep, skip + v);
    int64_t next_keep = max_i64(v, keep + v);
    keep = next_keep;
    skip = next_skip;
    best = max_i64(best, max_i64(keep, skip));
  }
  return best;
}

static int64_t kadane_dc_range(const int32_t *values, size_t lo, size_t hi) {
  if (lo + 1u == hi)
    return values[lo];
  size_t mid = lo + (hi - lo) / 2u;
  int64_t left_best = kadane_dc_range(values, lo, mid);
  int64_t right_best = kadane_dc_range(values, mid, hi);
  int64_t sum = 0;
  int64_t best_suf = values[mid - 1u];
  for (size_t i = mid; i > lo; --i) {
    sum += values[i - 1u];
    if (sum > best_suf)
      best_suf = sum;
  }
  sum = 0;
  int64_t best_pref = values[mid];
  for (size_t i = mid; i < hi; ++i) {
    sum += values[i];
    if (sum > best_pref)
      best_pref = sum;
  }
  return max_i64(max_i64(left_best, right_best), best_suf + best_pref);
}

int64_t kadane_divide_conquer(const int32_t *values, size_t count) {
  if (count == 0u)
    return 0;
  return kadane_dc_range(values, 0u, count);
}

int64_t kadane_bounded_length(const int32_t *values, size_t count,
                              size_t max_len) {
  int64_t pref[65];
  size_t deq[65];
  pref[0] = 0;
  for (size_t i = 0; i < count; ++i)
    pref[i + 1u] = pref[i] + values[i];
  size_t head = 0u;
  size_t tail = 0u;
  deq[tail++] = 0u;
  int64_t best = count > 0u ? values[0] : 0;
  for (size_t i = 1u; i <= count; ++i) {
    while (head < tail && i - deq[head] > max_len)
      ++head;
    int64_t cand = pref[i] - pref[deq[head]];
    if (cand > best)
      best = cand;
    while (head < tail && pref[deq[tail - 1u]] >= pref[i])
      --tail;
    deq[tail++] = i;
  }
  return best;
}

int64_t kadane_2d_compressed_rows(const int32_t *grid, size_t rows,
                                  size_t cols) {
  int64_t col_sum[16];
  int64_t best = grid[0];
  for (size_t top = 0; top < rows; ++top) {
    for (size_t c = 0; c < cols; ++c)
      col_sum[c] = 0;
    for (size_t bot = top; bot < rows; ++bot) {
      size_t base = bot * cols;
      int64_t curr = 0;
      for (size_t c = 0; c < cols; ++c) {
        col_sum[c] += grid[base + c];
        curr = c == 0u ? col_sum[c] : max_i64(col_sum[c], curr + col_sum[c]);
        if (curr > best)
          best = curr;
      }
    }
  }
  return best;
}

int64_t kadane_branchless_xormask(const int32_t *values, size_t count) {
  if (count == 0u)
    return 0;
  int64_t cur = values[0];
  int64_t best = cur;
  for (size_t i = 1u; i < count; ++i) {
    int64_t x = values[i];
    cur = max_i64_xormask(cur + x, x);
    best = max_i64_xormask(best, cur);
  }
  return best;
}

int64_t kadane_pointer_walk_non_empty(const int32_t *values, size_t count) {
  if (count == 0u)
    return 0;
  const int32_t *p = values;
  const int32_t *end = values + count;
  int64_t cur = *p++;
  int64_t best = cur;
  while (p != end) {
    int64_t x = *p++;
    cur = cur > 0 ? cur + x : x;
    if (cur > best)
      best = cur;
  }
  return best;
}

int64_t kadane_max_product(const int32_t *values, size_t count) {
  if (count == 0u)
    return 0;
  int64_t cur_max = values[0];
  int64_t cur_min = values[0];
  int64_t best = cur_max;
  for (size_t i = 1u; i < count; ++i) {
    int64_t x = values[i];
    if (x < 0) {
      int64_t tmp = cur_max;
      cur_max = cur_min;
      cur_min = tmp;
    }
    int64_t p_max = (int64_t)((uint64_t)cur_max * (uint64_t)x);
    int64_t p_min = (int64_t)((uint64_t)cur_min * (uint64_t)x);
    cur_max = max_i64(x, p_max);
    cur_min = x < p_min ? x : p_min;
    if (cur_max > best)
      best = cur_max;
  }
  return best;
}

static struct dc_segment kadane_dc_monoid_range(const int32_t *values,
                                                size_t lo, size_t hi) {
  if (lo + 1u == hi) {
    int64_t v = values[lo];
    struct dc_segment leaf = {v, v, v, v};
    return leaf;
  }
  size_t mid = lo + (hi - lo) / 2u;
  struct dc_segment l = kadane_dc_monoid_range(values, lo, mid);
  struct dc_segment r = kadane_dc_monoid_range(values, mid, hi);
  struct dc_segment out;
  out.total = l.total + r.total;
  out.prefix = max_i64(l.prefix, l.total + r.prefix);
  out.suffix = max_i64(r.suffix, r.total + l.suffix);
  out.best = max_i64(max_i64(l.best, r.best), l.suffix + r.prefix);
  return out;
}

int64_t kadane_divide_conquer_monoid(const int32_t *values, size_t count) {
  if (count == 0u)
    return 0;
  return kadane_dc_monoid_range(values, 0u, count).best;
}

int main(int argc, char **argv) {
  int32_t values[64];
  int32_t small_factors[16];
  uint32_t seed = (uint32_t)argc * 41u + (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 64u; ++i) {
    seed = seed * 1103515245u + 12345u;
    values[i] = (int32_t)((seed >> 16u) & 127u) - 64;
  }
  for (size_t i = 0; i < 16u; ++i) {
    seed = seed * 1103515245u + 12345u;
    small_factors[i] = (int32_t)((seed >> 16u) % 5u) - 2;
  }
  int64_t acc = 0;
  acc += kadane_classic_branch(values, 64u);
  acc += kadane_branchless_select(values, 64u);
  acc += kadane_pointer_walk(values, 64u);
  acc += kadane_non_empty_all_neg(values, 64u);
  acc += kadane_track_bounds_hash(values, 64u);
  acc += kadane_prefix_min_diff(values, 64u);
  acc += kadane_circular_wrap(values, 64u);
  acc += kadane_min_subarray(values, 64u);
  acc += kadane_at_most_one_skip(values, 64u);
  acc += kadane_divide_conquer(values, 64u);
  acc += kadane_bounded_length(values, 64u, 10u);
  acc += kadane_2d_compressed_rows(values, 8u, 8u);
  acc += kadane_branchless_xormask(values, 64u);
  acc += kadane_pointer_walk_non_empty(values, 64u);
  acc += kadane_max_product(small_factors, 16u);
  acc += kadane_divide_conquer_monoid(values, 64u);
  uint64_t bits = (uint64_t)acc + (uint64_t)(argv[0][0] == 0);
  return (int)(bits & 0x7fu);
}
