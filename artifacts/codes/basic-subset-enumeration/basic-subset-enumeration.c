#include <stddef.h>
#include <stdint.h>

// Subset enumeration variants contrasting bitmasks, Gray order, Gosper's hack, and recursion.
uint32_t subsets_bitmask_loop(const uint32_t *items, uint32_t n) {
  uint32_t limit = 1u << n;
  uint32_t acc = 0;
  for (uint32_t mask = 0; mask < limit; ++mask) {
    uint32_t sum = 0;
    for (uint32_t i = 0; i < n; ++i) {
      if ((mask & (1u << i)) != 0u)
        sum += items[i];
    }
    acc ^= sum + mask;
  }
  return acc;
}

uint32_t subsets_bitmask_lsb(const uint32_t *items, uint32_t n) {
  uint32_t limit = 1u << n;
  uint32_t acc = 0;
  for (uint32_t mask = 0; mask < limit; ++mask) {
    uint32_t m = mask;
    uint32_t sum = 0;
    while (m != 0u) {
      uint32_t lsb = m & (0u - m);
      uint32_t idx = 0;
      uint32_t t = lsb;
      while ((t & 1u) == 0u) {
        t >>= 1u;
        ++idx;
      }
      sum += items[idx];
      m ^= lsb;
    }
    acc += sum ^ mask;
  }
  return acc;
}

static uint32_t subsets_branch_go(const uint32_t *items, uint32_t n,
                                  uint32_t idx, uint32_t sum) {
  if (idx == n)
    return sum * 3u + 1u;
  uint32_t excl = subsets_branch_go(items, n, idx + 1u, sum);
  uint32_t incl = subsets_branch_go(items, n, idx + 1u, sum + items[idx]);
  return excl ^ (incl * 5u);
}

uint32_t subsets_recursive_branch(const uint32_t *items, uint32_t n) {
  return subsets_branch_go(items, n, 0u, 0u);
}

static uint32_t subsets_idx_go(const uint32_t *items, uint32_t n,
                               uint32_t start, uint32_t sum) {
  uint32_t acc = sum;
  for (uint32_t i = start; i < n; ++i)
    acc += subsets_idx_go(items, n, i + 1u, sum + items[i]);
  return acc;
}

uint32_t subsets_recursive_idx(const uint32_t *items, uint32_t n) {
  return subsets_idx_go(items, n, 0u, 0u);
}

uint32_t subsets_gray_order(const uint32_t *items, uint32_t n) {
  uint32_t limit = 1u << n;
  uint32_t prev = 0u;
  uint32_t sum = 0u;
  uint32_t acc = 0u;
  for (uint32_t i = 1u; i < limit; ++i) {
    uint32_t g = i ^ (i >> 1u);
    uint32_t diff = g ^ prev;
    uint32_t bit = 0u;
    uint32_t t = diff;
    while ((t & 1u) == 0u) {
      t >>= 1u;
      ++bit;
    }
    if ((g & diff) != 0u)
      sum += items[bit];
    else
      sum -= items[bit];
    acc ^= sum + g;
    prev = g;
  }
  return acc;
}

uint32_t subsets_submasks(const uint32_t *items, uint32_t mask) {
  uint32_t sub = mask;
  uint32_t acc = 0;
  for (;;) {
    uint32_t s = sub;
    uint32_t idx = 0;
    uint32_t sum = 0;
    while (s != 0u) {
      if ((s & 1u) != 0u)
        sum += items[idx];
      s >>= 1u;
      ++idx;
    }
    acc = acc * 31u + sum;
    if (sub == 0u)
      break;
    sub = (sub - 1u) & mask;
  }
  return acc;
}

uint32_t subsets_k_gosper(const uint32_t *items, uint32_t n, uint32_t k) {
  if (k == 0u || k > n)
    return 0u;
  uint32_t limit = 1u << n;
  uint32_t mask = (1u << k) - 1u;
  uint32_t acc = 0;
  while (mask < limit) {
    uint32_t sum = 0;
    for (uint32_t i = 0; i < n; ++i) {
      if ((mask & (1u << i)) != 0u)
        sum += items[i];
    }
    acc += sum ^ mask;
    uint32_t c = mask & (0u - mask);
    uint32_t r = mask + c;
    mask = (((r ^ mask) >> 2u) / c) | r;
  }
  return acc;
}

static uint32_t subsets_k_rec_go(const uint32_t *items, uint32_t n,
                                 uint32_t start, uint32_t left, uint32_t sum) {
  if (left == 0u)
    return sum * 7u + 3u;
  uint32_t acc = 0;
  for (uint32_t i = start; i + left <= n; ++i)
    acc ^= subsets_k_rec_go(items, n, i + 1u, left - 1u, sum + items[i]);
  return acc;
}

