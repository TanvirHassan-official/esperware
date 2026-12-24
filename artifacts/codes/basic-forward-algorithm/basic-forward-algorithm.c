#include <stddef.h>
#include <stdint.h>

typedef struct {
  size_t n_states;
  size_t n_obs;
  const uint32_t *init_q12;
  const uint32_t *trans_q12;
  const uint32_t *emit_q12;
} FwdProbModel;

typedef struct {
  size_t n_states;
  size_t n_obs;
  const int32_t *init_log;
  const int32_t *trans_log;
  const int32_t *emit_log;
} FwdLogModel;

typedef struct {
  uint32_t mant;
  int32_t shift_exp;
} FwdScaled;

// Variants contrast Q12, exact modulo, rescaling, log-sum-exp, and loop layout.
uint32_t fwd_q12_full_table(const FwdProbModel *m, const uint8_t *obs,
                            size_t t_len, uint32_t *alpha) {
  size_t ns = m->n_states;
  for (size_t s = 0; s < ns; ++s)
    alpha[s] = (uint32_t)(((uint64_t)m->init_q12[s] *
                           m->emit_q12[s * m->n_obs + obs[0]]) >>
                          12);
  for (size_t t = 1; t < t_len; ++t) {
    for (size_t s = 0; s < ns; ++s) {
      uint64_t sum = 0;
      for (size_t p = 0; p < ns; ++p)
        sum += (uint64_t)alpha[(t - 1) * ns + p] * m->trans_q12[p * ns + s];
      uint32_t scaled = (uint32_t)(sum >> 12);
      alpha[t * ns + s] =
          (uint32_t)(((uint64_t)scaled * m->emit_q12[s * m->n_obs + obs[t]]) >>
                     12);
    }
  }
  uint32_t total = 0;
  for (size_t s = 0; s < ns; ++s)
    total += alpha[(t_len - 1) * ns + s];
  return total;
}

uint32_t fwd_q12_two_rows(const FwdProbModel *m, const uint8_t *obs,
                          size_t t_len, uint32_t *prev, uint32_t *curr) {
  size_t ns = m->n_states;
  for (size_t s = 0; s < ns; ++s)
    prev[s] = (uint32_t)(((uint64_t)m->init_q12[s] *
                          m->emit_q12[s * m->n_obs + obs[0]]) >>
                         12);
  for (size_t t = 1; t < t_len; ++t) {
    for (size_t s = 0; s < ns; ++s) {
      uint64_t sum = 0;
      for (size_t p = 0; p < ns; ++p)
        sum += (uint64_t)prev[p] * m->trans_q12[p * ns + s];
      curr[s] = (uint32_t)(((sum >> 12) * m->emit_q12[s * m->n_obs + obs[t]]) >>
                           12);
    }
    uint32_t *tmp = prev;
    prev = curr;
    curr = tmp;
  }
  uint32_t total = 0;
  for (size_t s = 0; s < ns; ++s)
    total += prev[s];
  return total;
}

uint32_t fwd_q12_push_order(const FwdProbModel *m, const uint8_t *obs,
                            size_t t_len, uint32_t *prev, uint32_t *curr) {
  size_t ns = m->n_states;
  for (size_t s = 0; s < ns; ++s)
    prev[s] = (uint32_t)(((uint64_t)m->init_q12[s] *
                          m->emit_q12[s * m->n_obs + obs[0]]) >>
                         12);
  for (size_t t = 1; t < t_len; ++t) {
    for (size_t s = 0; s < ns; ++s)
      curr[s] = 0;
    for (size_t p = 0; p < ns; ++p) {
      uint64_t base = prev[p];
      for (size_t s = 0; s < ns; ++s)
        curr[s] += (uint32_t)((base * m->trans_q12[p * ns + s]) >> 12);
    }
    for (size_t s = 0; s < ns; ++s)
      curr[s] = (uint32_t)(((uint64_t)curr[s] *
                            m->emit_q12[s * m->n_obs + obs[t]]) >>
                           12);
    uint32_t *tmp = prev;
    prev = curr;
    curr = tmp;
  }
  uint32_t total = 0;
  for (size_t s = 0; s < ns; ++s)
    total += prev[s];
  return total;
}

