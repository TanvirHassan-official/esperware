#include <stddef.h>
#include <stdint.h>

struct nfa_edge {
  uint8_t src;
  uint8_t sym;
  uint8_t dst;
};

struct nfa_frame {
  uint8_t pos;
  uint8_t state;
};

// Contrast: epsilon closure (BFS/DFS/fixpoint/recursive), step (bitmask/scan/edge/CSR/list), run (full/early-exit/backtrack/longest).
uint32_t eps_closure_bfs_queue(uint32_t start_mask, const uint32_t *eps,
                               size_t n_states) {
  uint32_t visited = start_mask;
  uint8_t queue[32];
  size_t head = 0;
  size_t tail = 0;
  for (uint8_t s = 0; s < (uint8_t)n_states; ++s) {
    if (((start_mask >> s) & 1u) != 0u)
      queue[tail++] = s;
  }
  while (head < tail) {
    uint8_t u = queue[head++];
    uint32_t next = eps[u] & ~visited;
    for (uint8_t v = 0; v < (uint8_t)n_states; ++v) {
      uint32_t bit = 1u << v;
      if ((next & bit) != 0u) {
        visited |= bit;
        queue[tail++] = v;
      }
    }
  }
  return visited;
}

uint32_t eps_closure_dfs_stack(uint32_t start_mask, const uint32_t *eps,
                               size_t n_states) {
  uint32_t visited = start_mask;
  uint8_t stack[32];
  size_t top = 0;
  for (uint8_t s = 0; s < (uint8_t)n_states; ++s) {
    if (((start_mask >> s) & 1u) != 0u)
      stack[top++] = s;
  }
  while (top > 0) {
    uint8_t u = stack[--top];
    uint32_t next = eps[u] & ~visited;
    for (uint8_t v = 0; v < (uint8_t)n_states; ++v) {
      uint32_t bit = 1u << v;
      if ((next & bit) != 0u) {
        visited |= bit;
        stack[top++] = v;
      }
    }
  }
  return visited;
}

uint32_t eps_closure_fixpoint(uint32_t start_mask, const uint32_t *eps,
                              size_t n_states) {
  uint32_t cur = start_mask;
  for (;;) {
    uint32_t next = cur;
    for (size_t s = 0; s < n_states; ++s) {
      if (((cur >> s) & 1u) != 0u)
        next |= eps[s];
    }
    if (next == cur)
      return cur;
    cur = next;
  }
}

static uint32_t eps_dfs_visit(uint8_t u, uint32_t visited, const uint32_t *eps,
                              size_t n_states) {
  uint32_t next = eps[u] & ~visited;
  for (uint8_t v = 0; v < (uint8_t)n_states; ++v) {
    uint32_t bit = 1u << v;
    if ((next & bit) != 0u) {
      visited |= bit;
      visited = eps_dfs_visit(v, visited, eps, n_states);
    }
  }
  return visited;
}

uint32_t eps_closure_recursive(uint32_t start_mask, const uint32_t *eps,
                               size_t n_states) {
  uint32_t visited = start_mask;
  for (uint8_t s = 0; s < (uint8_t)n_states; ++s) {
    if (((start_mask >> s) & 1u) != 0u)
      visited = eps_dfs_visit(s, visited, eps, n_states);
  }
  return visited;
}

uint32_t nfa_step_bitmask_shift(uint32_t active, uint8_t sym,
                                const uint32_t *trans, size_t alpha) {
  uint32_t next = 0;
  size_t s = 0;
  while (active != 0u) {
    if ((active & 1u) != 0u)
      next |= trans[s * alpha + sym];
    active >>= 1u;
    ++s;
  }
  return next;
}

uint32_t nfa_step_bitmask_scan(uint32_t active, uint8_t sym,
                               const uint32_t *trans, size_t n_states,
                               size_t alpha) {
  uint32_t next = 0;
  for (size_t s = 0; s < n_states; ++s) {
    if (((active >> s) & 1u) != 0u)
      next |= trans[s * alpha + sym];
  }
  return next;
}

uint32_t nfa_step_edge_list(uint32_t active, uint8_t sym,
                            const struct nfa_edge *edges, size_t n_edges) {
  uint32_t next = 0;
  for (size_t i = 0; i < n_edges; ++i) {
    if (edges[i].sym == sym && ((active >> edges[i].src) & 1u) != 0u)
      next |= 1u << edges[i].dst;
  }
  return next;
}

