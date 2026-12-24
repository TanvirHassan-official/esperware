#include <stddef.h>
#include <stdint.h>

// Variants contrast 2D/1D DP, bitsets, memoization, backtracking, and meet-in-middle.
uint8_t ss_dp_2d_table(const uint32_t *w, size_t n, uint32_t target,
                       uint8_t *dp) {
  size_t stride = (size_t)target + 1u;
  for (size_t s = 0; s < stride; ++s)
    dp[s] = 0;
  dp[0] = 1;
  for (size_t i = 1; i <= n; ++i) {
    uint32_t wi = w[i - 1];
    for (size_t s = 0; s < stride; ++s) {
      uint8_t v = dp[(i - 1) * stride + s];
      if (!v && wi <= s)
        v = dp[(i - 1) * stride + (s - wi)];
      dp[i * stride + s] = v;
    }
  }
  return dp[n * stride + target];
}

uint8_t ss_dp_1d_backward(const uint32_t *w, size_t n, uint32_t target,
                          uint8_t *dp) {
  for (uint32_t s = 0; s <= target; ++s)
    dp[s] = 0;
  dp[0] = 1;
  for (size_t i = 0; i < n; ++i) {
    uint32_t wi = w[i];
    if (wi > target)
      continue;
    for (uint32_t s = target; s >= wi; --s) {
      if (dp[s - wi])
        dp[s] = 1;
      if (s == wi)
        break;
    }
  }
  return dp[target];
}

uint8_t ss_dp_1d_pointer(const uint32_t *w, size_t n, uint32_t target,
                         uint8_t *dp) {
  for (uint32_t s = 0; s <= target; ++s)
    dp[s] = 0;
  dp[0] = 1;
  for (size_t i = 0; i < n; ++i) {
    uint32_t wi = w[i];
    if (wi > target)
      continue;
    uint8_t *dst = dp + target;
    uint8_t *src = dp + (target - wi);
    for (uint32_t k = target - wi + 1u; k > 0; --k) {
      *dst = (uint8_t)(*dst | *src);
      --dst;
      --src;
    }
  }
  return dp[target];
}

uint8_t ss_dp_branchless_or(const uint32_t *w, size_t n, uint32_t target,
                            uint8_t *dp) {
  for (uint32_t s = 0; s <= target; ++s)
    dp[s] = 0;
  dp[0] = 1;
  for (size_t i = 0; i < n; ++i) {
    uint32_t wi = w[i];
    if (wi > target)
      continue;
    for (uint32_t s = target; s >= wi; --s) {
      dp[s] = (uint8_t)(dp[s] | dp[s - wi]);
      if (s == wi)
        break;
    }
  }
  return dp[target];
}

uint8_t ss_bitset_u64(const uint32_t *w, size_t n, uint32_t target) {
  uint64_t bits = 1ULL;
  for (size_t i = 0; i < n; ++i) {
    if (w[i] <= 63u)
      bits |= bits << w[i];
  }
  return target <= 63u ? (uint8_t)((bits >> target) & 1ULL) : 0;
}

uint8_t ss_bitset_multiword(const uint32_t *w, size_t n, uint32_t target,
                            uint64_t *words, size_t nwords) {
  for (size_t k = 0; k < nwords; ++k)
    words[k] = 0;
  words[0] = 1ULL;
  for (size_t i = 0; i < n; ++i) {
    size_t woff = w[i] / 64u;
    uint32_t boff = w[i] % 64u;
    if (woff >= nwords)
      continue;
    for (size_t j = nwords; j > woff; --j) {
      size_t dst = j - 1u;
      size_t src = dst - woff;
      uint64_t shifted = words[src] << boff;
      if (boff != 0 && src > 0)
        shifted |= words[src - 1u] >> (64u - boff);
      words[dst] |= shifted;
    }
  }
  size_t tw = target / 64u;
  return tw < nwords ? (uint8_t)((words[tw] >> (target % 64u)) & 1ULL) : 0;
}

uint32_t ss_count_subsets_mod(const uint32_t *w, size_t n, uint32_t target,
                              uint32_t *dp) {
  const uint32_t mod = 1000000007u;
  for (uint32_t s = 0; s <= target; ++s)
    dp[s] = 0;
  dp[0] = 1u;
  for (size_t i = 0; i < n; ++i) {
    uint32_t wi = w[i];
    if (wi > target)
      continue;
    for (uint32_t s = target; s >= wi; --s) {
      uint32_t sum = dp[s] + dp[s - wi];
      dp[s] = sum >= mod ? sum - mod : sum;
      if (s == wi)
        break;
    }
  }
  return dp[target];
}

uint32_t ss_count_memo_rec(const uint32_t *w, size_t i, uint32_t rem,
                           int32_t *memo, size_t stride) {
  const uint32_t mod = 1000000007u;
  if (rem == 0)
    return 1u;
  if (i == 0)
    return 0u;
  size_t idx = i * stride + rem;
  if (memo[idx] >= 0)
    return (uint32_t)memo[idx];
  uint32_t total = ss_count_memo_rec(w, i - 1u, rem, memo, stride);
  if (w[i - 1u] <= rem) {
    total += ss_count_memo_rec(w, i - 1u, rem - w[i - 1u], memo, stride);
    if (total >= mod)
      total -= mod;
  }
  memo[idx] = (int32_t)total;
  return total;
}

