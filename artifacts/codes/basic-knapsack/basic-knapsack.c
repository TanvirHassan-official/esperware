#include <stddef.h>
#include <stdint.h>

// Variants contrast 2D vs 1D rolling layouts, pull vs push, SoA vs AoS,
// branchless select, pointer walk, value-indexed, memoized, unbounded, bounded.
struct item_aos {
  uint32_t weight;
  uint32_t value;
};

static uint32_t max_u32(uint32_t a, uint32_t b) { return a > b ? a : b; }

static uint32_t max_u32_branchless(uint32_t a, uint32_t b) {
  uint32_t mask = 0u - (uint32_t)(b > a);
  return a ^ ((a ^ b) & mask);
}

uint32_t knapsack_01_table_2d(const struct item_aos *items, size_t count,
                              size_t cap) {
  uint32_t dp[33 * 65];
  size_t stride = cap + 1u;
  for (size_t w = 0; w <= cap; ++w)
    dp[w] = 0u;
  for (size_t i = 0; i < count; ++i) {
    uint32_t wt = items[i].weight;
    uint32_t val = items[i].value;
    size_t prev = i * stride;
    size_t curr = (i + 1u) * stride;
    for (size_t w = 0; w <= cap; ++w) {
      uint32_t skip = dp[prev + w];
      if (wt <= w) {
        uint32_t take = dp[prev + (w - wt)] + val;
        dp[curr + w] = take > skip ? take : skip;
      } else {
        dp[curr + w] = skip;
      }
    }
  }
  return dp[count * stride + cap];
}

uint32_t knapsack_01_rolling_reverse(const struct item_aos *items, size_t count,
                                     size_t cap) {
  uint32_t dp[65];
  for (size_t w = 0; w <= cap; ++w)
    dp[w] = 0u;
  for (size_t i = 0; i < count; ++i) {
    uint32_t wt = items[i].weight;
    uint32_t val = items[i].value;
    for (size_t w = cap; w >= wt; --w) {
      uint32_t cand = dp[w - wt] + val;
      if (cand > dp[w])
        dp[w] = cand;
      if (w == 0u)
        break;
    }
  }
  return dp[cap];
}

uint32_t knapsack_01_rolling_two_row(const struct item_aos *items, size_t count,
                                     size_t cap) {
  uint32_t buf_a[65];
  uint32_t buf_b[65];
  uint32_t *prev = buf_a;
  uint32_t *curr = buf_b;
  for (size_t w = 0; w <= cap; ++w)
    prev[w] = 0u;
  for (size_t i = 0; i < count; ++i) {
    uint32_t wt = items[i].weight;
    uint32_t val = items[i].value;
    for (size_t w = 0; w <= cap; ++w) {
      uint32_t best = prev[w];
      if (wt <= w)
        best = max_u32(best, prev[w - wt] + val);
      curr[w] = best;
    }
    uint32_t *tmp = prev;
    prev = curr;
    curr = tmp;
  }
  return prev[cap];
}

uint32_t knapsack_01_branchless_select(const struct item_aos *items,
                                       size_t count, size_t cap) {
  uint32_t dp[65];
  for (size_t w = 0; w <= cap; ++w)
    dp[w] = 0u;
  for (size_t i = 0; i < count; ++i) {
    uint32_t wt = items[i].weight;
    uint32_t val = items[i].value;
    for (size_t w = cap; w >= wt; --w) {
      dp[w] = max_u32_branchless(dp[w], dp[w - wt] + val);
      if (w == 0u)
        break;
    }
  }
  return dp[cap];
}

uint32_t knapsack_01_pointer_walk(const struct item_aos *items, size_t count,
                                  size_t cap) {
  uint32_t dp[65];
  for (size_t w = 0; w <= cap; ++w)
    dp[w] = 0u;
  for (size_t i = 0; i < count; ++i) {
    size_t wt = items[i].weight;
    uint32_t val = items[i].value;
    if (wt > cap)
      continue;
    uint32_t *dst = dp + cap;
    const uint32_t *stop = dp + wt;
    while (dst >= stop) {
      uint32_t cand = *(dst - wt) + val;
      if (cand > *dst)
        *dst = cand;
      if (dst == dp)
        break;
      --dst;
    }
  }
  return dp[cap];
}

