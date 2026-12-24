#include <stddef.h>
#include <stdint.h>

typedef struct {
  size_t n_states;
  size_t n_obs;
  const int32_t *init_cost;
  const int32_t *trans_cost;
  const int32_t *emit_cost;
} HmmLogModel;

typedef struct {
  size_t n_states;
  size_t n_obs;
  const uint32_t *init_q12;
  const uint32_t *trans_q12;
  const uint32_t *emit_q12;
} HmmProbModel;

// Variants contrast min-plus vs Q12 max-product, layouts, unrolling, and banding.
int32_t viterbi_log_full_table(const HmmLogModel *m, const uint8_t *obs,
                               size_t t_len, int32_t *dp, uint8_t *bp) {
  size_t ns = m->n_states;
  for (size_t s = 0; s < ns; ++s) {
    dp[s] = m->init_cost[s] + m->emit_cost[s * m->n_obs + obs[0]];
    bp[s] = 0;
  }
  for (size_t t = 1; t < t_len; ++t) {
    for (size_t s = 0; s < ns; ++s) {
      int32_t best = INT32_MAX / 2;
      uint8_t arg = 0;
      for (size_t p = 0; p < ns; ++p) {
        int32_t cand = dp[(t - 1) * ns + p] + m->trans_cost[p * ns + s];
        if (cand < best) {
          best = cand;
          arg = (uint8_t)p;
        }
      }
      dp[t * ns + s] = best + m->emit_cost[s * m->n_obs + obs[t]];
      bp[t * ns + s] = arg;
    }
  }
  int32_t ans = dp[(t_len - 1) * ns];
  for (size_t s = 1; s < ns; ++s)
    if (dp[(t_len - 1) * ns + s] < ans)
      ans = dp[(t_len - 1) * ns + s];
  return ans;
}

int32_t viterbi_log_two_rows(const HmmLogModel *m, const uint8_t *obs,
                             size_t t_len, int32_t *prev, int32_t *curr) {
  size_t ns = m->n_states;
  for (size_t s = 0; s < ns; ++s)
    prev[s] = m->init_cost[s] + m->emit_cost[s * m->n_obs + obs[0]];
  for (size_t t = 1; t < t_len; ++t) {
    for (size_t s = 0; s < ns; ++s) {
      int32_t best = prev[0] + m->trans_cost[s];
      for (size_t p = 1; p < ns; ++p) {
        int32_t cand = prev[p] + m->trans_cost[p * ns + s];
        if (cand < best)
          best = cand;
      }
      curr[s] = best + m->emit_cost[s * m->n_obs + obs[t]];
    }
    int32_t *tmp = prev;
    prev = curr;
    curr = tmp;
  }
  int32_t ans = prev[0];
  for (size_t s = 1; s < ns; ++s)
    if (prev[s] < ans)
      ans = prev[s];
  return ans;
}

int32_t viterbi_log_col_major(const HmmLogModel *m, const uint8_t *obs,
                              size_t t_len, int32_t *prev, int32_t *curr) {
  size_t ns = m->n_states;
  for (size_t s = 0; s < ns; ++s)
    prev[s] = m->init_cost[s] + m->emit_cost[s * m->n_obs + obs[0]];
  for (size_t t = 1; t < t_len; ++t) {
    for (size_t s = 0; s < ns; ++s)
      curr[s] = INT32_MAX / 2;
    for (size_t p = 0; p < ns; ++p) {
      int32_t base = prev[p];
      for (size_t s = 0; s < ns; ++s) {
        int32_t cand = base + m->trans_cost[p * ns + s];
        if (cand < curr[s])
          curr[s] = cand;
      }
    }
    for (size_t s = 0; s < ns; ++s)
      curr[s] += m->emit_cost[s * m->n_obs + obs[t]];
    int32_t *tmp = prev;
    prev = curr;
    curr = tmp;
  }
  int32_t ans = prev[0];
  for (size_t s = 1; s < ns; ++s)
    if (prev[s] < ans)
      ans = prev[s];
  return ans;
}