uint32_t nfa_step_csr(uint32_t active, uint8_t sym, const uint16_t *row_off,
                      const uint8_t *edge_sym, const uint8_t *edge_dst,
                      size_t n_states) {
  uint32_t next = 0;
  for (size_t s = 0; s < n_states; ++s) {
    if (((active >> s) & 1u) == 0u)
      continue;
    for (uint16_t i = row_off[s]; i < row_off[s + 1u]; ++i) {
      if (edge_sym[i] == sym)
        next |= 1u << edge_dst[i];
    }
  }
  return next;
}

size_t nfa_step_list_dedup(const uint8_t *cur_list, size_t cur_len,
                           uint8_t sym, const uint32_t *trans,
                           const uint32_t *eps, size_t n_states, size_t alpha,
                           uint8_t *out_list) {
  uint8_t seen[32];
  for (size_t i = 0; i < n_states; ++i)
    seen[i] = 0;
  size_t out_len = 0;
  for (size_t i = 0; i < cur_len; ++i) {
    uint32_t reach = trans[(size_t)cur_list[i] * alpha + sym];
    reach = eps_closure_fixpoint(reach, eps, n_states);
    for (uint8_t v = 0; v < (uint8_t)n_states; ++v) {
      if (((reach >> v) & 1u) != 0u && seen[v] == 0u) {
        seen[v] = 1u;
        out_list[out_len++] = v;
      }
    }
  }
  return out_len;
}

uint32_t nfa_run_thompson_bitmask(uint8_t start, const uint8_t *input,
                                  size_t len, const uint32_t *trans,
                                  const uint32_t *eps, size_t n_states,
                                  size_t alpha, uint32_t accept_mask) {
  uint32_t active = eps_closure_fixpoint(1u << start, eps, n_states);
  for (size_t i = 0; i < len; ++i) {
    uint32_t moved = nfa_step_bitmask_shift(active, input[i], trans, alpha);
    active = eps_closure_fixpoint(moved, eps, n_states);
  }
  uint32_t ok = (active & accept_mask) != 0u ? 1u : 0u;
  return ok | (active << 1u);
}

uint32_t nfa_run_early_exit(uint8_t start, const uint8_t *input, size_t len,
                            const uint32_t *trans, const uint32_t *eps,
                            size_t n_states, size_t alpha,
                            uint32_t accept_mask) {
  uint32_t active = eps_closure_bfs_queue(1u << start, eps, n_states);
  for (size_t i = 0; i < len; ++i) {
    uint32_t moved =
        nfa_step_bitmask_scan(active, input[i], trans, n_states, alpha);
    active = eps_closure_bfs_queue(moved, eps, n_states);
    if (active == 0u)
      return 0u;
  }
  uint32_t ok = (active & accept_mask) != 0u ? 1u : 0u;
  return ok | (active << 1u);
}

uint32_t nfa_run_backtrack_stack(uint8_t start, const uint8_t *input,
                                 size_t len, const uint32_t *trans,
                                 const uint32_t *eps, size_t n_states,
                                 size_t alpha, uint32_t accept_mask) {
  uint32_t visited[65];
  for (size_t i = 0; i <= len; ++i)
    visited[i] = 0;
  struct nfa_frame stack[512];
  size_t top = 0;
  stack[top].pos = 0;
  stack[top].state = start;
  ++top;
  visited[0] |= 1u << start;
  while (top > 0) {
    struct nfa_frame f = stack[--top];
    if (f.pos == (uint8_t)len && ((accept_mask >> f.state) & 1u) != 0u)
      return 1u | ((uint32_t)f.state << 1u);
    uint32_t next_eps = eps[f.state];
    uint8_t npos = f.pos;
    if (f.pos < (uint8_t)len) {
      uint32_t moved = trans[(size_t)f.state * alpha + input[f.pos]];
      for (uint8_t v = 0; v < (uint8_t)n_states; ++v) {
        uint32_t bit = 1u << v;
        if ((moved & bit) != 0u && (visited[f.pos + 1u] & bit) == 0u &&
            top < 512u) {
          visited[f.pos + 1u] |= bit;
          stack[top].pos = (uint8_t)(f.pos + 1u);
          stack[top].state = v;
          ++top;
        }
      }
    }
    for (uint8_t v = 0; v < (uint8_t)n_states; ++v) {
      uint32_t bit = 1u << v;
      if ((next_eps & bit) != 0u && (visited[npos] & bit) == 0u && top < 512u) {
        visited[npos] |= bit;
        stack[top].pos = npos;
        stack[top].state = v;
        ++top;
      }
    }
  }
  return 0u;
}