uint32_t knapsack_01_soa_reverse(const uint32_t *weights,
                                 const uint32_t *values, size_t count,
                                 size_t cap) {
  uint32_t dp[65];
  for (size_t w = 0; w <= cap; ++w)
    dp[w] = 0u;
  for (size_t i = 0; i < count; ++i) {
    uint32_t wt = weights[i];
    uint32_t val = values[i];
    for (size_t w = cap; w >= wt; --w) {
      uint32_t cand = dp[w - wt] + val;
      if (cand > dp[w])
        dp[w] = cand;
      if (w == 0u)
        break;
    }
  }
  return dp[cap];
}

uint32_t knapsack_01_push_forward(const struct item_aos *items, size_t count,
                                  size_t cap) {
  uint32_t buf_a[65];
  uint32_t buf_b[65];
  uint32_t *curr = buf_a;
  uint32_t *next = buf_b;
  for (size_t w = 0; w <= cap; ++w)
    curr[w] = 0u;
  for (size_t i = 0; i < count; ++i) {
    uint32_t wt = items[i].weight;
    uint32_t val = items[i].value;
    for (size_t w = 0; w <= cap; ++w)
      next[w] = curr[w];
    for (size_t w = 0; w + wt <= cap; ++w) {
      uint32_t cand = curr[w] + val;
      if (cand > next[w + wt])
        next[w + wt] = cand;
    }
    uint32_t *tmp = curr;
    curr = next;
    next = tmp;
  }
  return curr[cap];
}

uint32_t knapsack_01_reconstruct_mask(const struct item_aos *items,
                                      size_t count, size_t cap) {
  uint32_t dp[33 * 65];
  size_t stride = cap + 1u;
  for (size_t w = 0; w <= cap; ++w)
    dp[w] = 0u;
  for (size_t i = 0; i < count; ++i) {
    uint32_t wt = items[i].weight;
    uint32_t val = items[i].value;
    for (size_t w = 0; w <= cap; ++w) {
      uint32_t best = dp[i * stride + w];
      if (wt <= w)
        best = max_u32(best, dp[i * stride + (w - wt)] + val);
      dp[(i + 1u) * stride + w] = best;
    }
  }
  uint32_t mask = 0u;
  size_t rem = cap;
  for (size_t i = count; i > 0u; --i) {
    if (dp[i * stride + rem] != dp[(i - 1u) * stride + rem]) {
      mask |= 1u << ((i - 1u) & 31u);
      rem -= items[i - 1u].weight;
    }
  }
  return dp[count * stride + cap] ^ mask;
}

uint32_t knapsack_01_value_indexed(const struct item_aos *items, size_t count,
                                   uint32_t cap) {
  const uint32_t inf = UINT32_MAX / 2u;
  uint32_t min_wt[257];
  size_t max_val = 0u;
  for (size_t i = 0; i < count; ++i)
    max_val += items[i].value;
  if (max_val > 256u)
    max_val = 256u;
  min_wt[0] = 0u;
  for (size_t v = 1u; v <= max_val; ++v)
    min_wt[v] = inf;
  for (size_t i = 0; i < count; ++i) {
    uint32_t wt = items[i].weight;
    uint32_t val = items[i].value;
    for (size_t v = max_val; v >= val; --v) {
      uint32_t cand = min_wt[v - val] + wt;
      if (cand < min_wt[v])
        min_wt[v] = cand;
      if (v == 0u)
        break;
    }
  }
  for (size_t v = max_val; v > 0u; --v) {
    if (min_wt[v] <= cap)
      return (uint32_t)v;
  }
  return 0u;
}

