#include <stddef.h>
#include <stdint.h>

#define DFS_MAX_NODES 64u
#define DFS_NONE UINT32_MAX

struct dfs_csr {
  const uint32_t *offsets;
  const uint32_t *edges;
  uint32_t count;
};

struct dfs_list {
  const uint32_t *head;
  const uint32_t *to;
  const uint32_t *next;
  uint32_t count;
};

/* Contrasts recursive vs explicit-stack DFS, graph layouts, visited bitsets, and traversal properties. */

static uint32_t dfs_csr_pre_step(const struct dfs_csr *g, uint32_t u, uint8_t *seen, uint32_t *tick) {
  seen[u] = 1u;
  uint32_t acc = (*tick) * (u + 1u);
  ++(*tick);
  for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
    uint32_t v = g->edges[e];
    if (seen[v] == 0u) {
      acc += dfs_csr_pre_step(g, v, seen, tick);
    }
  }
  return acc;
}

static uint32_t dfs_csr_recursive_preorder(const struct dfs_csr *g, uint32_t src) {
  uint8_t seen[DFS_MAX_NODES];
  uint32_t tick = 1u;
  for (uint32_t i = 0u; i < g->count; ++i) {
    seen[i] = 0u;
  }
  return dfs_csr_pre_step(g, src, seen, &tick);
}

static uint32_t dfs_csr_post_step(const struct dfs_csr *g, uint32_t u, uint8_t *seen, uint32_t *tick) {
  seen[u] = 1u;
  uint32_t acc = 0u;
  for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
    uint32_t v = g->edges[e];
    if (seen[v] == 0u) {
      acc += dfs_csr_post_step(g, v, seen, tick);
    }
  }
  acc += (*tick) * (u + 1u);
  ++(*tick);
  return acc;
}

static uint32_t dfs_csr_recursive_postorder(const struct dfs_csr *g, uint32_t src) {
  uint8_t seen[DFS_MAX_NODES];
  uint32_t tick = 1u;
  for (uint32_t i = 0u; i < g->count; ++i) {
    seen[i] = 0u;
  }
  return dfs_csr_post_step(g, src, seen, &tick);
}

static uint32_t dfs_csr_stack_preorder(const struct dfs_csr *g, uint32_t src) {
  uint8_t seen[DFS_MAX_NODES];
  uint32_t stack[DFS_MAX_NODES * 4u];
  uint32_t sp = 0u;
  uint32_t tick = 1u;
  uint32_t acc = 0u;
  for (uint32_t i = 0u; i < g->count; ++i) {
    seen[i] = 0u;
  }
  stack[sp++] = src;
  while (sp > 0u) {
    uint32_t u = stack[--sp];
    if (seen[u] != 0u) {
      continue;
    }
    seen[u] = 1u;
    acc += (tick++) * (u + 1u);
    uint32_t begin = g->offsets[u];
    uint32_t end = g->offsets[u + 1u];
    for (uint32_t e = end; e > begin; --e) {
      uint32_t v = g->edges[e - 1u];
      if (seen[v] == 0u) {
        stack[sp++] = v;
      }
    }
  }
  return acc;
}

static uint32_t dfs_csr_stack_postorder(const struct dfs_csr *g, uint32_t src) {
  uint8_t seen[DFS_MAX_NODES];
  uint32_t s_node[DFS_MAX_NODES];
  uint32_t s_edge[DFS_MAX_NODES];
  uint32_t sp = 0u;
  uint32_t tick = 1u;
  uint32_t acc = 0u;
  for (uint32_t i = 0u; i < g->count; ++i) {
    seen[i] = 0u;
  }
  seen[src] = 1u;
  s_node[sp] = src;
  s_edge[sp++] = g->offsets[src];
  while (sp > 0u) {
    uint32_t top = sp - 1u;
    uint32_t u = s_node[top];
    if (s_edge[top] < g->offsets[u + 1u]) {
      uint32_t v = g->edges[s_edge[top]++];
      if (seen[v] == 0u) {
        seen[v] = 1u;
        s_node[sp] = v;
        s_edge[sp++] = g->offsets[v];
      }
    } else {
      acc += (tick++) * (u + 1u);
      --sp;
    }
  }
  return acc;
}

static uint32_t dfs_matrix_stack(const uint8_t *adj, uint32_t n, uint32_t src) {
  uint8_t seen[DFS_MAX_NODES];
  uint32_t stack[DFS_MAX_NODES];
  uint32_t sp = 0u;
  uint32_t count = 0u;
  for (uint32_t i = 0u; i < n; ++i) {
    seen[i] = 0u;
  }
  seen[src] = 1u;
  stack[sp++] = src;
  while (sp > 0u) {
    uint32_t u = stack[--sp];
    ++count;
    size_t row = (size_t)u * (size_t)n;
    for (uint32_t v = n; v > 0u; --v) {
      uint32_t idx = v - 1u;
      if (adj[row + (size_t)idx] != 0u && seen[idx] == 0u) {
        seen[idx] = 1u;
        stack[sp++] = idx;
      }
    }
  }
  return count;
}

