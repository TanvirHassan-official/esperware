#include <stddef.h>
#include <stdint.h>

struct dfa_pair {
  uint8_t a;
  uint8_t b;
};

// Contrast: reachability/trim, Moore (hash/sorted), table-fill (fixpoint/worklist), Hopcroft, Brzozowski reverse, DSU.
uint32_t dfa_reachable_bfs(uint8_t start, const uint8_t *trans,
                           size_t n_states, size_t alpha) {
  uint32_t seen = 1u << start;
  uint8_t queue[32];
  size_t head = 0;
  size_t tail = 0;
  queue[tail++] = start;
  while (head < tail) {
    uint8_t u = queue[head++];
    for (size_t a = 0; a < alpha; ++a) {
      uint8_t v = trans[(size_t)u * alpha + a];
      if (v < n_states && ((seen >> v) & 1u) == 0u) {
        seen |= 1u << v;
        queue[tail++] = v;
      }
    }
  }
  return seen;
}

uint32_t dfa_productive_fixpoint(const uint8_t *trans, size_t n_states,
                                 size_t alpha, uint32_t accept_mask) {
  uint32_t prod = accept_mask;
  for (;;) {
    uint32_t next = prod;
    for (size_t s = 0; s < n_states; ++s) {
      for (size_t a = 0; a < alpha; ++a) {
        uint8_t v = trans[s * alpha + a];
        if (v < n_states && ((prod >> v) & 1u) != 0u)
          next |= 1u << s;
      }
    }
    if (next == prod)
      return prod;
    prod = next;
  }
}

uint32_t dfa_trim_mask(uint8_t start, const uint8_t *trans, size_t n_states,
                       size_t alpha, uint32_t accept_mask) {
  uint32_t reach = dfa_reachable_bfs(start, trans, n_states, alpha);
  uint32_t prod = dfa_productive_fixpoint(trans, n_states, alpha, accept_mask);
  return reach & prod;
}

uint32_t dfa_state_sig(size_t s, const uint8_t *part, const uint8_t *trans,
                       size_t alpha) {
  uint32_t sig = (uint32_t)part[s];
  for (size_t a = 0; a < alpha; ++a)
    sig = (sig << 6u) | (uint32_t)(part[trans[s * alpha + a]] & 0x3fu);
  return sig;
}

size_t dfa_min_moore_partition(const uint8_t *trans, size_t n_states,
                               size_t alpha, uint32_t accept_mask,
                               uint8_t *out_part) {
  uint8_t next[32];
  size_t n_parts = 0;
  for (size_t s = 0; s < n_states; ++s)
    out_part[s] = (uint8_t)((accept_mask >> s) & 1u);
  for (;;) {
    uint32_t sigs[32];
    size_t k = 0;
    for (size_t s = 0; s < n_states; ++s) {
      uint32_t sig = dfa_state_sig(s, out_part, trans, alpha);
      size_t id = 0;
      while (id < k && sigs[id] != sig)
        ++id;
      if (id == k)
        sigs[k++] = sig;
      next[s] = (uint8_t)id;
    }
    for (size_t s = 0; s < n_states; ++s)
      out_part[s] = next[s];
    if (k == n_parts)
      return k;
    n_parts = k;
  }
}

size_t dfa_min_moore_sorted(const uint8_t *trans, size_t n_states, size_t alpha,
                            uint32_t accept_mask, uint8_t *out_part) {
  uint8_t order[32];
  uint32_t sigs[32];
  uint8_t next[32];
  for (size_t s = 0; s < n_states; ++s) {
    out_part[s] = (uint8_t)((accept_mask >> s) & 1u);
    order[s] = (uint8_t)s;
  }
  size_t prev_k = 0;
  for (;;) {
    for (size_t s = 0; s < n_states; ++s)
      sigs[s] = dfa_state_sig(s, out_part, trans, alpha);
    for (size_t i = 1; i < n_states; ++i) {
      uint8_t key = order[i];
      size_t j = i;
      while (j > 0 && sigs[order[j - 1u]] > sigs[key]) {
        order[j] = order[j - 1u];
        --j;
      }
      order[j] = key;
    }
    size_t k = 0;
    for (size_t i = 0; i < n_states; ++i) {
      if (i > 0 && sigs[order[i]] != sigs[order[i - 1u]])
        ++k;
      next[order[i]] = (uint8_t)k;
    }
    ++k;
    for (size_t s = 0; s < n_states; ++s)
      out_part[s] = next[s];
    if (k == prev_k)
      return k;
    prev_k = k;
  }
}