static uint32_t knapsack_memo_step(const struct item_aos *items, size_t i,
                                   size_t w, size_t stride, uint32_t *memo) {
  if (i == 0u || w == 0u)
    return 0u;
  uint32_t *cell = &memo[i * stride + w];
  if (*cell != UINT32_MAX)
    return *cell;
  uint32_t best = knapsack_memo_step(items, i - 1u, w, stride, memo);
  uint32_t wt = items[i - 1u].weight;
  if (wt <= w) {
    uint32_t take = knapsack_memo_step(items, i - 1u, w - wt, stride, memo) +
                    items[i - 1u].value;
    if (take > best)
      best = take;
  }
  *cell = best;
  return best;
}

uint32_t knapsack_01_memo_recursive(const struct item_aos *items, size_t count,
                                    size_t cap) {
  uint32_t memo[33 * 65];
  size_t stride = cap + 1u;
  for (size_t i = 0; i < (count + 1u) * stride; ++i)
    memo[i] = UINT32_MAX;
  return knapsack_memo_step(items, count, cap, stride, memo);
}

uint32_t knapsack_unbounded_forward(const struct item_aos *items, size_t count,
                                    size_t cap) {
  uint32_t dp[65];
  for (size_t w = 0; w <= cap; ++w)
    dp[w] = 0u;
  for (size_t i = 0; i < count; ++i) {
    uint32_t wt = items[i].weight;
    uint32_t val = items[i].value;
    if (wt == 0u)
      continue;
    for (size_t w = wt; w <= cap; ++w) {
      uint32_t cand = dp[w - wt] + val;
      if (cand > dp[w])
        dp[w] = cand;
    }
  }
  return dp[cap];
}

uint32_t knapsack_bounded_binary_split(const struct item_aos *items,
                                       const uint32_t *limits, size_t count,
                                       size_t cap) {
  uint32_t dp[65];
  for (size_t w = 0; w <= cap; ++w)
    dp[w] = 0u;
  for (size_t i = 0; i < count; ++i) {
    uint32_t rem = limits[i];
    uint32_t step = 1u;
    while (rem > 0u) {
      uint32_t take_cnt = rem < step ? rem : step;
      uint32_t wt = items[i].weight * take_cnt;
      uint32_t val = items[i].value * take_cnt;
      for (size_t w = cap; w >= wt; --w) {
        uint32_t cand = dp[w - wt] + val;
        if (cand > dp[w])
          dp[w] = cand;
        if (w == 0u)
          break;
      }
      rem -= take_cnt;
      step <<= 1u;
    }
  }
  return dp[cap];
}

int main(int argc, char **argv) {
  struct item_aos items[16];
  uint32_t weights[16];
  uint32_t values[16];
  uint32_t limits[16];
  uint32_t seed = (uint32_t)argc * 13u + (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 16u; ++i) {
    seed = seed * 1103515245u + 12345u;
    uint32_t wt = 1u + ((seed >> 16u) & 11u);
    uint32_t val = 1u + ((seed >> 8u) & 15u);
    items[i].weight = wt;
    items[i].value = val;
    weights[i] = wt;
    values[i] = val;
    limits[i] = 1u + ((seed >> 4u) & 3u);
  }
  size_t cap = 48u;
  uint32_t acc = 0u;
  acc += knapsack_01_table_2d(items, 16u, cap);
  acc += knapsack_01_rolling_reverse(items, 16u, cap);
  acc += knapsack_01_rolling_two_row(items, 16u, cap);
  acc += knapsack_01_branchless_select(items, 16u, cap);
  acc += knapsack_01_pointer_walk(items, 16u, cap);
  acc += knapsack_01_soa_reverse(weights, values, 16u, cap);
  acc += knapsack_01_push_forward(items, 16u, cap);
  acc += knapsack_01_reconstruct_mask(items, 16u, cap);
  acc += knapsack_01_value_indexed(items, 16u, (uint32_t)cap);
  acc += knapsack_01_memo_recursive(items, 16u, cap);
  acc += knapsack_unbounded_forward(items, 16u, cap);
  acc += knapsack_bounded_binary_split(items, limits, 16u, cap);
  return (int)((acc + (uint32_t)(argv[0][0] == 0)) & 0x7fu);
}