uint32_t ss_backtrack_pruned(const uint32_t *w, size_t n, uint32_t target) {
  uint32_t suffix[21];
  suffix[n] = 0;
  for (size_t i = n; i > 0; --i)
    suffix[i - 1] = suffix[i] + w[i - 1];
  size_t idx_stk[21];
  uint32_t sum_stk[21];
  size_t sp = 0;
  uint32_t hits = 0;
  idx_stk[sp] = 0;
  sum_stk[sp++] = 0;
  while (sp > 0) {
    size_t idx = idx_stk[--sp];
    uint32_t cur = sum_stk[sp];
    if (cur == target) {
      ++hits;
      continue;
    }
    if (idx == n || cur > target || cur + suffix[idx] < target)
      continue;
    idx_stk[sp] = idx + 1u;
    sum_stk[sp++] = cur;
    idx_stk[sp] = idx + 1u;
    sum_stk[sp++] = cur + w[idx];
  }
  return hits;
}

uint8_t ss_meet_in_middle_hash(const uint32_t *w, size_t n, uint32_t target) {
  uint32_t keys[512];
  uint8_t used[512] = {0};
  size_t half = n / 2;
  uint32_t left_cnt = 1u << half;
  for (uint32_t m = 0; m < left_cnt; ++m) {
    uint32_t s = 0;
    for (size_t i = 0; i < half; ++i)
      s += ((m >> i) & 1u) ? w[i] : 0u;
    size_t slot = (size_t)((s * 2654435761u) >> 23) & 511u;
    while (used[slot] && keys[slot] != s)
      slot = (slot + 1u) & 511u;
    used[slot] = 1;
    keys[slot] = s;
  }
  size_t right_n = n - half;
  uint32_t right_cnt = 1u << right_n;
  for (uint32_t m = 0; m < right_cnt; ++m) {
    uint32_t s = 0;
    for (size_t i = 0; i < right_n; ++i)
      s += ((m >> i) & 1u) ? w[half + i] : 0u;
    if (s > target)
      continue;
    uint32_t need = target - s;
    size_t slot = (size_t)((need * 2654435761u) >> 23) & 511u;
    for (; used[slot]; slot = (slot + 1u) & 511u)
      if (keys[slot] == need)
        return 1;
  }
  return 0;
}

uint32_t ss_closest_sum_le(const uint32_t *w, size_t n, uint32_t limit,
                           uint8_t *dp) {
  ss_dp_1d_backward(w, n, limit, dp);
  for (uint32_t s = limit; s > 0; --s) {
    if (dp[s])
      return s;
  }
  return 0;
}

uint32_t ss_reconstruct_mask(const uint32_t *w, size_t n, uint32_t target,
                             const uint8_t *dp) {
  size_t stride = (size_t)target + 1u;
  uint32_t rem = target;
  uint32_t mask = 0;
  if (!dp[n * stride + target])
    return 0;
  for (size_t i = n; i > 0; --i) {
    if (!dp[(i - 1) * stride + rem] && w[i - 1] <= rem) {
      mask |= 1u << (i - 1u);
      rem -= w[i - 1];
    }
  }
  return mask;
}

int main(int argc, char **argv) {
  uint32_t w[14];
  uint8_t dp1[65];
  uint8_t dp2[15 * 65];
  uint32_t cnt_dp[65];
  int32_t memo[15 * 65];
  uint64_t words[2];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 14; ++i)
    w[i] = 2u + ((seed + (uint32_t)i * 5u) % 11u);
  uint32_t target = 28u + (seed & 31u);
  for (size_t k = 0; k < 15 * 65; ++k)
    memo[k] = -1;
  uint32_t acc = ss_dp_2d_table(w, 14, target, dp2);
  uint32_t mask = ss_reconstruct_mask(w, 14, target, dp2);
  acc += ss_dp_1d_backward(w, 14, target, dp1);
  acc += ss_dp_1d_pointer(w, 14, target, dp1);
  acc += ss_dp_branchless_or(w, 14, target, dp1);
  acc += ss_bitset_u64(w, 14, target);
  acc += ss_bitset_multiword(w, 14, target, words, 2);
  acc += ss_count_subsets_mod(w, 14, target, cnt_dp) & 0xffu;
  acc += ss_count_memo_rec(w, 14, target, memo, (size_t)target + 1u) & 0xffu;
  acc += ss_backtrack_pruned(w, 14, target) & 0xffu;
  acc += ss_meet_in_middle_hash(w, 14, target);
  acc += ss_closest_sum_le(w, 14, target, dp1);
  acc ^= mask;
  return (int)((acc + (uint32_t)(unsigned char)argv[0][0]) & 0x7fu);
}
