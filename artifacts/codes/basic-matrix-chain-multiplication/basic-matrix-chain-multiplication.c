#include <stddef.h>
#include <stdint.h>

// Variants contrast length-order vs reverse-i loops, packed upper-triangle
// storage, transposed k-lookup, branchless min, pointer stride, and memoization.
static size_t tri_index(size_t i, size_t j, size_t n) {
  return i * (2u * n - i + 1u) / 2u + (j - i);
}

uint64_t mcm_bottom_up_length(const uint32_t *dims, size_t n) {
  uint64_t dp[24 * 24];
  for (size_t i = 0; i < n; ++i)
    dp[i * n + i] = 0u;
  for (size_t len = 2u; len <= n; ++len) {
    for (size_t i = 0; i + len <= n; ++i) {
      size_t j = i + len - 1u;
      uint64_t best = UINT64_MAX;
      for (size_t k = i; k < j; ++k) {
        uint64_t cost = dp[i * n + k] + dp[(k + 1u) * n + j] +
                        (uint64_t)dims[i] * dims[k + 1u] * dims[j + 1u];
        if (cost < best)
          best = cost;
      }
      dp[i * n + j] = best;
    }
  }
  return dp[n - 1u];
}

uint64_t mcm_bottom_up_reverse_i(const uint32_t *dims, size_t n) {
  uint64_t dp[24 * 24];
  for (size_t i = 0; i < n; ++i)
    dp[i * n + i] = 0u;
  for (size_t i = n; i > 0u; --i) {
    size_t row = i - 1u;
    for (size_t j = row + 1u; j < n; ++j) {
      uint64_t best = UINT64_MAX;
      for (size_t k = row; k < j; ++k) {
        uint64_t cost = dp[row * n + k] + dp[(k + 1u) * n + j] +
                        (uint64_t)dims[row] * dims[k + 1u] * dims[j + 1u];
        if (cost < best)
          best = cost;
      }
      dp[row * n + j] = best;
    }
  }
  return dp[n - 1u];
}

uint64_t mcm_upper_triangle_packed(const uint32_t *dims, size_t n) {
  uint64_t dp[24 * 25 / 2];
  for (size_t i = 0; i < n; ++i)
    dp[tri_index(i, i, n)] = 0u;
  for (size_t len = 2u; len <= n; ++len) {
    for (size_t i = 0; i + len <= n; ++i) {
      size_t j = i + len - 1u;
      uint64_t best = UINT64_MAX;
      for (size_t k = i; k < j; ++k) {
        uint64_t cost = dp[tri_index(i, k, n)] + dp[tri_index(k + 1u, j, n)] +
                        (uint64_t)dims[i] * dims[k + 1u] * dims[j + 1u];
        if (cost < best)
          best = cost;
      }
      dp[tri_index(i, j, n)] = best;
    }
  }
  return dp[tri_index(0u, n - 1u, n)];
}

static uint64_t mcm_fold_splits(const size_t *split, size_t i, size_t j,
                                size_t n) {
  if (i == j)
    return (uint64_t)(i + 1u);
  size_t k = split[i * n + j];
  uint64_t left = mcm_fold_splits(split, i, k, n);
  uint64_t right = mcm_fold_splits(split, k + 1u, j, n);
  return (left * 31u + right * 17u + (uint64_t)(k + 1u));
}

uint64_t mcm_split_reconstruct_hash(const uint32_t *dims, size_t n) {
  uint64_t dp[24 * 24];
  size_t split[24 * 24];
  for (size_t i = 0; i < n; ++i) {
    dp[i * n + i] = 0u;
    split[i * n + i] = i;
  }
  for (size_t len = 2u; len <= n; ++len) {
    for (size_t i = 0; i + len <= n; ++i) {
      size_t j = i + len - 1u;
      uint64_t best = UINT64_MAX;
      size_t best_k = i;
      for (size_t k = i; k < j; ++k) {
        uint64_t cost = dp[i * n + k] + dp[(k + 1u) * n + j] +
                        (uint64_t)dims[i] * dims[k + 1u] * dims[j + 1u];
        if (cost < best) {
          best = cost;
          best_k = k;
        }
      }
      dp[i * n + j] = best;
      split[i * n + j] = best_k;
    }
  }
  return dp[n - 1u] ^ mcm_fold_splits(split, 0u, n - 1u, n);
}

static uint64_t mcm_memo_step(const uint32_t *dims, size_t i, size_t j,
                              size_t n, uint64_t *memo) {
  if (i == j)
    return 0u;
  uint64_t *cell = &memo[i * n + j];
  if (*cell != UINT64_MAX)
    return *cell;
  uint64_t best = UINT64_MAX;
  for (size_t k = i; k < j; ++k) {
    uint64_t cost = mcm_memo_step(dims, i, k, n, memo) +
                    mcm_memo_step(dims, k + 1u, j, n, memo) +
                    (uint64_t)dims[i] * dims[k + 1u] * dims[j + 1u];
    if (cost < best)
      best = cost;
  }
  *cell = best;
  return best;
}

uint64_t mcm_memo_recursive(const uint32_t *dims, size_t n) {
  uint64_t memo[24 * 24];
  for (size_t i = 0; i < n * n; ++i)
    memo[i] = UINT64_MAX;
  return mcm_memo_step(dims, 0u, n - 1u, n, memo);
}