static uint32_t dfs_matrix_bitset_reach(const uint8_t *adj, uint32_t n, uint32_t src, uint32_t dst) {
  uint64_t visited = 1ull << src;
  uint32_t stack[DFS_MAX_NODES];
  uint32_t sp = 0u;
  stack[sp++] = src;
  while (sp > 0u) {
    uint32_t u = stack[--sp];
    if (u == dst) {
      return 1u;
    }
    size_t row = (size_t)u * (size_t)n;
    for (uint32_t v = 0u; v < n; ++v) {
      uint64_t bit = 1ull << v;
      if (adj[row + (size_t)v] != 0u && (visited & bit) == 0ull) {
        visited |= bit;
        stack[sp++] = v;
      }
    }
  }
  return 0u;
}

static uint32_t dfs_csr_ptr_walk(const struct dfs_csr *g, uint32_t src) {
  uint8_t seen[DFS_MAX_NODES];
  const uint32_t *cur_ptr[DFS_MAX_NODES];
  const uint32_t *end_ptr[DFS_MAX_NODES];
  uint32_t sp = 0u;
  uint32_t sum = src + 1u;
  for (uint32_t i = 0u; i < g->count; ++i) {
    seen[i] = 0u;
  }
  seen[src] = 1u;
  cur_ptr[sp] = g->edges + g->offsets[src];
  end_ptr[sp++] = g->edges + g->offsets[src + 1u];
  while (sp > 0u) {
    uint32_t top = sp - 1u;
    if (cur_ptr[top] < end_ptr[top]) {
      uint32_t v = *cur_ptr[top]++;
      if (seen[v] == 0u) {
        seen[v] = 1u;
        sum += v + 1u;
        cur_ptr[sp] = g->edges + g->offsets[v];
        end_ptr[sp++] = g->edges + g->offsets[v + 1u];
      }
    } else {
      --sp;
    }
  }
  return sum;
}

static uint32_t dfs_list_stack(const struct dfs_list *g, uint32_t src) {
  uint8_t seen[DFS_MAX_NODES];
  uint32_t stack[DFS_MAX_NODES];
  uint32_t sp = 0u;
  uint32_t acc = 0u;
  for (uint32_t i = 0u; i < g->count; ++i) {
    seen[i] = 0u;
  }
  seen[src] = 1u;
  stack[sp++] = src;
  while (sp > 0u) {
    uint32_t u = stack[--sp];
    acc = (acc * 3u) ^ (u + 1u);
    for (uint32_t e = g->head[u]; e != DFS_NONE; e = g->next[e]) {
      uint32_t v = g->to[e];
      if (seen[v] == 0u) {
        seen[v] = 1u;
        stack[sp++] = v;
      }
    }
  }
  return acc;
}

static uint32_t dfs_csr_cycle_detect(const struct dfs_csr *g) {
  uint8_t color[DFS_MAX_NODES];
  uint32_t s_node[DFS_MAX_NODES];
  uint32_t s_edge[DFS_MAX_NODES];
  for (uint32_t i = 0u; i < g->count; ++i) {
    color[i] = 0u;
  }
  for (uint32_t start = 0u; start < g->count; ++start) {
    if (color[start] != 0u) {
      continue;
    }
    uint32_t sp = 0u;
    color[start] = 1u;
    s_node[sp] = start;
    s_edge[sp++] = g->offsets[start];
    while (sp > 0u) {
      uint32_t top = sp - 1u;
      uint32_t u = s_node[top];
      if (s_edge[top] < g->offsets[u + 1u]) {
        uint32_t v = g->edges[s_edge[top]++];
        if (color[v] == 1u) {
          return 1u;
        }
        if (color[v] == 0u) {
          color[v] = 1u;
          s_node[sp] = v;
          s_edge[sp++] = g->offsets[v];
        }
      } else {
        color[u] = 2u;
        --sp;
      }
    }
  }
  return 0u;
}

static uint32_t dfs_csr_path_len(const struct dfs_csr *g, uint32_t src, uint32_t dst) {
  uint32_t parent[DFS_MAX_NODES];
  uint32_t stack[DFS_MAX_NODES];
  uint32_t sp = 0u;
  for (uint32_t i = 0u; i < g->count; ++i) {
    parent[i] = DFS_NONE;
  }
  parent[src] = src;
  stack[sp++] = src;
  while (sp > 0u) {
    uint32_t u = stack[--sp];
    if (u == dst) {
      break;
    }
    for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
      uint32_t v = g->edges[e];
      if (parent[v] == DFS_NONE) {
        parent[v] = u;
        stack[sp++] = v;
      }
    }
  }
  if (parent[dst] == DFS_NONE) {
    return 0u;
  }
  uint32_t len = 0u;
  for (uint32_t cur = dst; cur != src; cur = parent[cur]) {
    ++len;
  }
  return len;
}

