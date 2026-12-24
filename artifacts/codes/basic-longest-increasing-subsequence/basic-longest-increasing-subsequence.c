#include <stddef.h>
#include <stdint.h>

// Variants contrast O(n^2) pull/push/branchless/pointer DP, patience sorting
// with branchy vs branchless binary search, Fenwick prefix-max, LDS, bitonic.
uint32_t lis_dp_pull_n2(const int32_t *values, size_t n) {
  uint32_t dp[64];
  uint32_t best = 0u;
  for (size_t i = 0; i < n; ++i) {
    uint32_t len = 1u;
    int32_t vi = values[i];
    for (size_t j = 0; j < i; ++j) {
      if (values[j] < vi && dp[j] + 1u > len)
        len = dp[j] + 1u;
    }
    dp[i] = len;
    if (len > best)
      best = len;
  }
  return best;
}

uint32_t lis_dp_push_n2(const int32_t *values, size_t n) {
  uint32_t dp[64];
  for (size_t i = 0; i < n; ++i)
    dp[i] = 1u;
  uint32_t best = 0u;
  for (size_t i = 0; i < n; ++i) {
    uint32_t next_len = dp[i] + 1u;
    int32_t vi = values[i];
    if (dp[i] > best)
      best = dp[i];
    for (size_t j = i + 1u; j < n; ++j) {
      if (values[j] > vi && next_len > dp[j])
        dp[j] = next_len;
    }
  }
  return best;
}

uint32_t lis_dp_branchless_n2(const int32_t *values, size_t n) {
  uint32_t dp[64];
  uint32_t best = 0u;
  for (size_t i = 0; i < n; ++i) {
    uint32_t len = 1u;
    int32_t vi = values[i];
    for (size_t j = 0; j < i; ++j) {
      uint32_t cand = dp[j] + 1u;
      uint32_t mask = 0u - (uint32_t)(values[j] < vi && cand > len);
      len ^= (len ^ cand) & mask;
    }
    dp[i] = len;
    uint32_t bmask = 0u - (uint32_t)(len > best);
    best ^= (best ^ len) & bmask;
  }
  return best;
}

uint32_t lis_dp_pointer_n2(const int32_t *values, size_t n) {
  uint32_t dp[64];
  uint32_t best = 0u;
  for (size_t i = 0; i < n; ++i) {
    uint32_t len = 1u;
    int32_t vi = values[i];
    const int32_t *vp = values;
    const uint32_t *dp_p = dp;
    const uint32_t *end = dp + i;
    while (dp_p != end) {
      if (*vp < vi && *dp_p + 1u > len)
        len = *dp_p + 1u;
      ++vp;
      ++dp_p;
    }
    dp[i] = len;
    if (len > best)
      best = len;
  }
  return best;
}

uint32_t lis_patience_binary_search(const int32_t *values, size_t n) {
  int32_t tails[64];
  size_t len = 0u;
  for (size_t i = 0; i < n; ++i) {
    int32_t x = values[i];
    size_t lo = 0u;
    size_t hi = len;
    while (lo < hi) {
      size_t mid = lo + (hi - lo) / 2u;
      if (tails[mid] < x)
        lo = mid + 1u;
      else
        hi = mid;
    }
    tails[lo] = x;
    if (lo == len)
      ++len;
  }
  return (uint32_t)len;
}

uint32_t lis_patience_branchless_bsearch(const int32_t *values, size_t n) {
  int32_t tails[64];
  size_t len = 0u;
  for (size_t i = 0; i < n; ++i) {
    int32_t x = values[i];
    size_t base = 0u;
    size_t rem = len;
    while (rem > 1u) {
      size_t half = rem / 2u;
      base += (size_t)(tails[base + half] < x) * half;
      rem -= half;
    }
    size_t pos = base + (size_t)(rem > 0u && tails[base] < x);
    tails[pos] = x;
    len += (size_t)(pos == len);
  }
  return (uint32_t)len;
}

uint32_t lis_patience_non_decreasing(const int32_t *values, size_t n) {
  int32_t tails[64];
  size_t len = 0u;
  for (size_t i = 0; i < n; ++i) {
    int32_t x = values[i];
    size_t lo = 0u;
    size_t hi = len;
    while (lo < hi) {
      size_t mid = lo + (hi - lo) / 2u;
      if (tails[mid] <= x)
        lo = mid + 1u;
      else
        hi = mid;
    }
    tails[lo] = x;
    if (lo == len)
      ++len;
  }
  return (uint32_t)len;
}

uint32_t lis_patience_reconstruct_sum(const int32_t *values, size_t n) {
  size_t tail_idx[64];
  size_t prev_idx[64];
  size_t len = 0u;
  for (size_t i = 0; i < n; ++i) {
    int32_t x = values[i];
    size_t lo = 0u;
    size_t hi = len;
    while (lo < hi) {
      size_t mid = lo + (hi - lo) / 2u;
      if (values[tail_idx[mid]] < x)
        lo = mid + 1u;
      else
        hi = mid;
    }
    prev_idx[i] = lo > 0u ? tail_idx[lo - 1u] : n;
    tail_idx[lo] = i;
    if (lo == len)
      ++len;
  }
  uint32_t acc = (uint32_t)len;
  if (len > 0u) {
    size_t cur = tail_idx[len - 1u];
    while (cur < n) {
      acc += (uint32_t)values[cur];
      cur = prev_idx[cur];
    }
  }
  return acc;
}