uint64_t mcm_branchless_min(const uint32_t *dims, size_t n) {
  uint64_t dp[24 * 24];
  for (size_t i = 0; i < n; ++i)
    dp[i * n + i] = 0u;
  for (size_t len = 2u; len <= n; ++len) {
    for (size_t i = 0; i + len <= n; ++i) {
      size_t j = i + len - 1u;
      uint64_t best = UINT64_MAX;
      uint64_t outer = (uint64_t)dims[i] * dims[j + 1u];
      for (size_t k = i; k < j; ++k) {
        uint64_t cost =
            dp[i * n + k] + dp[(k + 1u) * n + j] + outer * dims[k + 1u];
        uint64_t mask = UINT64_C(0) - (uint64_t)(cost < best);
        best ^= (best ^ cost) & mask;
      }
      dp[i * n + j] = best;
    }
  }
  return dp[n - 1u];
}

uint64_t mcm_transposed_k_layout(const uint32_t *dims, size_t n) {
  uint64_t dp[24 * 24];
  uint64_t dp_t[24 * 24];
  for (size_t i = 0; i < n; ++i) {
    dp[i * n + i] = 0u;
    dp_t[i * n + i] = 0u;
  }
  for (size_t len = 2u; len <= n; ++len) {
    for (size_t i = 0; i + len <= n; ++i) {
      size_t j = i + len - 1u;
      uint64_t best = UINT64_MAX;
      const uint64_t *row_i = dp + i * n;
      const uint64_t *col_j = dp_t + j * n;
      for (size_t k = i; k < j; ++k) {
        uint64_t cost = row_i[k] + col_j[k + 1u] +
                        (uint64_t)dims[i] * dims[k + 1u] * dims[j + 1u];
        if (cost < best)
          best = cost;
      }
      dp[i * n + j] = best;
      dp_t[j * n + i] = best;
    }
  }
  return dp[n - 1u];
}

uint64_t mcm_first_split_init(const uint32_t *dims, size_t n) {
  uint64_t dp[24 * 24];
  for (size_t i = 0; i < n; ++i)
    dp[i * n + i] = 0u;
  for (size_t len = 2u; len <= n; ++len) {
    for (size_t i = 0; i + len <= n; ++i) {
      size_t j = i + len - 1u;
      uint64_t outer = (uint64_t)dims[i] * dims[j + 1u];
      uint64_t best = dp[(i + 1u) * n + j] + outer * dims[i + 1u];
      for (size_t k = i + 1u; k < j; ++k) {
        uint64_t cost =
            dp[i * n + k] + dp[(k + 1u) * n + j] + outer * dims[k + 1u];
        if (cost < best)
          best = cost;
      }
      dp[i * n + j] = best;
    }
  }
  return dp[n - 1u];
}

uint64_t mcm_pointer_walk_k(const uint32_t *dims, size_t n) {
  uint64_t dp[24 * 24];
  for (size_t i = 0; i < n; ++i)
    dp[i * n + i] = 0u;
  for (size_t len = 2u; len <= n; ++len) {
    for (size_t i = 0; i + len <= n; ++i) {
      size_t j = i + len - 1u;
      uint64_t best = UINT64_MAX;
      const uint64_t *left = dp + i * n + i;
      const uint64_t *right = dp + (i + 1u) * n + j;
      const uint32_t *mid = dims + i + 1u;
      const uint64_t outer = (uint64_t)dims[i] * dims[j + 1u];
      for (size_t k = i; k < j; ++k) {
        uint64_t cost = *left + *right + outer * (*mid);
        if (cost < best)
          best = cost;
        ++left;
        right += n;
        ++mid;
      }
      dp[i * n + j] = best;
    }
  }
  return dp[n - 1u];
}

uint64_t mcm_scalar_hoisted_dim(const uint32_t *dims, size_t n) {
  uint64_t dp[24 * 24];
  for (size_t i = 0; i < n; ++i)
    dp[i * n + i] = 0u;
  for (size_t len = 2u; len <= n; ++len) {
    for (size_t i = 0; i + len <= n; ++i) {
      size_t j = i + len - 1u;
      uint64_t end_prod = (uint64_t)dims[i] * dims[j + 1u];
      uint64_t best = UINT64_MAX;
      for (size_t k = i; k < j; ++k) {
        uint64_t cost = dp[i * n + k] + dp[(k + 1u) * n + j] +
                        end_prod * dims[k + 1u];
        if (cost < best)
          best = cost;
      }
      dp[i * n + j] = best;
    }
  }
  return dp[n - 1u];
}

int main(int argc, char **argv) {
  uint32_t dims[21];
  uint32_t seed = (uint32_t)argc * 41u + (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 21u; ++i) {
    seed = seed * 1103515245u + 12345u;
    dims[i] = 2u + ((seed >> 16u) % 25u);
  }
  uint64_t acc = 0u;
  acc += mcm_bottom_up_length(dims, 20u);
  acc += mcm_bottom_up_reverse_i(dims, 20u);
  acc += mcm_upper_triangle_packed(dims, 20u);
  acc += mcm_split_reconstruct_hash(dims, 20u);
  acc += mcm_memo_recursive(dims, 20u);
  acc += mcm_branchless_min(dims, 20u);
  acc += mcm_transposed_k_layout(dims, 20u);
  acc += mcm_first_split_init(dims, 20u);
  acc += mcm_pointer_walk_k(dims, 20u);
  acc += mcm_scalar_hoisted_dim(dims, 20u);
  return (int)((acc + (uint64_t)(argv[0][0] == 0)) & 0x7fu);
}