uint32_t fwd_q12_transposed_trans(const FwdProbModel *m,
                                  const uint32_t *trans_t, const uint8_t *obs,
                                  size_t t_len, uint32_t *prev,
                                  uint32_t *curr) {
  size_t ns = m->n_states;
  for (size_t s = 0; s < ns; ++s)
    prev[s] = (uint32_t)(((uint64_t)m->init_q12[s] *
                          m->emit_q12[s * m->n_obs + obs[0]]) >>
                         12);
  for (size_t t = 1; t < t_len; ++t) {
    for (size_t s = 0; s < ns; ++s) {
      const uint32_t *col = trans_t + s * ns;
      uint64_t sum = 0;
      for (size_t p = 0; p < ns; ++p)
        sum += (uint64_t)prev[p] * col[p];
      curr[s] = (uint32_t)(((sum >> 12) * m->emit_q12[s * m->n_obs + obs[t]]) >>
                           12);
    }
    uint32_t *tmp = prev;
    prev = curr;
    curr = tmp;
  }
  uint32_t total = 0;
  for (size_t s = 0; s < ns; ++s)
    total += prev[s];
  return total;
}

uint32_t fwd_q12_pointer_walk(const FwdProbModel *m, const uint8_t *obs,
                              size_t t_len, uint32_t *prev, uint32_t *curr) {
  size_t ns = m->n_states;
  for (size_t s = 0; s < ns; ++s)
    prev[s] = (uint32_t)(((uint64_t)m->init_q12[s] *
                          m->emit_q12[s * m->n_obs + obs[0]]) >>
                         12);
  for (size_t t = 1; t < t_len; ++t) {
    for (size_t s = 0; s < ns; ++s) {
      const uint32_t *tp = m->trans_q12 + s;
      uint64_t sum = 0;
      for (size_t p = 0; p < ns; ++p) {
        sum += (uint64_t)prev[p] * *tp;
        tp += ns;
      }
      curr[s] = (uint32_t)(((sum >> 12) * m->emit_q12[s * m->n_obs + obs[t]]) >>
                           12);
    }
    uint32_t *tmp = prev;
    prev = curr;
    curr = tmp;
  }
  uint32_t total = 0;
  for (size_t s = 0; s < ns; ++s)
    total += prev[s];
  return total;
}

uint32_t fwd_q12_unrolled4(const FwdProbModel *m, const uint8_t *obs,
                           size_t t_len, uint32_t *prev, uint32_t *curr) {
  for (size_t s = 0; s < 4; ++s)
    prev[s] = (uint32_t)(((uint64_t)m->init_q12[s] *
                          m->emit_q12[s * m->n_obs + obs[0]]) >>
                         12);
  for (size_t t = 1; t < t_len; ++t) {
    uint8_t ot = obs[t];
    for (size_t s = 0; s < 4; ++s) {
      uint64_t sum = (uint64_t)prev[0] * m->trans_q12[0 * 4 + s] +
                     (uint64_t)prev[1] * m->trans_q12[1 * 4 + s] +
                     (uint64_t)prev[2] * m->trans_q12[2 * 4 + s] +
                     (uint64_t)prev[3] * m->trans_q12[3 * 4 + s];
      curr[s] =
          (uint32_t)(((sum >> 12) * m->emit_q12[s * m->n_obs + ot]) >> 12);
    }
    uint32_t *tmp = prev;
    prev = curr;
    curr = tmp;
  }
  return prev[0] + prev[1] + prev[2] + prev[3];
}

FwdScaled fwd_q12_rescaled(const FwdProbModel *m, const uint8_t *obs,
                           size_t t_len, uint32_t *prev, uint32_t *curr) {
  size_t ns = m->n_states;
  int32_t shift_exp = 0;
  for (size_t s = 0; s < ns; ++s)
    prev[s] = (uint32_t)(((uint64_t)m->init_q12[s] * m->emit_q12[s * m->n_obs + obs[0]]) >> 12);
  for (size_t t = 1; t < t_len; ++t) {
    uint32_t row_sum = 0;
    for (size_t s = 0; s < ns; ++s) {
      uint64_t sum = 0;
      for (size_t p = 0; p < ns; ++p)
        sum += (uint64_t)prev[p] * m->trans_q12[p * ns + s];
      curr[s] = (uint32_t)(((sum >> 12) * m->emit_q12[s * m->n_obs + obs[t]]) >> 12);
      row_sum += curr[s];
    }
    for (; row_sum > 0 && row_sum < 4096u; row_sum <<= 1, --shift_exp)
      for (size_t s = 0; s < ns; ++s)
        curr[s] <<= 1;
    for (; row_sum > 16384u; row_sum >>= 1, ++shift_exp)
      for (size_t s = 0; s < ns; ++s)
        curr[s] >>= 1;
    uint32_t *tmp = prev;
    prev = curr;
    curr = tmp;
  }
  uint32_t total = 0;
  for (size_t s = 0; s < ns; ++s)
    total += prev[s];
  return (FwdScaled){total, shift_exp};
}

