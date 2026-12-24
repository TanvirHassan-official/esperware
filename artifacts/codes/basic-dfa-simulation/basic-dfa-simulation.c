#include <stddef.h>
#include <stdint.h>

struct dfa_edge {
  uint8_t sym;
  uint8_t next;
};

// Contrast: transition dispatch (table/switch/packed/sparse), accept (mask/array), unroll/dead-exit/equiv/longest/min.
uint8_t dfa_step_table(uint8_t state, uint8_t sym, const uint8_t *trans,
                       size_t alpha) {
  return trans[(size_t)state * alpha + sym];
}

uint8_t dfa_step_switch(uint8_t state, uint8_t sym) {
  switch (state) {
  case 0:
    return sym == 0 ? 1 : (sym == 1 ? 2 : 0);
  case 1:
    return sym == 1 ? 3 : (sym == 2 ? 4 : 1);
  case 2:
    return sym == 0 ? 4 : (sym == 3 ? 5 : 2);
  case 3:
    return sym == 2 ? 6 : (sym == 3 ? 0 : 1);
  case 4:
    return sym == 3 ? 6 : (sym == 0 ? 2 : 5);
  case 5:
    return sym == 1 ? 6 : (sym == 2 ? 0 : 7);
  case 6:
    return sym == 0 ? 6 : (sym == 1 ? 6 : 7);
  default:
    return 7;
  }
}

uint8_t dfa_step_packed(uint8_t state, uint8_t sym, const uint32_t *rows) {
  return (uint8_t)((rows[state] >> ((uint32_t)(sym & 7u) * 4u)) & 0xfu);
}

uint8_t dfa_step_sparse(uint8_t state, uint8_t sym, const uint16_t *row_off,
                        const struct dfa_edge *edges, uint8_t fallback) {
  uint16_t lo = row_off[state];
  uint16_t hi = row_off[state + 1u];
  for (uint16_t i = lo; i < hi; ++i) {
    if (edges[i].sym == sym)
      return edges[i].next;
  }
  return fallback;
}

uint32_t dfa_run_table(uint8_t start, const uint8_t *input, size_t len,
                       const uint8_t *trans, size_t alpha,
                       uint32_t accept_mask) {
  uint8_t s = start;
  for (size_t i = 0; i < len; ++i)
    s = trans[(size_t)s * alpha + input[i]];
  return ((accept_mask >> s) & 1u) | ((uint32_t)s << 1);
}

uint32_t dfa_run_pointer(uint8_t start, const uint8_t *input, size_t len,
                         const uint8_t *trans, size_t alpha,
                         uint32_t accept_mask) {
  uint8_t s = start;
  const uint8_t *end = input + len;
  for (const uint8_t *p = input; p < end; ++p)
    s = trans[(size_t)s * alpha + *p];
  return ((accept_mask >> s) & 1u) | ((uint32_t)s << 1);
}

uint32_t dfa_run_unrolled2(uint8_t start, const uint8_t *input, size_t len,
                           const uint8_t *trans, size_t alpha,
                           uint32_t accept_mask) {
  uint8_t s = start;
  size_t i = 0;
  for (; i + 1u < len; i += 2u) {
    s = trans[(size_t)s * alpha + input[i]];
    s = trans[(size_t)s * alpha + input[i + 1u]];
  }
  if (i < len)
    s = trans[(size_t)s * alpha + input[i]];
  return ((accept_mask >> s) & 1u) | ((uint32_t)s << 1);
}

uint32_t dfa_run_dead_exit(uint8_t start, const uint8_t *input, size_t len,
                           const uint8_t *trans, size_t alpha,
                           uint8_t dead_state, uint32_t accept_mask) {
  uint8_t s = start;
  for (size_t i = 0; i < len; ++i) {
    s = trans[(size_t)s * alpha + input[i]];
    if (s == dead_state)
      return (uint32_t)dead_state << 1;
  }
  return ((accept_mask >> s) & 1u) | ((uint32_t)s << 1);
}

uint32_t dfa_run_switch(uint8_t start, const uint8_t *input, size_t len,
                        uint32_t accept_mask) {
  uint8_t s = start;
  for (size_t i = 0; i < len; ++i)
    s = dfa_step_switch(s, input[i]);
  return ((accept_mask >> s) & 1u) | ((uint32_t)s << 1);
}

uint32_t dfa_run_equiv_class(uint8_t start, const uint8_t *raw_input,
                             size_t len, const uint8_t *eq_map,
                             const uint8_t *trans, size_t alpha,
                             uint32_t accept_mask) {
  uint8_t s = start;
  for (size_t i = 0; i < len; ++i) {
    uint8_t cls = eq_map[raw_input[i]];
    s = trans[(size_t)s * alpha + cls];
  }
  return ((accept_mask >> s) & 1u) | ((uint32_t)s << 1);
}

size_t dfa_run_longest_match(uint8_t start, const uint8_t *input, size_t len,
                             const uint8_t *trans, size_t alpha,
                             uint32_t accept_mask) {
  uint8_t s = start;
  size_t best = 0;
  for (size_t i = 0; i < len; ++i) {
    s = trans[(size_t)s * alpha + input[i]];
    if ((accept_mask >> s) & 1u)
      best = i + 1u;
  }
  return best;
}