int32_t viterbi_log_pointer_walk(const HmmLogModel *m, const uint8_t *obs,
                                 size_t t_len, int32_t *prev, int32_t *curr) {
  size_t ns = m->n_states;
  for (size_t s = 0; s < ns; ++s)
    prev[s] = m->init_cost[s] + m->emit_cost[s * m->n_obs + obs[0]];
  for (size_t t = 1; t < t_len; ++t) {
    for (size_t s = 0; s < ns; ++s) {
      const int32_t *tp = m->trans_cost + s;
      int32_t best = prev[0] + *tp;
      for (size_t p = 1; p < ns; ++p) {
        tp += ns;
        int32_t cand = prev[p] + *tp;
        if (cand < best)
          best = cand;
      }
      curr[s] = best + m->emit_cost[s * m->n_obs + obs[t]];
    }
    int32_t *tmp = prev;
    prev = curr;
    curr = tmp;
  }
  int32_t ans = prev[0];
  for (size_t s = 1; s < ns; ++s)
    if (prev[s] < ans)
      ans = prev[s];
  return ans;
}

int32_t viterbi_log_branchless(const HmmLogModel *m, const uint8_t *obs,
                               size_t t_len, int32_t *prev, int32_t *curr) {
  size_t ns = m->n_states;
  for (size_t s = 0; s < ns; ++s)
    prev[s] = m->init_cost[s] + m->emit_cost[s * m->n_obs + obs[0]];
  for (size_t t = 1; t < t_len; ++t) {
    for (size_t s = 0; s < ns; ++s) {
      int32_t best = prev[0] + m->trans_cost[s];
      for (size_t p = 1; p < ns; ++p) {
        int32_t cand = prev[p] + m->trans_cost[p * ns + s];
        best = cand < best ? cand : best;
      }
      curr[s] = best + m->emit_cost[s * m->n_obs + obs[t]];
    }
    int32_t *tmp = prev;
    prev = curr;
    curr = tmp;
  }
  int32_t ans = prev[0];
  for (size_t s = 1; s < ns; ++s)
    ans = prev[s] < ans ? prev[s] : ans;
  return ans;
}

int32_t viterbi_log_unrolled4(const HmmLogModel *m, const uint8_t *obs,
                              size_t t_len, int32_t *prev, int32_t *curr) {
  for (size_t s = 0; s < 4; ++s)
    prev[s] = m->init_cost[s] + m->emit_cost[s * m->n_obs + obs[0]];
  for (size_t t = 1; t < t_len; ++t) {
    for (size_t s = 0; s < 4; ++s) {
      int32_t c0 = prev[0] + m->trans_cost[0 * 4 + s];
      int32_t c1 = prev[1] + m->trans_cost[1 * 4 + s];
      int32_t c2 = prev[2] + m->trans_cost[2 * 4 + s];
      int32_t c3 = prev[3] + m->trans_cost[3 * 4 + s];
      int32_t m0 = c0 < c1 ? c0 : c1;
      int32_t m1 = c2 < c3 ? c2 : c3;
      curr[s] = (m0 < m1 ? m0 : m1) + m->emit_cost[s * m->n_obs + obs[t]];
    }
    int32_t *tmp = prev;
    prev = curr;
    curr = tmp;
  }
  int32_t m0 = prev[0] < prev[1] ? prev[0] : prev[1];
  int32_t m1 = prev[2] < prev[3] ? prev[2] : prev[3];
  return m0 < m1 ? m0 : m1;
}

int32_t viterbi_log_emit_inside(const HmmLogModel *m, const uint8_t *obs,
                                size_t t_len, int32_t *prev, int32_t *curr) {
  size_t ns = m->n_states;
  for (size_t s = 0; s < ns; ++s)
    prev[s] = m->init_cost[s] + m->emit_cost[s * m->n_obs + obs[0]];
  for (size_t t = 1; t < t_len; ++t) {
    uint8_t ot = obs[t];
    for (size_t s = 0; s < ns; ++s) {
      int32_t em = m->emit_cost[s * m->n_obs + ot];
      int32_t best = INT32_MAX / 2;
      for (size_t p = 0; p < ns; ++p) {
        int32_t cand = prev[p] + m->trans_cost[p * ns + s] + em;
        if (cand < best)
          best = cand;
      }
      curr[s] = best;
    }
    int32_t *tmp = prev;
    prev = curr;
    curr = tmp;
  }
  int32_t ans = prev[0];
  for (size_t s = 1; s < ns; ++s)
    if (prev[s] < ans)
      ans = prev[s];
  return ans;
}