uint32_t fwd_q12_banded_trans(const FwdProbModel *m, const uint8_t *obs,
                              size_t t_len, uint32_t *prev, uint32_t *curr) {
  size_t ns = m->n_states;
  for (size_t s = 0; s < ns; ++s)
    prev[s] = (uint32_t)(((uint64_t)m->init_q12[s] *
                          m->emit_q12[s * m->n_obs + obs[0]]) >>
                         12);
  for (size_t t = 1; t < t_len; ++t) {
    for (size_t s = 0; s < ns; ++s) {
      size_t p_lo = s > 0 ? s - 1 : 0;
      size_t p_hi = s + 1 < ns ? s + 1 : ns - 1;
      uint64_t sum = 0;
      for (size_t p = p_lo; p <= p_hi; ++p)
        sum += (uint64_t)prev[p] * m->trans_q12[p * ns + s];
      curr[s] = (uint32_t)(((sum >> 12) * m->emit_q12[s * m->n_obs + obs[t]]) >>
                           12);
    }
    uint32_t *tmp = prev;
    prev = curr;
    curr = tmp;
  }
  uint32_t total = 0;
  for (size_t s = 0; s < ns; ++s)
    total += prev[s];
  return total;
}

uint64_t fwd_q12_mod_exact(const FwdProbModel *m, const uint8_t *obs,
                           size_t t_len, uint64_t *prev, uint64_t *curr) {
  const uint64_t mod = 1000000007ULL;
  size_t ns = m->n_states;
  for (size_t s = 0; s < ns; ++s)
    prev[s] = ((uint64_t)m->init_q12[s] * m->emit_q12[s * m->n_obs + obs[0]]) %
              mod;
  for (size_t t = 1; t < t_len; ++t) {
    for (size_t s = 0; s < ns; ++s) {
      uint64_t sum = 0;
      for (size_t p = 0; p < ns; ++p)
        sum = (sum + (prev[p] * m->trans_q12[p * ns + s]) % mod) % mod;
      curr[s] = (sum * m->emit_q12[s * m->n_obs + obs[t]]) % mod;
    }
    uint64_t *tmp = prev;
    prev = curr;
    curr = tmp;
  }
  uint64_t total = 0;
  for (size_t s = 0; s < ns; ++s)
    total = (total + prev[s]) % mod;
  return total;
}

