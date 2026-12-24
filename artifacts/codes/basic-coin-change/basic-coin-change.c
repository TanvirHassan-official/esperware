#include <stddef.h>
#include <stdint.h>

// Variants contrast loop order, memoization, BFS, bounded counts, and ring DP.
uint32_t coin_min_bottom_up(const uint32_t *coins, size_t k, uint32_t amount,
                            uint32_t *dp) {
  uint32_t inf = amount + 1u;
  dp[0] = 0;
  for (uint32_t s = 1; s <= amount; ++s) {
    uint32_t best = inf;
    for (size_t i = 0; i < k; ++i) {
      if (coins[i] <= s) {
        uint32_t cand = dp[s - coins[i]] + 1u;
        if (cand < best)
          best = cand;
      }
    }
    dp[s] = best;
  }
  return dp[amount];
}

uint32_t coin_min_coin_outer(const uint32_t *coins, size_t k, uint32_t amount,
                             uint32_t *dp) {
  uint32_t inf = amount + 1u;
  dp[0] = 0;
  for (uint32_t s = 1; s <= amount; ++s)
    dp[s] = inf;
  for (size_t i = 0; i < k; ++i) {
    uint32_t c = coins[i];
    for (uint32_t s = c; s <= amount; ++s) {
      uint32_t cand = dp[s - c] + 1u;
      if (cand < dp[s])
        dp[s] = cand;
    }
  }
  return dp[amount];
}

uint32_t coin_min_branchless(const uint32_t *coins, size_t k, uint32_t amount,
                             uint32_t *dp) {
  uint32_t inf = amount + 1u;
  dp[0] = 0;
  for (uint32_t s = 1; s <= amount; ++s)
    dp[s] = inf;
  for (size_t i = 0; i < k; ++i) {
    uint32_t c = coins[i];
    for (uint32_t s = c; s <= amount; ++s) {
      uint32_t cand = dp[s - c] + 1u;
      uint32_t cur = dp[s];
      dp[s] = cand < cur ? cand : cur;
    }
  }
  return dp[amount];
}

uint32_t coin_min_memo_rec(const uint32_t *coins, size_t k, uint32_t amount,
                           uint32_t max_amt, int32_t *memo) {
  if (amount == 0)
    return 0;
  if (memo[amount] >= 0)
    return (uint32_t)memo[amount];
  uint32_t best = max_amt + 1u;
  for (size_t i = 0; i < k; ++i) {
    if (coins[i] <= amount) {
      uint32_t sub = coin_min_memo_rec(coins, k, amount - coins[i], max_amt, memo);
      if (sub + 1u < best)
        best = sub + 1u;
    }
  }
  memo[amount] = (int32_t)best;
  return best;
}

uint32_t coin_min_bfs_queue(const uint32_t *coins, size_t k, uint32_t amount,
                            uint32_t *dist, uint32_t *queue) {
  uint32_t inf = amount + 1u;
  for (uint32_t s = 0; s <= amount; ++s)
    dist[s] = inf;
  size_t head = 0;
  size_t tail = 0;
  dist[0] = 0;
  queue[tail++] = 0;
  while (head < tail) {
    uint32_t u = queue[head++];
    if (u == amount)
      return dist[u];
    for (size_t i = 0; i < k; ++i) {
      uint32_t v = u + coins[i];
      if (v <= amount && dist[v] == inf) {
        dist[v] = dist[u] + 1u;
        queue[tail++] = v;
      }
    }
  }
  return inf;
}

uint32_t coin_min_reconstruct_sum(const uint32_t *coins, size_t k,
                                  uint32_t amount, uint32_t *dp,
                                  uint32_t *choice) {
  uint32_t inf = amount + 1u;
  dp[0] = 0;
  choice[0] = 0;
  for (uint32_t s = 1; s <= amount; ++s) {
    dp[s] = inf;
    choice[s] = 0;
    for (size_t i = 0; i < k; ++i) {
      if (coins[i] <= s && dp[s - coins[i]] + 1u < dp[s]) {
        dp[s] = dp[s - coins[i]] + 1u;
        choice[s] = coins[i];
      }
    }
  }
  uint32_t hash = 0;
  uint32_t cur = amount;
  while (cur > 0 && dp[cur] < inf && choice[cur] > 0) {
    hash = hash * 31u + choice[cur];
    cur -= choice[cur];
  }
  return hash ^ dp[amount];
}

uint64_t coin_ways_combinations(const uint32_t *coins, size_t k,
                                uint32_t amount, uint64_t *dp) {
  const uint64_t mod = 1000000007ULL;
  for (uint32_t s = 0; s <= amount; ++s)
    dp[s] = 0;
  dp[0] = 1;
  for (size_t i = 0; i < k; ++i) {
    uint32_t c = coins[i];
    for (uint32_t s = c; s <= amount; ++s) {
      uint64_t sum = dp[s] + dp[s - c];
      dp[s] = sum >= mod ? sum - mod : sum;
    }
  }
  return dp[amount];
}

