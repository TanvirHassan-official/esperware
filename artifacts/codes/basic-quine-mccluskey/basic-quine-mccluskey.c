#include <stddef.h>
#include <stdint.h>

struct implicant {
  uint8_t bits;
  uint8_t dash;
};

// Contrast: popcount (Kernighan/shift), combine test (xor/scan), pass (all-pairs/grouped), primes, essential, row/col dominance, greedy cover.
uint8_t qm_popcount_kernighan(uint8_t x) {
  uint8_t count = 0;
  while (x != 0u) {
    x = (uint8_t)(x & (uint8_t)(x - 1u));
    ++count;
  }
  return count;
}

uint8_t qm_popcount_shift(uint8_t x, size_t n_vars) {
  uint8_t count = 0;
  for (size_t i = 0; i < n_vars; ++i) {
    count = (uint8_t)(count + (uint8_t)(((uint32_t)x >> i) & 1u));
  }
  return count;
}

uint8_t qm_can_combine_xor(struct implicant a, struct implicant b) {
  if (a.dash != b.dash)
    return 0u;
  uint8_t diff = (uint8_t)((a.bits ^ b.bits) & (uint8_t)(~a.dash));
  return (uint8_t)(diff != 0u && (diff & (uint8_t)(diff - 1u)) == 0u);
}

uint8_t qm_can_combine_scan(struct implicant a, struct implicant b,
                            size_t n_vars) {
  if (a.dash != b.dash)
    return 0u;
  uint8_t diffs = 0;
  for (size_t i = 0; i < n_vars; ++i) {
    if ((((uint32_t)a.dash >> i) & 1u) != 0u)
      continue;
    if ((((uint32_t)(a.bits ^ b.bits) >> i) & 1u) != 0u)
      ++diffs;
  }
  return (uint8_t)(diffs == 1u);
}

uint8_t qm_implicant_covers(struct implicant imp, uint8_t minterm) {
  return (uint8_t)(((minterm ^ imp.bits) & (uint8_t)(~imp.dash)) == 0u);
}

uint32_t qm_coverage_mask(struct implicant imp, size_t n_vars) {
  size_t total = (size_t)1u << n_vars;
  uint32_t mask = 0;
  for (size_t m = 0; m < total; ++m) {
    if (qm_implicant_covers(imp, (uint8_t)m) != 0u)
      mask |= 1u << m;
  }
  return mask;
}

static size_t qm_push_unique(struct implicant *out, size_t count, size_t cap,
                             struct implicant item) {
  for (size_t i = 0; i < count; ++i) {
    if (out[i].bits == item.bits && out[i].dash == item.dash)
      return count;
  }
  if (count < cap)
    out[count++] = item;
  return count;
}

size_t qm_combine_pass_all(const struct implicant *in, size_t in_count,
                           uint8_t *used, struct implicant *out,
                           size_t out_cap) {
  for (size_t i = 0; i < in_count; ++i)
    used[i] = 0;
  size_t out_count = 0;
  for (size_t i = 0; i < in_count; ++i) {
    for (size_t j = i + 1u; j < in_count; ++j) {
      if (qm_can_combine_xor(in[i], in[j]) != 0u) {
        used[i] = 1u;
        used[j] = 1u;
        struct implicant merged;
        merged.bits = (uint8_t)(in[i].bits & in[j].bits);
        merged.dash = (uint8_t)(in[i].dash | (in[i].bits ^ in[j].bits));
        out_count = qm_push_unique(out, out_count, out_cap, merged);
      }
    }
  }
  return out_count;
}

size_t qm_combine_pass_grouped(const struct implicant *in, size_t in_count,
                               size_t n_vars, struct implicant *out,
                               size_t out_cap) {
  uint8_t groups[6][64];
  size_t gsize[6];
  for (size_t g = 0; g <= n_vars; ++g)
    gsize[g] = 0;
  for (size_t i = 0; i < in_count; ++i) {
    uint8_t ones = qm_popcount_kernighan(in[i].bits);
    if (ones <= (uint8_t)n_vars && gsize[ones] < 64u)
      groups[ones][gsize[ones]++] = (uint8_t)i;
  }
  size_t out_count = 0;
  for (size_t g = 0; g < n_vars; ++g) {
    for (size_t i = 0; i < gsize[g]; ++i) {
      struct implicant a = in[groups[g][i]];
      for (size_t j = 0; j < gsize[g + 1u]; ++j) {
        struct implicant b = in[groups[g + 1u][j]];
        if (qm_can_combine_scan(a, b, n_vars) != 0u) {
          struct implicant merged;
          merged.bits = (uint8_t)(a.bits & b.bits);
          merged.dash = (uint8_t)(a.dash | (a.bits ^ b.bits));
          out_count = qm_push_unique(out, out_count, out_cap, merged);
        }
      }
    }
  }
  return out_count;
}

size_t qm_find_primes(uint32_t minterm_mask, size_t n_vars,
                      struct implicant *primes, size_t max_primes) {
  struct implicant cur[64];
  struct implicant next[64];
  uint8_t used[64];
  size_t cur_count = 0;
  size_t p_count = 0;
  size_t total = (size_t)1u << n_vars;
  for (size_t m = 0; m < total; ++m) {
    if (((minterm_mask >> m) & 1u) != 0u)
      cur[cur_count++] = (struct implicant){(uint8_t)m, 0u};
  }
  while (cur_count > 0) {
    size_t next_count = qm_combine_pass_all(cur, cur_count, used, next, 64u);
    for (size_t i = 0; i < cur_count; ++i) {
      if (used[i] == 0u)
        p_count = qm_push_unique(primes, p_count, max_primes, cur[i]);
    }
    for (size_t i = 0; i < next_count; ++i)
      cur[i] = next[i];
    cur_count = next_count;
  }
  return p_count;
}