static uint32_t dfs_csr_components(const struct dfs_csr *g) {
  uint8_t seen[DFS_MAX_NODES];
  uint32_t stack[DFS_MAX_NODES];
  uint32_t comps = 0u;
  for (uint32_t i = 0u; i < g->count; ++i) {
    seen[i] = 0u;
  }
  for (uint32_t start = 0u; start < g->count; ++start) {
    if (seen[start] != 0u) {
      continue;
    }
    ++comps;
    uint32_t sp = 0u;
    seen[start] = 1u;
    stack[sp++] = start;
    while (sp > 0u) {
      uint32_t u = stack[--sp];
      for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
        uint32_t v = g->edges[e];
        if (seen[v] == 0u) {
          seen[v] = 1u;
          stack[sp++] = v;
        }
      }
    }
  }
  return comps;
}

static uint32_t dfs_csr_topo_order(const struct dfs_csr *g) {
  uint8_t seen[DFS_MAX_NODES];
  uint32_t s_node[DFS_MAX_NODES];
  uint32_t s_edge[DFS_MAX_NODES];
  uint32_t out_pos = g->count;
  uint32_t acc = 0u;
  for (uint32_t i = 0u; i < g->count; ++i) {
    seen[i] = 0u;
  }
  for (uint32_t start = 0u; start < g->count; ++start) {
    if (seen[start] != 0u) {
      continue;
    }
    uint32_t sp = 0u;
    seen[start] = 1u;
    s_node[sp] = start;
    s_edge[sp++] = g->offsets[start];
    while (sp > 0u) {
      uint32_t top = sp - 1u;
      uint32_t u = s_node[top];
      if (s_edge[top] < g->offsets[u + 1u]) {
        uint32_t v = g->edges[s_edge[top]++];
        if (seen[v] == 0u) {
          seen[v] = 1u;
          s_node[sp] = v;
          s_edge[sp++] = g->offsets[v];
        }
      } else {
        acc += (--out_pos + 1u) * (u + 1u);
        --sp;
      }
    }
  }
  return acc;
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc ^ ((argc > 0 && argv != NULL && argv[0] != NULL) ? (uint32_t)(unsigned char)argv[0][0] : 0u);
  const uint32_t n = 16u;
  uint8_t adj[16u * 16u];
  uint32_t offsets[17u];
  uint32_t edges[64u];
  uint32_t head[16u];
  uint32_t to[64u];
  uint32_t next[64u];
  uint32_t ecnt = 0u;

  for (uint32_t i = 0u; i < n * n; ++i) {
    adj[i] = 0u;
  }
  for (uint32_t u = 0u; u < n; ++u) {
    head[u] = DFS_NONE;
    offsets[u] = ecnt;
    uint32_t v1 = (u + 1u) % n;
    uint32_t v2 = (u + 2u + (seed & 3u)) % n;
    uint32_t nbrs[2] = {v1, v2};
    for (uint32_t k = 0u; k < 2u; ++k) {
      uint32_t v = nbrs[k];
      if (v != u && adj[(size_t)u * n + v] == 0u) {
        adj[(size_t)u * n + v] = 1u;
        edges[ecnt] = v;
        to[ecnt] = v;
        next[ecnt] = head[u];
        head[u] = ecnt;
        ++ecnt;
      }
    }
  }
  offsets[n] = ecnt;

  struct dfs_csr g_csr = {offsets, edges, n};
  struct dfs_list g_list = {head, to, next, n};
  uint32_t src = seed & 3u;
  uint32_t dst = 12u | (seed & 3u);

  uint32_t acc = 0u;
  acc ^= dfs_csr_recursive_preorder(&g_csr, src);
  acc ^= dfs_csr_recursive_postorder(&g_csr, src);
  acc ^= dfs_csr_stack_preorder(&g_csr, src);
  acc ^= dfs_csr_stack_postorder(&g_csr, src);
  acc ^= dfs_matrix_stack(adj, n, src);
  acc ^= dfs_matrix_bitset_reach(adj, n, src, dst);
  acc ^= dfs_csr_ptr_walk(&g_csr, src);
  acc ^= dfs_list_stack(&g_list, src);
  acc ^= dfs_csr_cycle_detect(&g_csr);
  acc ^= dfs_csr_path_len(&g_csr, src, dst);
  acc ^= dfs_csr_components(&g_csr);
  acc ^= dfs_csr_topo_order(&g_csr);
  acc ^= (argc > 0 && argv != NULL && argv[0] != NULL && argv[0][0] == 0) ? 1u : 0u;
  return (int)(acc & 0x7fu);
}