size_t nfa_run_longest_match(uint8_t start, const uint8_t *input, size_t len,
                             const uint32_t *trans, const uint32_t *eps,
                             size_t n_states, size_t alpha,
                             uint32_t accept_mask) {
  uint32_t active = eps_closure_dfs_stack(1u << start, eps, n_states);
  size_t best = (active & accept_mask) != 0u ? 1u : 0u;
  for (size_t i = 0; i < len; ++i) {
    uint32_t moved = nfa_step_bitmask_shift(active, input[i], trans, alpha);
    active = eps_closure_dfs_stack(moved, eps, n_states);
    if (active == 0u)
      break;
    if ((active & accept_mask) != 0u)
      best = i + 2u;
  }
  return best;
}

int main(int argc, char **argv) {
  const size_t n_states = 8;
  const size_t alpha = 3;
  uint32_t trans[8 * 3];
  uint32_t eps[8];
  struct nfa_edge edges[64];
  size_t n_edges = 0;
  uint16_t row_off[9];
  uint8_t edge_sym[64];
  uint8_t edge_dst[64];
  uint32_t seed = (uint32_t)(argc > 0 ? argc : 1) + (uint8_t)argv[0][0];

  row_off[0] = 0;
  for (size_t s = 0; s < n_states; ++s) {
    eps[s] = (s + 1u < n_states && ((seed + s) % 3u == 0u))
                 ? (1u << (s + 1u))
                 : 0u;
    for (size_t a = 0; a < alpha; ++a) {
      uint32_t t1 = (uint32_t)((s + a + (seed & 3u)) % n_states);
      uint32_t t2 = (uint32_t)((s * 3u + a + 1u) % n_states);
      uint32_t mask = (1u << t1) | (((s + a + seed) & 1u) != 0u ? (1u << t2) : 0u);
      trans[s * alpha + a] = mask;
      for (uint8_t d = 0; d < (uint8_t)n_states; ++d) {
        if (((mask >> d) & 1u) != 0u && n_edges < 64u) {
          edges[n_edges].src = (uint8_t)s;
          edges[n_edges].sym = (uint8_t)a;
          edges[n_edges].dst = d;
          edge_sym[n_edges] = (uint8_t)a;
          edge_dst[n_edges] = d;
          ++n_edges;
        }
      }
    }
    row_off[s + 1u] = (uint16_t)n_edges;
  }

  uint8_t input[16];
  for (size_t i = 0; i < 16; ++i)
    input[i] = (uint8_t)((seed + i * 5u + (i >> 1)) % alpha);

  uint32_t start_mask = 1u << (seed & 3u);
  uint32_t accept_mask = (1u << 6) | (1u << 7);
  uint8_t cur_list[32] = {0, 2};
  uint8_t out_list[32];
  size_t out_len = nfa_step_list_dedup(cur_list, 2, input[0], trans, eps,
                                       n_states, alpha, out_list);

  uint32_t acc = 0;
  acc ^= eps_closure_bfs_queue(start_mask, eps, n_states);
  acc += eps_closure_dfs_stack(start_mask, eps, n_states);
  acc ^= eps_closure_fixpoint(start_mask, eps, n_states);
  acc += eps_closure_recursive(start_mask, eps, n_states);
  acc ^= nfa_step_bitmask_shift(start_mask, input[0], trans, alpha);
  acc += nfa_step_bitmask_scan(start_mask, input[1], trans, n_states, alpha);
  acc ^= nfa_step_edge_list(start_mask, input[2], edges, n_edges);
  acc += nfa_step_csr(start_mask, input[3], row_off, edge_sym, edge_dst,
                      n_states);
  acc ^= (uint32_t)out_len;
  for (size_t i = 0; i < out_len; ++i)
    acc += out_list[i];
  acc += nfa_run_thompson_bitmask((uint8_t)(seed & 3u), input, 16, trans, eps,
                                  n_states, alpha, accept_mask);
  acc ^= nfa_run_early_exit((uint8_t)(seed & 3u), input, 16, trans, eps,
                            n_states, alpha, accept_mask);
  acc += nfa_run_backtrack_stack((uint8_t)(seed & 3u), input, 12, trans, eps,
                                 n_states, alpha, accept_mask);
  acc ^= (uint32_t)nfa_run_longest_match((uint8_t)(seed & 3u), input, 16, trans,
                                         eps, n_states, alpha, accept_mask);
  return (int)((acc + (uint32_t)(argv[0][0] == 0)) & 0x7fu);
}