size_t dfa_min_table_fill_naive(const uint8_t *trans, size_t n_states,
                                size_t alpha, uint32_t accept_mask,
                                uint8_t *dist) {
  for (size_t i = 0; i < n_states; ++i) {
    for (size_t j = i + 1u; j < n_states; ++j) {
      uint8_t ai = (uint8_t)((accept_mask >> i) & 1u);
      uint8_t aj = (uint8_t)((accept_mask >> j) & 1u);
      dist[i * n_states + j] = (uint8_t)(ai != aj ? 1u : 0u);
    }
  }
  size_t marked = 0;
  for (;;) {
    uint8_t changed = 0;
    for (size_t i = 0; i < n_states; ++i) {
      for (size_t j = i + 1u; j < n_states; ++j) {
        if (dist[i * n_states + j] != 0u)
          continue;
        for (size_t a = 0; a < alpha; ++a) {
          size_t ni = trans[i * alpha + a];
          size_t nj = trans[j * alpha + a];
          if (ni == nj)
            continue;
          size_t lo = ni < nj ? ni : nj;
          size_t hi = ni < nj ? nj : ni;
          if (dist[lo * n_states + hi] != 0u) {
            dist[i * n_states + j] = 1u;
            changed = 1u;
            ++marked;
            break;
          }
        }
      }
    }
    if (changed == 0u)
      return marked;
  }
}

size_t dfa_min_table_fill_worklist(const uint8_t *trans, size_t n_states,
                                   size_t alpha, uint32_t accept_mask,
                                   uint8_t *dist) {
  struct dfa_pair queue[256];
  size_t head = 0;
  size_t tail = 0;
  for (size_t i = 0; i < n_states; ++i) {
    for (size_t j = i + 1u; j < n_states; ++j) {
      uint8_t diff =
          (uint8_t)(((accept_mask >> i) & 1u) != ((accept_mask >> j) & 1u));
      dist[i * n_states + j] = diff;
      if (diff != 0u && tail < 256u) {
        queue[tail].a = (uint8_t)i;
        queue[tail].b = (uint8_t)j;
        ++tail;
      }
    }
  }
  while (head < tail) {
    struct dfa_pair p = queue[head++];
    for (size_t a = 0; a < alpha; ++a) {
      for (size_t u = 0; u < n_states; ++u) {
        uint8_t nu = trans[u * alpha + a];
        if (nu != p.a && nu != p.b)
          continue;
        uint8_t target = nu == p.a ? p.b : p.a;
        for (size_t v = u + 1u; v < n_states; ++v) {
          if (trans[v * alpha + a] == target && dist[u * n_states + v] == 0u) {
            dist[u * n_states + v] = 1u;
            if (tail < 256u) {
              queue[tail].a = (uint8_t)u;
              queue[tail].b = (uint8_t)v;
              ++tail;
            }
          }
        }
      }
    }
  }
  return tail;
}

size_t dfa_min_hopcroft_split(const uint8_t *trans, size_t n_states,
                              size_t alpha, uint32_t accept_mask) {
  uint32_t all = (1u << n_states) - 1u;
  uint32_t blocks[32];
  size_t n_blocks = 0;
  uint32_t work[32];
  size_t wlen = 0;
  if (accept_mask != 0u)
    blocks[n_blocks++] = accept_mask;
  if ((all & ~accept_mask) != 0u)
    blocks[n_blocks++] = all & ~accept_mask;
  for (size_t i = 0; i < n_blocks; ++i)
    work[wlen++] = blocks[i];
  while (wlen > 0) {
    uint32_t splitter = work[--wlen];
    for (size_t a = 0; a < alpha; ++a) {
      uint32_t pre = 0;
      for (size_t s = 0; s < n_states; ++s) {
        if (((splitter >> trans[s * alpha + a]) & 1u) != 0u)
          pre |= 1u << s;
      }
      for (size_t b = 0; b < n_blocks; ++b) {
        uint32_t inter = blocks[b] & pre;
        uint32_t diff = blocks[b] & ~pre;
        if (inter != 0u && diff != 0u && n_blocks < 32u) {
          blocks[b] = inter;
          blocks[n_blocks++] = diff;
          if (wlen < 32u)
            work[wlen++] = diff;
        }
      }
    }
  }
  return n_blocks;
}

uint32_t dfa_brzozowski_reverse_step(const uint8_t *trans, size_t n_states,
                                     size_t alpha, uint32_t accept_mask,
                                     uint32_t *rev_trans) {
  for (size_t i = 0; i < n_states * alpha; ++i)
    rev_trans[i] = 0;
  for (size_t s = 0; s < n_states; ++s) {
    for (size_t a = 0; a < alpha; ++a) {
      uint8_t d = trans[s * alpha + a];
      if (d < n_states)
        rev_trans[(size_t)d * alpha + a] |= 1u << s;
    }
  }
  uint32_t edges = 0;
  for (size_t i = 0; i < n_states * alpha; ++i)
    edges ^= rev_trans[i];
  return edges ^ accept_mask;
}

