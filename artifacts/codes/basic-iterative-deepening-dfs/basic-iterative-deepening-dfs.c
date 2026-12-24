#include <stddef.h>
#include <stdint.h>

#define IDDFS_MAX_NODES 64u
#define IDDFS_NONE UINT32_MAX

struct iddfs_csr {
  const uint32_t *offsets;
  const uint32_t *edges;
  uint32_t count;
};

struct iddfs_frame {
  uint32_t node;
  uint32_t next_edge;
  uint32_t depth;
};

/* Contrasts recursive vs iterative depth-limited DFS, cycle avoidance, graph layouts, and cutoff handling. */

static uint32_t iddfs_dls_rec(const struct iddfs_csr *g, uint32_t u, uint32_t dst, uint32_t rem) {
  if (u == dst) {
    return 1u;
  }
  if (rem == 0u) {
    return 0u;
  }
  for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
    if (iddfs_dls_rec(g, g->edges[e], dst, rem - 1u) != 0u) {
      return 1u;
    }
  }
  return 0u;
}

static uint32_t iddfs_csr_recursive(const struct iddfs_csr *g, uint32_t src, uint32_t dst, uint32_t max_d) {
  for (uint32_t lim = 0u; lim <= max_d; ++lim) {
    if (iddfs_dls_rec(g, src, dst, lim) != 0u) {
      return lim;
    }
  }
  return IDDFS_NONE;
}

static uint32_t iddfs_dls_mask(const struct iddfs_csr *g, uint32_t u, uint32_t dst, uint32_t rem, uint64_t path_mask) {
  if (u == dst) {
    return 1u;
  }
  if (rem == 0u) {
    return 0u;
  }
  for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
    uint32_t v = g->edges[e];
    uint64_t bit = 1ull << v;
    if ((path_mask & bit) == 0ull) {
      if (iddfs_dls_mask(g, v, dst, rem - 1u, path_mask | bit) != 0u) {
        return 1u;
      }
    }
  }
  return 0u;
}

static uint32_t iddfs_csr_recursive_visited(const struct iddfs_csr *g, uint32_t src, uint32_t dst, uint32_t max_d) {
  uint64_t mask = 1ull << src;
  for (uint32_t lim = 0u; lim <= max_d; ++lim) {
    if (iddfs_dls_mask(g, src, dst, lim, mask) != 0u) {
      return lim;
    }
  }
  return IDDFS_NONE;
}

static uint32_t iddfs_csr_stack(const struct iddfs_csr *g, uint32_t src, uint32_t dst, uint32_t max_d) {
  struct iddfs_frame stack[IDDFS_MAX_NODES];
  for (uint32_t lim = 0u; lim <= max_d; ++lim) {
    uint32_t sp = 0u;
    stack[sp].node = src;
    stack[sp].next_edge = g->offsets[src];
    stack[sp++].depth = 0u;
    while (sp > 0u) {
      struct iddfs_frame *f = &stack[sp - 1u];
      if (f->node == dst) {
        return f->depth;
      }
      if (f->depth < lim && f->next_edge < g->offsets[f->node + 1u]) {
        uint32_t v = g->edges[f->next_edge++];
        stack[sp].node = v;
        stack[sp].next_edge = g->offsets[v];
        stack[sp++].depth = f->depth + 1u;
      } else {
        --sp;
      }
    }
  }
  return IDDFS_NONE;
}

static uint32_t iddfs_csr_stack_path_mask(const struct iddfs_csr *g, uint32_t src, uint32_t dst, uint32_t max_d) {
  struct iddfs_frame stack[IDDFS_MAX_NODES];
  for (uint32_t lim = 0u; lim <= max_d; ++lim) {
    uint32_t sp = 0u;
    uint64_t path_mask = 1ull << src;
    stack[sp].node = src;
    stack[sp].next_edge = g->offsets[src];
    stack[sp++].depth = 0u;
    while (sp > 0u) {
      struct iddfs_frame *f = &stack[sp - 1u];
      if (f->node == dst) {
        return f->depth;
      }
      if (f->depth < lim && f->next_edge < g->offsets[f->node + 1u]) {
        uint32_t v = g->edges[f->next_edge++];
        if ((path_mask & (1ull << v)) == 0ull) {
          path_mask |= (1ull << v);
          stack[sp].node = v;
          stack[sp].next_edge = g->offsets[v];
          stack[sp++].depth = f->depth + 1u;
        }
      } else {
        path_mask &= ~(1ull << f->node);
        --sp;
      }
    }
  }
  return IDDFS_NONE;
}