int32_t fwd_logsum_approx(const FwdLogModel *m, const uint8_t *obs,
                          size_t t_len, int32_t *prev, int32_t *curr) {
  const int32_t bonus[8] = {10, 7, 5, 3, 2, 1, 1, 0};
  size_t ns = m->n_states;
  for (size_t s = 0; s < ns; ++s)
    prev[s] = m->init_log[s] + m->emit_log[s * m->n_obs + obs[0]];
  for (size_t t = 1; t < t_len; ++t) {
    for (size_t s = 0; s < ns; ++s) {
      int32_t acc = prev[0] + m->trans_log[s];
      for (size_t p = 1; p < ns; ++p) {
        int32_t cand = prev[p] + m->trans_log[p * ns + s];
        int32_t lo = acc < cand ? acc : cand;
        int32_t hi = acc > cand ? acc : cand;
        int32_t diff = hi - lo;
        int32_t sub = diff < 8 ? bonus[diff] : 0;
        acc = lo > sub ? lo - sub : 0;
      }
      curr[s] = acc + m->emit_log[s * m->n_obs + obs[t]];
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

uint32_t fwd_q12_early_emit(const FwdProbModel *m, const uint8_t *obs,
                            size_t t_len, uint32_t *prev, uint32_t *curr) {
  size_t ns = m->n_states;
  for (size_t s = 0; s < ns; ++s)
    prev[s] = (uint32_t)(((uint64_t)m->init_q12[s] *
                          m->emit_q12[s * m->n_obs + obs[0]]) >>
                         12);
  for (size_t t = 1; t < t_len; ++t) {
    uint8_t ot = obs[t];
    for (size_t s = 0; s < ns; ++s) {
      uint64_t em = m->emit_q12[s * m->n_obs + ot];
      uint32_t sum = 0;
      for (size_t p = 0; p < ns; ++p) {
        uint64_t tr = ((uint64_t)prev[p] * m->trans_q12[p * ns + s]) >> 12;
        sum += (uint32_t)((tr * em) >> 12);
      }
      curr[s] = sum;
    }
    uint32_t *tmp = prev;
    prev = curr;
    curr = tmp;
  }
  uint32_t total = 0;
  for (size_t s = 0; s < ns; ++s)
    total += prev[s];
  return total;
}

uint32_t fwd_alpha_row_concentration(const uint32_t *alpha_row, size_t ns) {
  uint32_t sum = 0;
  uint32_t peak = 0;
  for (size_t s = 0; s < ns; ++s) {
    uint32_t v = alpha_row[s];
    sum += v;
    peak = v > peak ? v : peak;
  }
  return sum > 0 ? (uint32_t)(((uint64_t)peak << 12) / sum) : 0u;
}

int main(int argc, char **argv) {
  uint32_t init_q[4], trans_q[16], trans_t[16], emit_q[32];
  int32_t init_l[4], trans_l[16], emit_l[32];
  uint8_t obs[12];
  uint32_t alpha[12 * 4], q0[4], q1[4];
  uint64_t u0[4], u1[4];
  int32_t l0[4], l1[4];
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];
  for (size_t s = 0; s < 4; ++s) {
    init_q[s] = 1024u + ((seed + (uint32_t)s * 113u) & 511u);
    init_l[s] = (int32_t)(12u + ((seed + (uint32_t)s * 3u) & 7u));
    for (size_t p = 0; p < 4; ++p) {
      uint32_t tr = 768u + ((seed + (uint32_t)(p * 89 + s * 61)) & 511u);
      trans_q[p * 4 + s] = tr;
      trans_t[s * 4 + p] = tr;
      trans_l[p * 4 + s] = (int32_t)(10u + ((seed + (uint32_t)(p * 5 + s * 3)) & 15u));
    }
    for (size_t o = 0; o < 8; ++o) {
      emit_q[s * 8 + o] = 2048u + ((seed + (uint32_t)(s * 97 + o * 131)) & 1023u);
      emit_l[s * 8 + o] = (int32_t)(8u + ((seed + (uint32_t)(s * 7 + o * 5)) & 15u));
    }
  }
  for (size_t t = 0; t < 12; ++t)
    obs[t] = (uint8_t)((seed + (uint32_t)t * 5u) & 7u);
  FwdProbModel pm = {4, 8, init_q, trans_q, emit_q};
  FwdLogModel lm = {4, 8, init_l, trans_l, emit_l};
  uint32_t acc = fwd_q12_full_table(&pm, obs, 12, alpha);
  acc += fwd_q12_two_rows(&pm, obs, 12, q0, q1);
  acc += fwd_q12_push_order(&pm, obs, 12, q0, q1);
  acc += fwd_q12_transposed_trans(&pm, trans_t, obs, 12, q0, q1);
  acc += fwd_q12_pointer_walk(&pm, obs, 12, q0, q1);
  acc += fwd_q12_unrolled4(&pm, obs, 12, q0, q1);
  FwdScaled sc = fwd_q12_rescaled(&pm, obs, 12, q0, q1);
  acc += sc.mant ^ (uint32_t)sc.shift_exp;
  acc += fwd_q12_banded_trans(&pm, obs, 12, q0, q1);
  acc += (uint32_t)(fwd_q12_mod_exact(&pm, obs, 12, u0, u1) & 0xffffu);
  acc += (uint32_t)fwd_logsum_approx(&lm, obs, 12, l0, l1);
  acc += fwd_q12_early_emit(&pm, obs, 12, q0, q1);
  acc += fwd_alpha_row_concentration(alpha + 11 * 4, 4);
  return (int)((acc + (uint32_t)(unsigned char)argv[0][0]) & 0x7fu);
}