static uint8_t uf_find(uint8_t *parent, uint8_t x) {
  while (parent[x] != x) {
    parent[x] = parent[parent[x]];
    x = parent[x];
  }
  return x;
}

size_t dfa_min_union_find_equiv(const uint8_t *dist, size_t n_states,
                                uint8_t *class_id) {
  uint8_t parent[32];
  for (uint8_t i = 0; i < (uint8_t)n_states; ++i)
    parent[i] = i;
  for (size_t i = 0; i < n_states; ++i) {
    for (size_t j = i + 1u; j < n_states; ++j) {
      if (dist[i * n_states + j] == 0u) {
        uint8_t ri = uf_find(parent, (uint8_t)i);
        uint8_t rj = uf_find(parent, (uint8_t)j);
        if (ri != rj)
          parent[rj] = ri;
      }
    }
  }
  size_t count = 0;
  for (size_t i = 0; i < n_states; ++i) {
    uint8_t r = uf_find(parent, (uint8_t)i);
    if (r == (uint8_t)i)
      ++count;
    class_id[i] = r;
  }
  return count;
}

uint32_t dfa_min_rebuild_checksum(const uint8_t *trans, size_t n_states,
                                  size_t alpha, uint32_t accept_mask,
                                  const uint8_t *class_id) {
  uint32_t min_accept = 0;
  uint32_t hash = 0;
  for (size_t s = 0; s < n_states; ++s) {
    uint8_t c = class_id[s];
    if (((accept_mask >> s) & 1u) != 0u)
      min_accept |= 1u << (c & 31u);
    for (size_t a = 0; a < alpha; ++a) {
      uint8_t nc = class_id[trans[s * alpha + a]];
      hash = hash * 33u + (uint32_t)(c * 4u + nc);
    }
  }
  return hash ^ (min_accept << 3u);
}

int main(int argc, char **argv) {
  const size_t n_states = 8;
  const size_t alpha = 2;
  uint8_t trans[8 * 2];
  uint32_t seed = (uint32_t)(argc > 0 ? argc : 1) + (uint8_t)argv[0][0];

  for (size_t s = 0; s < n_states; ++s) {
    trans[s * alpha + 0u] = (uint8_t)((s + 1u + (seed & 1u)) % n_states);
    trans[s * alpha + 1u] = (uint8_t)((s ^ 1u) % n_states);
  }
  // Intentionally mirror two state pairs to produce real equivalence classes.
  trans[4u * alpha + 0u] = trans[0u * alpha + 0u];
  trans[4u * alpha + 1u] = trans[0u * alpha + 1u];
  trans[5u * alpha + 0u] = trans[1u * alpha + 0u];
  trans[5u * alpha + 1u] = trans[1u * alpha + 1u];

  uint32_t accept_mask = (1u << 2) | (1u << 6) | (1u << (seed & 1u ? 3u : 7u));
  uint8_t part_a[32];
  uint8_t part_b[32];
  uint8_t dist_a[64];
  uint8_t dist_b[64];
  uint32_t rev_trans[16];
  uint8_t uf_class[32];

  uint32_t acc = 0;
  acc ^= dfa_reachable_bfs(0, trans, n_states, alpha);
  acc += dfa_productive_fixpoint(trans, n_states, alpha, accept_mask);
  acc ^= dfa_trim_mask(0, trans, n_states, alpha, accept_mask);
  acc += (uint32_t)dfa_min_moore_partition(trans, n_states, alpha, accept_mask,
                                           part_a);
  acc ^= (uint32_t)dfa_min_moore_sorted(trans, n_states, alpha, accept_mask,
                                        part_b);
  acc += (uint32_t)dfa_min_table_fill_naive(trans, n_states, alpha, accept_mask,
                                            dist_a);
  acc ^= (uint32_t)dfa_min_table_fill_worklist(trans, n_states, alpha,
                                               accept_mask, dist_b);
  acc += (uint32_t)dfa_min_hopcroft_split(trans, n_states, alpha, accept_mask);
  acc ^= dfa_brzozowski_reverse_step(trans, n_states, alpha, accept_mask,
                                     rev_trans);
  acc += (uint32_t)dfa_min_union_find_equiv(dist_a, n_states, uf_class);
  acc ^= dfa_min_rebuild_checksum(trans, n_states, alpha, accept_mask, part_a);
  acc += dfa_min_rebuild_checksum(trans, n_states, alpha, accept_mask, uf_class);
  return (int)((acc + (uint32_t)(argv[0][0] == 0)) & 0x7fu);
}