static uint32_t iddfs_matrix_stack(const uint8_t *adj, uint32_t n, uint32_t src, uint32_t dst, uint32_t max_d) {
  struct iddfs_frame stack[IDDFS_MAX_NODES];
  for (uint32_t lim = 0u; lim <= max_d; ++lim) {
    uint32_t sp = 0u;
    uint64_t path_mask = 1ull << src;
    stack[sp].node = src;
    stack[sp].next_edge = 0u;
    stack[sp++].depth = 0u;
    while (sp > 0u) {
      struct iddfs_frame *f = &stack[sp - 1u];
      if (f->node == dst) {
        return f->depth;
      }
      if (f->depth < lim && f->next_edge < n) {
        uint32_t v = f->next_edge++;
        if (adj[(size_t)f->node * (size_t)n + (size_t)v] != 0u && (path_mask & (1ull << v)) == 0ull) {
          path_mask |= (1ull << v);
          stack[sp].node = v;
          stack[sp].next_edge = 0u;
          stack[sp++].depth = f->depth + 1u;
        }
      } else {
        path_mask &= ~(1ull << f->node);
        --sp;
      }
    }
  }
  return IDDFS_NONE;
}

static uint32_t iddfs_dls_count(const struct iddfs_csr *g, uint32_t u, uint32_t dst, uint32_t rem, uint32_t *exp) {
  ++(*exp);
  if (u == dst) {
    return 1u;
  }
  if (rem == 0u) {
    return 0u;
  }
  for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
    if (iddfs_dls_count(g, g->edges[e], dst, rem - 1u, exp) != 0u) {
      return 1u;
    }
  }
  return 0u;
}

static uint32_t iddfs_csr_node_count(const struct iddfs_csr *g, uint32_t src, uint32_t dst, uint32_t max_d) {
  uint32_t expanded = 0u;
  for (uint32_t lim = 0u; lim <= max_d; ++lim) {
    if (iddfs_dls_count(g, src, dst, lim, &expanded) != 0u) {
      break;
    }
  }
  return expanded;
}

static uint32_t iddfs_csr_depth_step2(const struct iddfs_csr *g, uint32_t src, uint32_t dst, uint32_t max_d) {
  for (uint32_t lim = 0u; lim <= max_d; lim += 2u) {
    if (iddfs_dls_mask(g, src, dst, lim, 1ull << src) != 0u) {
      return lim;
    }
  }
  return IDDFS_NONE;
}

static uint32_t iddfs_dls_trace(const struct iddfs_csr *g, uint32_t u, uint32_t dst, uint32_t rem, uint32_t *parent, uint64_t mask) {
  if (u == dst) {
    return 1u;
  }
  if (rem == 0u) {
    return 0u;
  }
  for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
    uint32_t v = g->edges[e];
    if ((mask & (1ull << v)) == 0ull) {
      parent[v] = u;
      if (iddfs_dls_trace(g, v, dst, rem - 1u, parent, mask | (1ull << v)) != 0u) {
        return 1u;
      }
    }
  }
  return 0u;
}

static uint32_t iddfs_csr_parent_trace(const struct iddfs_csr *g, uint32_t src, uint32_t dst, uint32_t max_d) {
  uint32_t parent[IDDFS_MAX_NODES];
  for (uint32_t lim = 0u; lim <= max_d; ++lim) {
    for (uint32_t i = 0u; i < g->count; ++i) {
      parent[i] = IDDFS_NONE;
    }
    parent[src] = src;
    if (iddfs_dls_trace(g, src, dst, lim, parent, 1ull << src) != 0u) {
      uint32_t x = src;
      for (uint32_t cur = dst; cur != src; cur = parent[cur]) {
        x ^= cur + 1u;
      }
      return x;
    }
  }
  return 0u;
}