uint32_t qm_find_essential(const uint32_t *prime_cov, size_t n_primes,
                           uint32_t required_mask, uint32_t *covered_out) {
  uint32_t essential = 0;
  uint32_t covered = 0;
  for (size_t m = 0; m < 32u; ++m) {
    if (((required_mask >> m) & 1u) == 0u)
      continue;
    size_t hits = 0;
    size_t owner = 0;
    for (size_t p = 0; p < n_primes; ++p) {
      if (((prime_cov[p] >> m) & 1u) != 0u) {
        ++hits;
        owner = p;
      }
    }
    if (hits == 1u) {
      essential |= 1u << (owner & 31u);
      covered |= prime_cov[owner];
    }
  }
  *covered_out = covered;
  return essential;
}

uint32_t qm_row_dominance_mask(const uint32_t *prime_cov, size_t n_primes,
                               uint32_t uncovered) {
  uint32_t alive = (1u << n_primes) - 1u;
  for (size_t i = 0; i < n_primes; ++i) {
    if (((alive >> i) & 1u) == 0u)
      continue;
    uint32_t ci = prime_cov[i] & uncovered;
    for (size_t j = 0; j < n_primes; ++j) {
      if (i == j || ((alive >> j) & 1u) == 0u)
        continue;
      uint32_t cj = prime_cov[j] & uncovered;
      if ((ci & cj) == ci && (ci != cj || i > j)) {
        alive &= ~(1u << i);
        break;
      }
    }
  }
  return alive;
}

uint32_t qm_col_dominance_mask(const uint32_t *prime_cov, size_t n_primes,
                               uint32_t uncovered) {
  uint32_t keep = uncovered;
  for (size_t a = 0; a < 16u; ++a) {
    if (((keep >> a) & 1u) == 0u)
      continue;
    uint32_t pa = 0;
    for (size_t p = 0; p < n_primes; ++p)
      pa |= (((prime_cov[p] >> a) & 1u) << (p & 31u));
    for (size_t b = 0; b < 16u; ++b) {
      if (a == b || ((keep >> b) & 1u) == 0u)
        continue;
      uint32_t pb = 0;
      for (size_t p = 0; p < n_primes; ++p)
        pb |= (((prime_cov[p] >> b) & 1u) << (p & 31u));
      if ((pa & pb) == pb && (pa != pb || a > b)) {
        keep &= ~(1u << a);
        break;
      }
    }
  }
  return keep;
}

size_t qm_greedy_cover(const uint32_t *prime_cov, size_t n_primes,
                       uint32_t uncovered, uint32_t *selected_out) {
  uint32_t selected = 0;
  size_t count = 0;
  while (uncovered != 0u) {
    size_t best = n_primes;
    size_t best_gain = 0;
    for (size_t p = 0; p < n_primes; ++p) {
      uint32_t gmask = prime_cov[p] & uncovered;
      size_t gain = 0;
      while (gmask != 0u) {
        gmask &= gmask - 1u;
        ++gain;
      }
      if (gain > best_gain) {
        best_gain = gain;
        best = p;
      }
    }
    if (best == n_primes)
      break;
    selected |= 1u << (best & 31u);
    uncovered &= ~prime_cov[best];
    ++count;
  }
  *selected_out = selected;
  return count;
}

int main(int argc, char **argv) {
  const size_t n_vars = 4;
  uint32_t seed = (uint32_t)(argc > 0 ? argc : 1) + (uint8_t)argv[0][0];
  uint32_t minterm_mask = 0;
  for (size_t m = 0; m < 16u; ++m) {
    if (((seed + m * 5u + (m >> 1)) % 3u) != 0u)
      minterm_mask |= 1u << m;
  }

  struct implicant primes[32];
  size_t n_primes = qm_find_primes(minterm_mask, n_vars, primes, 32u);
  if (n_primes > 24u)
    n_primes = 24u;

  struct implicant grouped_in[16];
  size_t g_in = 0;
  for (size_t m = 0; m < 16u; ++m) {
    if (((minterm_mask >> m) & 1u) != 0u)
      grouped_in[g_in++] = (struct implicant){(uint8_t)m, 0u};
  }
  struct implicant grouped_out[64];
  size_t g_out =
      qm_combine_pass_grouped(grouped_in, g_in, n_vars, grouped_out, 64u);

  uint32_t prime_cov[32];
  for (size_t p = 0; p < n_primes; ++p)
    prime_cov[p] = qm_coverage_mask(primes[p], n_vars);

  uint32_t covered = 0;
  uint32_t essential =
      qm_find_essential(prime_cov, n_primes, minterm_mask, &covered);
  uint32_t uncovered = minterm_mask & ~covered;
  uint32_t row_alive = qm_row_dominance_mask(prime_cov, n_primes, uncovered);
  uint32_t col_keep = qm_col_dominance_mask(prime_cov, n_primes, uncovered);
  uint32_t greedy_sel = 0;
  size_t greedy_cnt =
      qm_greedy_cover(prime_cov, n_primes, uncovered, &greedy_sel);

  uint32_t acc = (uint32_t)(n_primes + g_out + greedy_cnt);
  acc ^= qm_popcount_shift((uint8_t)(seed & 0x0fu), n_vars);
  acc += essential;
  acc ^= row_alive;
  acc += col_keep;
  acc ^= greedy_sel;
  for (size_t p = 0; p < n_primes; ++p)
    acc += (uint32_t)(primes[p].bits ^ (primes[p].dash << 4u));
  return (int)((acc + (uint32_t)(argv[0][0] == 0)) & 0x7fu);
}
