#include <stddef.h>
#include <stdint.h>

struct subset_slot {
  uint32_t mask;
  uint8_t id;
  uint8_t used;
};

struct powerset_stats {
  size_t num_states;
  uint32_t accept_mask;
  uint32_t trans_hash;
};

// Contrast: move/closure, dedup (linear/open-hash/quad-hash/binary), construction (BFS/DFS/skip-dead/lazy/partition).
static uint32_t eps_close(uint32_t mask, const uint32_t *eps, size_t n_states) {
  uint32_t cur = mask;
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

uint32_t subset_move_mask(uint32_t mask, uint8_t sym, const uint32_t *trans,
                          size_t n_states, size_t alpha) {
  uint32_t out = 0;
  for (size_t s = 0; s < n_states; ++s) {
    if (((mask >> s) & 1u) != 0u)
      out |= trans[s * alpha + sym];
  }
  return out;
}

uint32_t subset_move_eps(uint32_t mask, uint8_t sym, const uint32_t *trans,
                         const uint32_t *eps, size_t n_states, size_t alpha) {
  uint32_t moved = subset_move_mask(mask, sym, trans, n_states, alpha);
  return eps_close(moved, eps, n_states);
}

uint8_t subset_intern_linear(uint32_t key, uint32_t *table, size_t *count,
                             size_t cap) {
  for (size_t i = 0; i < *count; ++i) {
    if (table[i] == key)
      return (uint8_t)i;
  }
  if (*count >= cap)
    return 0xffu;
  uint8_t id = (uint8_t)(*count);
  table[*count] = key;
  *count += 1u;
  return id;
}

uint8_t subset_intern_hash_linear(uint32_t key, struct subset_slot *slots,
                                  size_t cap_pow2, uint32_t *dense,
                                  size_t *count, size_t max_states) {
  uint32_t h = (key * 2654435761u) & (uint32_t)(cap_pow2 - 1u);
  for (size_t probe = 0; probe < cap_pow2; ++probe) {
    size_t idx = (h + probe) & (cap_pow2 - 1u);
    if (slots[idx].used == 0u) {
      if (*count >= max_states)
        return 0xffu;
      uint8_t id = (uint8_t)(*count);
      slots[idx].mask = key;
      slots[idx].id = id;
      slots[idx].used = 1u;
      dense[*count] = key;
      *count += 1u;
      return id;
    }
    if (slots[idx].mask == key)
      return slots[idx].id;
  }
  return 0xffu;
}

uint8_t subset_intern_hash_quad(uint32_t key, struct subset_slot *slots,
                                size_t cap_pow2, uint32_t *dense,
                                size_t *count, size_t max_states) {
  uint32_t h = (key * 2246822519u) & (uint32_t)(cap_pow2 - 1u);
  for (size_t p = 0; p < cap_pow2; ++p) {
    size_t idx = (h + (p * p + p) / 2u) & (cap_pow2 - 1u);
    if (slots[idx].used == 0u) {
      if (*count >= max_states)
        return 0xffu;
      uint8_t id = (uint8_t)(*count);
      slots[idx].mask = key;
      slots[idx].id = id;
      slots[idx].used = 1u;
      dense[*count] = key;
      *count += 1u;
      return id;
    }
    if (slots[idx].mask == key)
      return slots[idx].id;
  }
  return 0xffu;
}

uint8_t subset_find_binary_sorted(uint32_t key, const uint32_t *sorted,
                                  size_t count) {
  size_t lo = 0;
  size_t hi = count;
  while (lo < hi) {
    size_t mid = lo + (hi - lo) / 2u;
    if (sorted[mid] == key)
      return (uint8_t)mid;
    if (sorted[mid] < key)
      lo = mid + 1u;
    else
      hi = mid;
  }
  return 0xffu;
}

struct powerset_stats powerset_bfs_linear(uint8_t start, const uint32_t *trans,
                                          const uint32_t *eps, size_t n_states,
                                          size_t alpha, uint32_t nfa_accept,
                                          uint8_t *out_trans,
                                          uint32_t *out_subsets,
                                          size_t max_dfa) {
  struct powerset_stats st = {0, 0, 0};
  size_t count = 0;
  uint32_t init = eps_close(1u << start, eps, n_states);
  subset_intern_linear(init, out_subsets, &count, max_dfa);
  for (size_t head = 0; head < count; ++head) {
    if ((out_subsets[head] & nfa_accept) != 0u)
      st.accept_mask |= 1u << (head & 31u);
    for (size_t a = 0; a < alpha; ++a) {
      uint32_t next =
          subset_move_eps(out_subsets[head], (uint8_t)a, trans, eps, n_states,
                          alpha);
      uint8_t id = subset_intern_linear(next, out_subsets, &count, max_dfa);
      out_trans[head * alpha + a] = id;
      st.trans_hash = st.trans_hash * 33u + (uint32_t)id;
    }
  }
  st.num_states = count;
  return st;
}

struct powerset_stats powerset_bfs_hash(uint8_t start, const uint32_t *trans,
                                        const uint32_t *eps, size_t n_states,
                                        size_t alpha, uint32_t nfa_accept,
                                        uint8_t *out_trans,
                                        size_t max_dfa) {
  struct subset_slot slots[64];
  uint32_t dense[32];
  for (size_t i = 0; i < 64u; ++i)
    slots[i].used = 0;
  struct powerset_stats st = {0, 0, 0};
  size_t count = 0;
  uint32_t init = eps_close(1u << start, eps, n_states);
  subset_intern_hash_linear(init, slots, 64u, dense, &count, max_dfa);
  for (size_t head = 0; head < count; ++head) {
    if ((dense[head] & nfa_accept) != 0u)
      st.accept_mask |= 1u << (head & 31u);
    for (size_t a = 0; a < alpha; ++a) {
      uint32_t next =
          subset_move_eps(dense[head], (uint8_t)a, trans, eps, n_states, alpha);
      uint8_t id =
          subset_intern_hash_linear(next, slots, 64u, dense, &count, max_dfa);
      out_trans[head * alpha + a] = id;
      st.trans_hash = st.trans_hash * 31u + (uint32_t)id;
    }
  }
  st.num_states = count;
  return st;
}

struct powerset_stats powerset_dfs_stack(uint8_t start, const uint32_t *trans,
                                         const uint32_t *eps, size_t n_states,
                                         size_t alpha, uint32_t nfa_accept,
                                         uint8_t *out_trans, size_t max_dfa) {
  uint32_t dense[32];
  uint8_t stack[32];
  size_t count = 0;
  size_t top = 0;
  struct powerset_stats st = {0, 0, 0};
  uint32_t init = eps_close(1u << start, eps, n_states);
  stack[top++] = subset_intern_linear(init, dense, &count, max_dfa);
  while (top > 0) {
    uint8_t u = stack[--top];
    if ((dense[u] & nfa_accept) != 0u)
      st.accept_mask |= 1u << (u & 31u);
    for (size_t a = 0; a < alpha; ++a) {
      uint32_t next =
          subset_move_eps(dense[u], (uint8_t)a, trans, eps, n_states, alpha);
      size_t before = count;
      uint8_t v = subset_intern_linear(next, dense, &count, max_dfa);
      out_trans[(size_t)u * alpha + a] = v;
      st.trans_hash = st.trans_hash * 17u + (uint32_t)v;
      if (count > before && v != 0xffu && top < 32u)
        stack[top++] = v;
    }
  }
  st.num_states = count;
  return st;
}

struct powerset_stats powerset_skip_dead(uint8_t start, const uint32_t *trans,
                                         const uint32_t *eps, size_t n_states,
                                         size_t alpha, uint32_t nfa_accept,
                                         uint8_t *out_trans, size_t max_dfa) {
  uint32_t dense[32];
  struct powerset_stats st = {0, 0, 0};
  size_t count = 0;
  uint32_t init = eps_close(1u << start, eps, n_states);
  if (init != 0u)
    subset_intern_linear(init, dense, &count, max_dfa);
  for (size_t head = 0; head < count; ++head) {
    if ((dense[head] & nfa_accept) != 0u)
      st.accept_mask |= 1u << (head & 31u);
    for (size_t a = 0; a < alpha; ++a) {
      uint32_t next =
          subset_move_eps(dense[head], (uint8_t)a, trans, eps, n_states, alpha);
      uint8_t id =
          next == 0u ? 0xffu
                     : subset_intern_linear(next, dense, &count, max_dfa);
      out_trans[head * alpha + a] = id;
      st.trans_hash = st.trans_hash * 29u + (uint32_t)id;
    }
  }
  st.num_states = count;
  return st;
}

uint32_t powerset_memo_lazy(uint8_t start, const uint8_t *input, size_t len,
                            const uint32_t *trans, const uint32_t *eps,
                            size_t n_states, size_t alpha,
                            uint32_t nfa_accept) {
  struct subset_slot slots[64];
  uint32_t dense[32];
  uint8_t cache[32 * 4];
  for (size_t i = 0; i < 64u; ++i)
    slots[i].used = 0;
  for (size_t i = 0; i < 32u * 4u; ++i)
    cache[i] = 0xfeu;
  size_t count = 0;
  uint32_t init = eps_close(1u << start, eps, n_states);
  uint8_t cur =
      subset_intern_hash_quad(init, slots, 64u, dense, &count, 32u);
  for (size_t i = 0; i < len && cur < 32u; ++i) {
    uint8_t a = input[i];
    uint8_t next_id = cache[(size_t)cur * alpha + a];
    if (next_id == 0xfeu) {
      uint32_t moved =
          subset_move_eps(dense[cur], a, trans, eps, n_states, alpha);
      next_id =
          subset_intern_hash_quad(moved, slots, 64u, dense, &count, 32u);
      cache[(size_t)cur * alpha + a] = next_id;
    }
    cur = next_id;
  }
  uint32_t acc = (cur < 32u && (dense[cur] & nfa_accept) != 0u) ? 1u : 0u;
  return acc | ((uint32_t)count << 1u) | ((uint32_t)(cur & 0x1fu) << 7u);
}

uint32_t powerset_count_self_loops(const uint8_t *dfa_trans, size_t num_states,
                                   size_t alpha, uint32_t accept_mask) {
  uint32_t loops = 0;
  uint32_t acc_count = 0;
  for (size_t s = 0; s < num_states; ++s) {
    if (((accept_mask >> (s & 31u)) & 1u) != 0u)
      ++acc_count;
    for (size_t a = 0; a < alpha; ++a) {
      if (dfa_trans[s * alpha + a] == (uint8_t)s)
        ++loops;
    }
  }
  return loops + (acc_count << 8u);
}

int main(int argc, char **argv) {
  const size_t n_states = 5;
  const size_t alpha = 2;
  uint32_t trans[5 * 2];
  uint32_t eps[5];
  uint32_t seed = (uint32_t)(argc > 0 ? argc : 1) + (uint8_t)argv[0][0];

  for (size_t s = 0; s < n_states; ++s) {
    eps[s] = (s + 1u < n_states && ((seed + s) & 1u) != 0u)
                 ? (1u << (s + 1u))
                 : 0u;
    for (size_t a = 0; a < alpha; ++a) {
      uint32_t d1 = (uint32_t)((s + a + 1u) % n_states);
      uint32_t d2 = (uint32_t)((s * 2u + a + (seed & 3u)) % n_states);
      trans[s * alpha + a] = (1u << d1) | (s == 0u ? (1u << d2) : 0u);
    }
  }

  uint8_t input[16];
  for (size_t i = 0; i < 16; ++i)
    input[i] = (uint8_t)((seed + i * 3u) & 1u);

  uint32_t nfa_accept = (1u << (n_states - 1u)) | (1u << 2);
  uint8_t dfa1[32 * 2];
  uint8_t dfa2[32 * 2];
  uint8_t dfa3[32 * 2];
  uint8_t dfa4[32 * 2];
  uint32_t subsets[32];

  struct powerset_stats s1 =
      powerset_bfs_linear((uint8_t)(seed & 1u), trans, eps, n_states, alpha,
                          nfa_accept, dfa1, subsets, 32u);
  struct powerset_stats s2 =
      powerset_bfs_hash((uint8_t)(seed & 1u), trans, eps, n_states, alpha,
                        nfa_accept, dfa2, 32u);
  struct powerset_stats s3 =
      powerset_dfs_stack((uint8_t)(seed & 1u), trans, eps, n_states, alpha,
                         nfa_accept, dfa3, 32u);
  struct powerset_stats s4 =
      powerset_skip_dead((uint8_t)(seed & 1u), trans, eps, n_states, alpha,
                         nfa_accept, dfa4, 32u);

  uint32_t sorted[8] = {1u, 3u, 6u, 9u, 12u, 15u, 22u, 30u};
  uint32_t probe = (seed % 32u);
  uint32_t acc = 0;
  acc ^= subset_move_mask(1u | 4u, input[0], trans, n_states, alpha);
  acc += subset_move_eps(1u | 2u, input[1], trans, eps, n_states, alpha);
  acc ^= subset_find_binary_sorted(probe, sorted, 8u);
  acc += (uint32_t)(s1.num_states + s2.num_states + s3.num_states +
                    s4.num_states);
  acc ^= s1.accept_mask ^ s2.accept_mask ^ s3.accept_mask ^ s4.accept_mask;
  acc += s1.trans_hash + s2.trans_hash + s3.trans_hash + s4.trans_hash;
  acc ^= powerset_memo_lazy((uint8_t)(seed & 1u), input, 16u, trans, eps,
                            n_states, alpha, nfa_accept);
  acc += powerset_count_self_loops(dfa1, s1.num_states, alpha, s1.accept_mask);
  return (int)((acc + (uint32_t)(argv[0][0] == 0)) & 0x7fu);
}