static uint32_t iddfs_dls_ptr(const struct iddfs_csr *g, uint32_t u, uint32_t dst, uint32_t rem, uint64_t mask) {
  if (u == dst) {
    return 1u;
  }
  if (rem == 0u) {
    return 0u;
  }
  const uint32_t *p = g->edges + g->offsets[u];
  const uint32_t *end = g->edges + g->offsets[u + 1u];
  while (p < end) {
    uint32_t v = *p++;
    if ((mask & (1ull << v)) == 0ull && iddfs_dls_ptr(g, v, dst, rem - 1u, mask | (1ull << v)) != 0u) {
      return 1u;
    }
  }
  return 0u;
}

static uint32_t iddfs_csr_ptr_walk(const struct iddfs_csr *g, uint32_t src, uint32_t dst, uint32_t max_d) {
  for (uint32_t lim = 0u; lim <= max_d; ++lim) {
    if (iddfs_dls_ptr(g, src, dst, lim, 1ull << src) != 0u) {
      return lim;
    }
  }
  return IDDFS_NONE;
}

static uint32_t iddfs_csr_best_limit(const struct iddfs_csr *g, uint32_t src, uint32_t dst, uint32_t max_d) {
  uint32_t best[IDDFS_MAX_NODES];
  struct iddfs_frame stack[IDDFS_MAX_NODES];
  for (uint32_t lim = 0u; lim <= max_d; ++lim) {
    for (uint32_t i = 0u; i < g->count; ++i) {
      best[i] = IDDFS_NONE;
    }
    uint32_t sp = 0u;
    best[src] = 0u;
    stack[sp].node = src;
    stack[sp].next_edge = g->offsets[src];
    stack[sp++].depth = 0u;
    while (sp > 0u) {
      struct iddfs_frame *f = &stack[sp - 1u];
      if (f->node == dst) {
        return f->depth;
      }
      if (f->depth < lim && f->next_edge < g->offsets[f->node + 1u]) {
        uint32_t v = g->edges[f->next_edge++];
        if (f->depth + 1u < best[v]) {
          best[v] = f->depth + 1u;
          stack[sp].node = v;
          stack[sp].next_edge = g->offsets[v];
          stack[sp++].depth = f->depth + 1u;
        }
      } else {
        --sp;
      }
    }
  }
  return IDDFS_NONE;
}

static uint32_t iddfs_grid_dls(const uint8_t *walls, uint32_t rows, uint32_t cols, uint32_t u, uint32_t dst, uint32_t rem, uint64_t mask) {
  static const int32_t dr[4] = {-1, 1, 0, 0};
  static const int32_t dc[4] = {0, 0, -1, 1};
  if (u == dst) {
    return 1u;
  }
  if (rem == 0u) {
    return 0u;
  }
  int32_t r = (int32_t)(u / cols);
  int32_t c = (int32_t)(u % cols);
  for (uint32_t d = 0u; d < 4u; ++d) {
    int32_t nr = r + dr[d];
    int32_t nc = c + dc[d];
    if (nr >= 0 && nr < (int32_t)rows && nc >= 0 && nc < (int32_t)cols) {
      uint32_t v = (uint32_t)nr * cols + (uint32_t)nc;
      if (walls[v] == 0u && (mask & (1ull << v)) == 0ull) {
        if (iddfs_grid_dls(walls, rows, cols, v, dst, rem - 1u, mask | (1ull << v)) != 0u) {
          return 1u;
        }
      }
    }
  }
  return 0u;
}

static uint32_t iddfs_grid_recursive(const uint8_t *walls, uint32_t rows, uint32_t cols, uint32_t src, uint32_t dst, uint32_t max_d) {
  for (uint32_t lim = 0u; lim <= max_d; ++lim) {
    if (iddfs_grid_dls(walls, rows, cols, src, dst, lim, 1ull << src) != 0u) {
      return lim;
    }
  }
  return IDDFS_NONE;
}