uint32_t subsets_k_recursive(const uint32_t *items, uint32_t n, uint32_t k) {
  if (k > n)
    return 0u;
  return subsets_k_rec_go(items, n, 0u, k, 0u);
}

uint32_t subsets_k_iterative(const uint32_t *items, uint32_t n, uint32_t k) {
  if (k == 0u || k > n || k > 12u)
    return 0u;
  uint32_t idx[12];
  for (uint32_t i = 0; i < k; ++i)
    idx[i] = i;
  uint32_t acc = 0;
  for (;;) {
    uint32_t sum = 0;
    for (uint32_t i = 0; i < k; ++i)
      sum += items[idx[i]];
    acc = acc * 13u + sum;
    uint32_t p = k;
    while (p > 0u) {
      --p;
      if (idx[p] != p + n - k)
        break;
    }
    if (idx[p] == p + n - k)
      break;
    ++idx[p];
    for (uint32_t j = p + 1u; j < k; ++j)
      idx[j] = idx[j - 1u] + 1u;
  }
  return acc;
}

uint32_t subsets_explicit_stack(const uint32_t *items, uint32_t n) {
  if (n > 12u)
    return 0u;
  uint32_t st_idx[16];
  uint32_t st_sum[16];
  uint32_t sp = 0;
  uint32_t acc = 0;
  st_idx[0] = 0u;
  st_sum[0] = 0u;
  ++sp;
  while (sp > 0u) {
    --sp;
    uint32_t idx = st_idx[sp];
    uint32_t sum = st_sum[sp];
    if (idx == n) {
      acc += sum ^ (sum >> 2u);
      continue;
    }
    st_idx[sp] = idx + 1u;
    st_sum[sp] = sum;
    ++sp;
    st_idx[sp] = idx + 1u;
    st_sum[sp] = sum + items[idx];
    ++sp;
  }
  return acc;
}

uint32_t subsets_count_sum_eq(const uint32_t *items, uint32_t n, uint32_t target) {
  uint32_t limit = 1u << n;
  uint32_t hits = 0;
  for (uint32_t mask = 0; mask < limit; ++mask) {
    uint32_t sum = 0;
    for (uint32_t i = 0; i < n; ++i) {
      uint32_t sel = 0u - ((mask >> i) & 1u);
      sum += items[i] & sel;
    }
    hits += (uint32_t)(sum == target);
  }
  return hits;
}

static uint32_t subsets_cap_go(const uint32_t *items, uint32_t n,
                               uint32_t idx, uint32_t sum, uint32_t cap) {
  if (sum > cap)
    return 0u;
  if (idx == n)
    return sum;
  uint32_t a = subsets_cap_go(items, n, idx + 1u, sum, cap);
  uint32_t b = subsets_cap_go(items, n, idx + 1u, sum + items[idx], cap);
  return a > b ? a : b;
}

uint32_t subsets_max_bounded_sum(const uint32_t *items, uint32_t n, uint32_t cap) {
  return subsets_cap_go(items, n, 0u, 0u, cap);
}

int main(int argc, char **argv) {
  uint32_t items[12];
  for (uint32_t i = 0; i < 12u; ++i)
    items[i] = ((i * 5u + (uint32_t)(unsigned)argc * 3u) % 17u) + 1u;
  uint32_t n = 8u + ((uint32_t)(unsigned)argc % 3u);
  uint32_t k = 3u + ((uint32_t)(unsigned)argc % 2u);
  uint32_t submask = 0x15bu & ((1u << n) - 1u);
  uint32_t acc = 0;
  acc ^= subsets_bitmask_loop(items, n);
  acc += subsets_bitmask_lsb(items, n);
  acc ^= subsets_recursive_branch(items, n);
  acc += subsets_recursive_idx(items, n);
  acc ^= subsets_gray_order(items, n);
  acc += subsets_submasks(items, submask);
  acc ^= subsets_k_gosper(items, n, k);
  acc += subsets_k_recursive(items, n, k);
  acc ^= subsets_k_iterative(items, n, k);
  acc += subsets_explicit_stack(items, n);
  acc ^= subsets_count_sum_eq(items, n, 20u + ((uint32_t)(unsigned)argc & 7u));
  acc += subsets_max_bounded_sum(items, n, 25u + ((uint32_t)(unsigned)argc & 7u));
  return (int)((acc + (uint32_t)(unsigned char)argv[0][0]) & 0x7fu);
}