static void fenwick_update_max(uint32_t *bit, size_t size, size_t idx,
                               uint32_t val) {
  while (idx <= size) {
    if (val > bit[idx])
      bit[idx] = val;
    idx += idx & (0u - idx);
  }
}

static uint32_t fenwick_query_max(const uint32_t *bit, size_t idx) {
  uint32_t res = 0u;
  while (idx > 0u) {
    if (bit[idx] > res)
      res = bit[idx];
    idx -= idx & (0u - idx);
  }
  return res;
}

uint32_t lis_fenwick_prefix_max(const int32_t *values, size_t n) {
  uint32_t bit[65];
  for (size_t i = 0; i <= n; ++i)
    bit[i] = 0u;
  uint32_t best = 0u;
  for (size_t i = 0; i < n; ++i) {
    size_t rank = 1u;
    int32_t vi = values[i];
    for (size_t j = 0; j < n; ++j) {
      if (values[j] < vi)
        ++rank;
    }
    uint32_t len = fenwick_query_max(bit, rank - 1u) + 1u;
    fenwick_update_max(bit, n, rank, len);
    if (len > best)
      best = len;
  }
  return best;
}

uint32_t lis_reverse_lds(const int32_t *values, size_t n) {
  uint32_t dp[64];
  uint32_t best = 0u;
  for (size_t i = n; i > 0u; --i) {
    size_t idx = i - 1u;
    uint32_t len = 1u;
    int32_t vi = values[idx];
    for (size_t j = idx + 1u; j < n; ++j) {
      if (values[j] < vi && dp[j] + 1u > len)
        len = dp[j] + 1u;
    }
    dp[idx] = len;
    if (len > best)
      best = len;
  }
  return best;
}

uint32_t lis_bitonic_peak_length(const int32_t *values, size_t n) {
  uint32_t inc[64];
  uint32_t dec[64];
  for (size_t i = 0; i < n; ++i) {
    uint32_t len = 1u;
    for (size_t j = 0; j < i; ++j) {
      if (values[j] < values[i] && inc[j] + 1u > len)
        len = inc[j] + 1u;
    }
    inc[i] = len;
  }
  for (size_t i = n; i > 0u; --i) {
    size_t idx = i - 1u;
    uint32_t len = 1u;
    for (size_t j = idx + 1u; j < n; ++j) {
      if (values[j] < values[idx] && dec[j] + 1u > len)
        len = dec[j] + 1u;
    }
    dec[idx] = len;
  }
  uint32_t best = 0u;
  for (size_t i = 0; i < n; ++i) {
    uint32_t total = inc[i] + dec[i] - 1u;
    if (total > best)
      best = total;
  }
  return best;
}

static uint32_t lis_memo_from(const int32_t *values, size_t n, size_t i,
                              uint32_t *memo) {
  if (memo[i] != 0u)
    return memo[i];
  uint32_t best = 1u;
  int32_t vi = values[i];
  for (size_t j = i + 1u; j < n; ++j) {
    if (values[j] > vi) {
      uint32_t cand = lis_memo_from(values, n, j, memo) + 1u;
      if (cand > best)
        best = cand;
    }
  }
  memo[i] = best;
  return best;
}

uint32_t lis_memo_recursive(const int32_t *values, size_t n) {
  uint32_t memo[64];
  for (size_t i = 0; i < n; ++i)
    memo[i] = 0u;
  uint32_t best = 0u;
  for (size_t i = 0; i < n; ++i) {
    uint32_t cand = lis_memo_from(values, n, i, memo);
    if (cand > best)
      best = cand;
  }
  return best;
}

int main(int argc, char **argv) {
  int32_t values[48];
  uint32_t seed = (uint32_t)argc * 53u + (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 48u; ++i) {
    seed = seed * 1103515245u + 12345u;
    values[i] = (int32_t)((seed >> 16u) & 0x3fu) - 20;
  }
  uint32_t acc = 0u;
  acc += lis_dp_pull_n2(values, 48u);
  acc += lis_dp_push_n2(values, 48u);
  acc += lis_dp_branchless_n2(values, 48u);
  acc += lis_dp_pointer_n2(values, 48u);
  acc += lis_patience_binary_search(values, 48u);
  acc += lis_patience_branchless_bsearch(values, 48u);
  acc += lis_patience_non_decreasing(values, 48u);
  acc += lis_patience_reconstruct_sum(values, 48u);
  acc += lis_fenwick_prefix_max(values, 48u);
  acc += lis_reverse_lds(values, 48u);
  acc += lis_bitonic_peak_length(values, 48u);
  acc += lis_memo_recursive(values, 48u);
  return (int)((acc + (uint32_t)(argv[0][0] == 0)) & 0x7fu);
}