static uint32_t iddfs_dls_tristate(const struct iddfs_csr *g, uint32_t u, uint32_t dst, uint32_t rem, uint64_t mask) {
  if (u == dst) {
    return 2u;
  }
  if (rem == 0u) {
    return 1u;
  }
  uint32_t cutoff = 0u;
  for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
    uint32_t v = g->edges[e];
    if ((mask & (1ull << v)) == 0ull) {
      uint32_t st = iddfs_dls_tristate(g, v, dst, rem - 1u, mask | (1ull << v));
      if (st == 2u) {
        return 2u;
      }
      if (st == 1u) {
        cutoff = 1u;
      }
    }
  }
  return cutoff;
}

static uint32_t iddfs_csr_cutoff_flag(const struct iddfs_csr *g, uint32_t src, uint32_t dst, uint32_t max_d) {
  for (uint32_t lim = 0u; lim <= max_d; ++lim) {
    uint32_t st = iddfs_dls_tristate(g, src, dst, lim, 1ull << src);
    if (st != 1u) {
      return st == 2u ? lim + 1u : 0u;
    }
  }
  return 0u;
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc ^ ((argc > 0 && argv != NULL && argv[0] != NULL) ? (uint32_t)(unsigned char)argv[0][0] : 0u);
  const uint32_t n = 16u;
  uint8_t adj[16u * 16u];
  uint32_t offsets[17u];
  uint32_t edges[64u];
  uint32_t ecnt = 0u;

  for (uint32_t i = 0u; i < n * n; ++i) {
    adj[i] = 0u;
  }
  for (uint32_t u = 0u; u < n; ++u) {
    offsets[u] = ecnt;
    uint32_t v1 = (u + 1u) % n;
    uint32_t v2 = (u + 4u + (seed & 1u)) % n;
    uint32_t nbrs[2] = {v1, v2};
    for (uint32_t k = 0u; k < 2u; ++k) {
      uint32_t v = nbrs[k];
      if (v != u && adj[(size_t)u * n + v] == 0u) {
        adj[(size_t)u * n + v] = 1u;
        edges[ecnt++] = v;
      }
    }
  }
  offsets[n] = ecnt;

  uint8_t walls[16u];
  for (uint32_t i = 0u; i < 16u; ++i) {
    walls[i] = (uint8_t)(((i == 5u || i == 9u) && ((seed & 1u) == 0u)) ? 1u : 0u);
  }
  walls[0] = 0u;
  walls[15] = 0u;

  struct iddfs_csr g_csr = {offsets, edges, n};
  uint32_t src = seed & 1u;
  uint32_t dst = 10u | (seed & 1u);

  uint32_t acc = 0u;
  acc ^= iddfs_csr_recursive(&g_csr, src, dst, 8u);
  acc ^= iddfs_csr_recursive_visited(&g_csr, src, dst, 8u) << 1u;
  acc ^= iddfs_csr_stack(&g_csr, src, dst, 8u);
  acc ^= iddfs_csr_stack_path_mask(&g_csr, src, dst, 8u) << 2u;
  acc ^= iddfs_matrix_stack(adj, n, src, dst, 8u);
  acc ^= iddfs_csr_node_count(&g_csr, src, dst, 8u);
  acc ^= iddfs_csr_depth_step2(&g_csr, src, dst, 8u);
  acc ^= iddfs_csr_parent_trace(&g_csr, src, dst, 8u);
  acc ^= iddfs_csr_ptr_walk(&g_csr, src, dst, 8u);
  acc ^= iddfs_csr_best_limit(&g_csr, src, dst, 8u);
  acc ^= iddfs_grid_recursive(walls, 4u, 4u, 0u, 15u, 8u);
  acc ^= iddfs_csr_cutoff_flag(&g_csr, src, dst, 8u);
  acc ^= (argc > 0 && argv != NULL && argv[0] != NULL && argv[0][0] == 0) ? 1u : 0u;
  return (int)(acc & 0x7fu);
}