int32_t viterbi_log_banded_trans(const HmmLogModel *m, const uint8_t *obs,
                                 size_t t_len, int32_t *prev, int32_t *curr) {
  size_t ns = m->n_states;
  for (size_t s = 0; s < ns; ++s)
    prev[s] = m->init_cost[s] + m->emit_cost[s * m->n_obs + obs[0]];
  for (size_t t = 1; t < t_len; ++t) {
    for (size_t s = 0; s < ns; ++s) {
      size_t p_lo = s > 0 ? s - 1 : 0;
      size_t p_hi = s + 1 < ns ? s + 1 : ns - 1;
      int32_t best = INT32_MAX / 2;
      for (size_t p = p_lo; p <= p_hi; ++p) {
        int32_t cand = prev[p] + m->trans_cost[p * ns + s];
        if (cand < best)
          best = cand;
      }
      curr[s] = best + m->emit_cost[s * m->n_obs + obs[t]];
    }
    int32_t *tmp = prev;
    prev = curr;
    curr = tmp;
  }
  int32_t ans = prev[0];
  for (size_t s = 1; s < ns; ++s)
    if (prev[s] < ans)
      ans = prev[s];
  return ans;
}

uint32_t viterbi_prob_q12(const HmmProbModel *m, const uint8_t *obs,
                          size_t t_len, uint32_t *prev, uint32_t *curr) {
  size_t ns = m->n_states;
  for (size_t s = 0; s < ns; ++s)
    prev[s] = (uint32_t)(((uint64_t)m->init_q12[s] * m->emit_q12[s * m->n_obs + obs[0]]) >> 12);
  for (size_t t = 1; t < t_len; ++t) {
    uint32_t max_row = 0;
    for (size_t s = 0; s < ns; ++s) {
      uint32_t best = 0;
      for (size_t p = 0; p < ns; ++p) {
        uint32_t c = (uint32_t)(((uint64_t)prev[p] * m->trans_q12[p * ns + s]) >> 12);
        best = c > best ? c : best;
      }
      curr[s] = (uint32_t)(((uint64_t)best * m->emit_q12[s * m->n_obs + obs[t]]) >> 12);
      max_row = curr[s] > max_row ? curr[s] : max_row;
    }
    while (max_row > 0 && max_row < 2048u) {
      for (size_t s = 0; s < ns; ++s)
        curr[s] <<= 1;
      max_row <<= 1;
    }
    uint32_t *tmp = prev;
    prev = curr;
    curr = tmp;
  }
  uint32_t ans = prev[0];
  for (size_t s = 1; s < ns; ++s)
    ans = prev[s] > ans ? prev[s] : ans;
  return ans;
}

uint32_t viterbi_log_backtrace_hash(const int32_t *dp_last, const uint8_t *bp,
                                    size_t ns, size_t t_len, uint8_t *path) {
  size_t best_s = 0;
  for (size_t s = 1; s < ns; ++s)
    if (dp_last[s] < dp_last[best_s])
      best_s = s;
  path[t_len - 1] = (uint8_t)best_s;
  for (size_t t = t_len - 1; t > 0; --t)
    path[t - 1] = bp[t * ns + path[t]];
  uint32_t hash = 0;
  for (size_t t = 0; t < t_len; ++t)
    hash = hash * 31u + (uint32_t)(path[t] + 1u);
  return hash;
}

int32_t viterbi_log_second_best(const HmmLogModel *m, const uint8_t *obs,
                                size_t t_len, int32_t *prev, int32_t *curr) {
  viterbi_log_two_rows(m, obs, t_len, prev, curr);
  int32_t first = INT32_MAX / 2;
  int32_t second = INT32_MAX / 2;
  for (size_t s = 0; s < m->n_states; ++s) {
    int32_t v = prev[s];
    if (v < first) {
      second = first;
      first = v;
    } else if (v < second) {
      second = v;
    }
  }
  return second - first;
}