uint32_t dfa_run_parallel_pair(uint8_t s0, uint8_t s1, const uint8_t *input,
                               size_t len, const uint8_t *trans, size_t alpha) {
  for (size_t i = 0; i < len; ++i) {
    uint8_t sym = input[i];
    s0 = trans[(size_t)s0 * alpha + sym];
    s1 = trans[(size_t)s1 * alpha + sym];
  }
  return ((uint32_t)s0 << 4) | (uint32_t)s1;
}

uint32_t dfa_count_accept_prefixes(uint8_t start, const uint8_t *input,
                                   size_t len, const uint8_t *trans,
                                   size_t alpha, const uint8_t *accept_arr) {
  uint8_t s = start;
  uint32_t hits = 0;
  for (size_t i = 0; i < len; ++i) {
    s = trans[(size_t)s * alpha + input[i]];
    hits += accept_arr[s];
  }
  return hits;
}

size_t dfa_mark_distinguishable(const uint8_t *trans, size_t n_states,
                                size_t alpha, uint32_t accept_mask,
                                uint8_t *dist) {
  for (size_t i = 0; i < n_states; ++i) {
    uint32_t ai = (accept_mask >> i) & 1u;
    for (size_t j = 0; j < n_states; ++j)
      dist[i * n_states + j] = (uint8_t)(ai != ((accept_mask >> j) & 1u));
  }
  uint8_t changed = 1;
  while (changed) {
    changed = 0;
    for (size_t i = 0; i < n_states; ++i) {
      for (size_t j = i + 1u; j < n_states; ++j) {
        if (dist[i * n_states + j])
          continue;
        for (size_t c = 0; c < alpha; ++c) {
          size_t ni = trans[i * alpha + c];
          size_t nj = trans[j * alpha + c];
          if (dist[ni * n_states + nj]) {
            dist[i * n_states + j] = 1;
            dist[j * n_states + i] = 1;
            changed = 1;
            break;
          }
        }
      }
    }
  }
  size_t pairs = 0;
  for (size_t i = 0; i < n_states; ++i)
    for (size_t j = i + 1u; j < n_states; ++j)
      pairs += dist[i * n_states + j];
  return pairs;
}

int main(int argc, char **argv) {
  uint8_t trans[8 * 4];
  uint32_t rows[8] = {0};
  uint16_t row_off[9] = {0};
  struct dfa_edge edges[32];
  size_t epos = 0;
  for (uint8_t s = 0; s < 8u; ++s) {
    row_off[s] = (uint16_t)epos;
    for (uint8_t c = 0; c < 4u; ++c) {
      uint8_t nx = dfa_step_switch(s, c);
      trans[(size_t)s * 4u + c] = nx;
      rows[s] |= (uint32_t)nx << ((uint32_t)c * 4u);
      edges[epos++] = (struct dfa_edge){c, nx};
    }
  }
  row_off[8] = (uint16_t)epos;
  uint8_t eq_map[256];
  for (size_t i = 0; i < 256u; ++i)
    eq_map[i] = (uint8_t)(i & 3u);
  uint8_t accept_arr[8] = {0, 0, 0, 1, 0, 0, 1, 0};
  uint32_t accept_mask = (1u << 3) | (1u << 6);
  uint8_t input[48];
  uint8_t raw[48];
  for (size_t i = 0; i < 48u; ++i) {
    raw[i] = (uint8_t)(((unsigned)i * 7u + (unsigned)argc * 3u) & 255u);
    input[i] = (uint8_t)(raw[i] & 3u);
  }
  uint8_t start = (uint8_t)((unsigned)argc & 3u);
  uint8_t dist[64];
  uint32_t acc = (uint32_t)dfa_step_table(start, input[0], trans, 4u) +
                 (uint32_t)dfa_step_packed(start, input[1], rows) +
                 (uint32_t)dfa_step_sparse(start, input[2], row_off, edges, 7u) +
                 dfa_run_table(start, input, 48u, trans, 4u, accept_mask) +
                 dfa_run_pointer(start, input, 48u, trans, 4u, accept_mask) +
                 dfa_run_unrolled2(start, input, 48u, trans, 4u, accept_mask) +
                 dfa_run_dead_exit(start, input, 48u, trans, 4u, 7u, accept_mask) +
                 dfa_run_switch(start, input, 48u, accept_mask) +
                 dfa_run_equiv_class(start, raw, 48u, eq_map, trans, 4u, accept_mask) +
                 (uint32_t)dfa_run_longest_match(start, input, 48u, trans, 4u, accept_mask) +
                 dfa_run_parallel_pair(start, (uint8_t)(start ^ 1u), input, 48u, trans, 4u) +
                 dfa_count_accept_prefixes(start, input, 48u, trans, 4u, accept_arr) +
                 (uint32_t)dfa_mark_distinguishable(trans, 8u, 4u, accept_mask, dist);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