uint64_t coin_ways_permutations(const uint32_t *coins, size_t k,
                                uint32_t amount, uint64_t *dp) {
  const uint64_t mod = 1000000007ULL;
  dp[0] = 1;
  for (uint32_t s = 1; s <= amount; ++s) {
    uint64_t acc = 0;
    for (size_t i = 0; i < k; ++i) {
      if (coins[i] <= s) {
        acc += dp[s - coins[i]];
        if (acc >= mod)
          acc -= mod;
      }
    }
    dp[s] = acc;
  }
  return dp[amount];
}

uint64_t coin_ways_2d_table(const uint32_t *coins, size_t k, uint32_t amount,
                            uint64_t *dp) {
  const uint64_t mod = 1000000007ULL;
  size_t stride = (size_t)amount + 1u;
  for (size_t s = 0; s < stride; ++s)
    dp[s] = 0;
  dp[0] = 1;
  for (size_t i = 1; i <= k; ++i) {
    uint32_t c = coins[i - 1];
    for (size_t s = 0; s < stride; ++s) {
      uint64_t val = dp[(i - 1) * stride + s];
      if (c <= s) {
        val += dp[i * stride + (s - c)];
        if (val >= mod)
          val -= mod;
      }
      dp[i * stride + s] = val;
    }
  }
  return dp[k * stride + amount];
}

uint32_t coin_min_bounded(const uint32_t *coins, const uint32_t *limits,
                          size_t k, uint32_t amount, uint32_t *dp) {
  uint32_t inf = amount + 1u;
  dp[0] = 0;
  for (uint32_t s = 1; s <= amount; ++s)
    dp[s] = inf;
  for (size_t i = 0; i < k; ++i) {
    uint32_t c = coins[i];
    uint32_t lim = limits[i];
    for (uint32_t s = amount; s >= c; --s) {
      for (uint32_t cnt = 1; cnt <= lim && cnt * c <= s; ++cnt) {
        uint32_t cand = dp[s - cnt * c] + cnt;
        if (cand < dp[s])
          dp[s] = cand;
      }
      if (s == c)
        break;
    }
  }
  return dp[amount];
}

uint32_t coin_min_rolling_ring(const uint32_t *coins, size_t k,
                               uint32_t amount, uint32_t *ring,
                               size_t ring_sz) {
  uint32_t inf = amount + 1u;
  for (size_t i = 0; i < ring_sz; ++i)
    ring[i] = inf;
  ring[0] = 0;
  for (uint32_t s = 1; s <= amount; ++s) {
    uint32_t best = inf;
    for (size_t i = 0; i < k; ++i) {
      if (coins[i] <= s) {
        uint32_t cand = ring[(s - coins[i]) % ring_sz] + 1u;
        if (cand < best)
          best = cand;
      }
    }
    ring[s % ring_sz] = best;
  }
  return ring[amount % ring_sz];
}

uint32_t coin_min_greedy_sorted(const uint32_t *desc_coins, size_t k,
                                uint32_t amount) {
  uint32_t rem = amount;
  uint32_t used = 0;
  for (size_t i = 0; i < k && rem > 0; ++i) {
    uint32_t take = rem / desc_coins[i];
    used += take;
    rem %= desc_coins[i];
  }
  return rem == 0 ? used : amount + 1u;
}

int main(int argc, char **argv) {
  uint32_t coins[5] = {1u, 3u, 4u, 7u, 11u};
  uint32_t desc[5] = {11u, 7u, 4u, 3u, 1u};
  uint32_t limits[5] = {3u, 2u, 3u, 2u, 2u};
  uint32_t amount = 24u + ((uint32_t)argc & 15u);
  uint32_t dp[41], aux[41], ring[16];
  int32_t memo[41];
  uint64_t ways[41], tbl[6 * 41];
  for (size_t i = 0; i <= amount; ++i)
    memo[i] = -1;
  uint32_t acc = coin_min_bottom_up(coins, 5, amount, dp);
  acc += coin_min_coin_outer(coins, 5, amount, dp);
  acc += coin_min_branchless(coins, 5, amount, dp);
  acc += coin_min_memo_rec(coins, 5, amount, amount, memo);
  acc += coin_min_bfs_queue(coins, 5, amount, dp, aux);
  acc += coin_min_reconstruct_sum(coins, 5, amount, dp, aux);
  acc += (uint32_t)(coin_ways_combinations(coins, 5, amount, ways) & 0xffffu);
  acc += (uint32_t)(coin_ways_permutations(coins, 5, amount, ways) & 0xffffu);
  acc += (uint32_t)(coin_ways_2d_table(coins, 5, amount, tbl) & 0xffffu);
  acc += coin_min_bounded(coins, limits, 5, amount, dp);
  acc += coin_min_rolling_ring(coins, 5, amount, ring, 16);
  acc += coin_min_greedy_sorted(desc, 5, amount);
  return (int)((acc + (uint32_t)(unsigned char)argv[0][0]) & 0x7fu);
}