int32_t viterbi_log_transposed(const HmmLogModel *m,
                               const int32_t *trans_t, const uint8_t *obs,
                               size_t t_len, int32_t *prev, int32_t *curr) {
  size_t ns = m->n_states;
  for (size_t s = 0; s < ns; ++s)
    prev[s] = m->init_cost[s] + m->emit_cost[s * m->n_obs + obs[0]];
  for (size_t t = 1; t < t_len; ++t) {
    for (size_t s = 0; s < ns; ++s) {
      const int32_t *col = trans_t + s * ns;
      int32_t best = prev[0] + col[0];
      for (size_t p = 1; p < ns; ++p) {
        int32_t cand = prev[p] + col[p];
        if (cand < best)
          best = cand;
      }
      curr[s] = best + m->emit_cost[s * m->n_obs + obs[t]];
    }
    int32_t *tmp = prev;
    prev = curr;
    curr = tmp;
  }
  int32_t ans = prev[0];
  for (size_t s = 1; s < ns; ++s)
    if (prev[s] < ans)
      ans = prev[s];
  return ans;
}

int main(int argc, char **argv) {
  int32_t init_c[4], trans_c[16], trans_t[16], emit_c[32];
  uint32_t init_q[4], trans_q[16], emit_q[32];
  uint8_t obs[16], bp[16 * 4], path[16];
  int32_t dp[16 * 4], r0[4], r1[4];
  uint32_t q0[4], q1[4];
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];
  for (size_t s = 0; s < 4; ++s) {
    init_c[s] = (int32_t)(1u + ((seed + (uint32_t)s * 3u) & 7u));
    init_q[s] = 1024u + ((seed + (uint32_t)s * 127u) & 1023u);
    for (size_t p = 0; p < 4; ++p) {
      int32_t c = (int32_t)(1u + ((seed + (uint32_t)(p * 5 + s * 3)) & 15u));
      trans_c[p * 4 + s] = c;
      trans_t[s * 4 + p] = c;
      trans_q[p * 4 + s] = 512u + ((seed + (uint32_t)(p * 193 + s * 71)) & 1023u);
    }
    for (size_t o = 0; o < 8; ++o) {
      emit_c[s * 8 + o] = (int32_t)(1u + ((seed + (uint32_t)(s * 7 + o * 5)) & 15u));
      emit_q[s * 8 + o] = 1024u + ((seed + (uint32_t)(s * 97 + o * 131)) & 2047u);
    }
  }
  for (size_t t = 0; t < 16; ++t)
    obs[t] = (uint8_t)((seed + (uint32_t)t * 3u) & 7u);
  HmmLogModel lm = {4, 8, init_c, trans_c, emit_c};
  HmmProbModel pm = {4, 8, init_q, trans_q, emit_q};
  int32_t acc = viterbi_log_full_table(&lm, obs, 16, dp, bp);
  acc += viterbi_log_two_rows(&lm, obs, 16, r0, r1);
  acc += viterbi_log_col_major(&lm, obs, 16, r0, r1);
  acc += viterbi_log_pointer_walk(&lm, obs, 16, r0, r1);
  acc += viterbi_log_branchless(&lm, obs, 16, r0, r1);
  acc += viterbi_log_unrolled4(&lm, obs, 16, r0, r1);
  acc += viterbi_log_emit_inside(&lm, obs, 16, r0, r1);
  acc += viterbi_log_banded_trans(&lm, obs, 16, r0, r1);
  uint32_t pq = viterbi_prob_q12(&pm, obs, 16, q0, q1);
  uint32_t bh = viterbi_log_backtrace_hash(dp + 15 * 4, bp, 4, 16, path);
  acc += viterbi_log_second_best(&lm, obs, 16, r0, r1);
  acc += viterbi_log_transposed(&lm, trans_t, obs, 16, r0, r1);
  return (int)((((uint32_t)acc ^ pq ^ bh) + (uint32_t)(unsigned char)argv[0][0]) &
               0x7fu);
}
