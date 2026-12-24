#include <stddef.h>
#include <stdint.h>

#define BFS_MAX_NODES 64u
#define BFS_INF UINT32_MAX

struct bfs_csr {
  const uint32_t *offsets;
  const uint32_t *edges;
  uint32_t count;
};

struct bfs_list {
  const uint32_t *head;
  const uint32_t *to;
  const uint32_t *next;
  uint32_t count;
};

/* Contrasts graph layouts, queue/frontier lowerings, visited tracking, and output modes for BFS. */

static uint32_t bfs_matrix_dist(const uint8_t *adj, uint32_t n, uint32_t src, uint32_t dst) {
  uint32_t dist[BFS_MAX_NODES];
  uint32_t queue[BFS_MAX_NODES];
  uint32_t qh = 0u;
  uint32_t qt = 0u;
  for (uint32_t i = 0u; i < n; ++i) {
    dist[i] = BFS_INF;
  }
  dist[src] = 0u;
  queue[qt++] = src;
  while (qh < qt) {
    uint32_t u = queue[qh++];
    size_t row = (size_t)u * (size_t)n;
    for (uint32_t v = 0u; v < n; ++v) {
      if (adj[row + (size_t)v] != 0u && dist[v] == BFS_INF) {
        dist[v] = dist[u] + 1u;
        queue[qt++] = v;
      }
    }
  }
  return dist[dst];
}

static uint32_t bfs_matrix_early_exit(const uint8_t *adj, uint32_t n, uint32_t src, uint32_t dst) {
  uint32_t dist[BFS_MAX_NODES];
  uint32_t queue[BFS_MAX_NODES];
  uint32_t qh = 0u;
  uint32_t qt = 0u;
  if (src == dst) {
    return 0u;
  }
  for (uint32_t i = 0u; i < n; ++i) {
    dist[i] = BFS_INF;
  }
  dist[src] = 0u;
  queue[qt++] = src;
  while (qh < qt) {
    uint32_t u = queue[qh++];
    size_t row = (size_t)u * (size_t)n;
    for (uint32_t v = 0u; v < n; ++v) {
      if (adj[row + (size_t)v] != 0u && dist[v] == BFS_INF) {
        dist[v] = dist[u] + 1u;
        if (v == dst) {
          return dist[v];
        }
        queue[qt++] = v;
      }
    }
  }
  return BFS_INF;
}

static uint32_t bfs_matrix_parent(const uint8_t *adj, uint32_t n, uint32_t src, uint32_t dst) {
  uint32_t parent[BFS_MAX_NODES];
  uint32_t queue[BFS_MAX_NODES];
  uint32_t qh = 0u;
  uint32_t qt = 0u;
  for (uint32_t i = 0u; i < n; ++i) {
    parent[i] = BFS_INF;
  }
  parent[src] = src;
  queue[qt++] = src;
  while (qh < qt) {
    uint32_t u = queue[qh++];
    size_t row = (size_t)u * (size_t)n;
    for (uint32_t v = 0u; v < n; ++v) {
      if (adj[row + (size_t)v] != 0u && parent[v] == BFS_INF) {
        parent[v] = u;
        queue[qt++] = v;
      }
    }
  }
  if (parent[dst] == BFS_INF) {
    return 0u;
  }
  uint32_t sum = 0u;
  for (uint32_t cur = dst; cur != src; cur = parent[cur]) {
    sum += cur + 1u;
  }
  return sum;
}

static uint32_t bfs_csr_queue(const struct bfs_csr *g, uint32_t src) {
  uint32_t dist[BFS_MAX_NODES];
  uint32_t queue[BFS_MAX_NODES];
  uint32_t qh = 0u;
  uint32_t qt = 0u;
  uint32_t sum = 0u;
  for (uint32_t i = 0u; i < g->count; ++i) {
    dist[i] = BFS_INF;
  }
  dist[src] = 0u;
  queue[qt++] = src;
  while (qh < qt) {
    uint32_t u = queue[qh++];
    uint32_t begin = g->offsets[u];
    uint32_t end = g->offsets[u + 1u];
    for (uint32_t e = begin; e < end; ++e) {
      uint32_t v = g->edges[e];
      if (dist[v] == BFS_INF) {
        dist[v] = dist[u] + 1u;
        queue[qt++] = v;
        sum += dist[v] ^ (v + 1u);
      }
    }
  }
  return sum;
}

static uint32_t bfs_csr_ring_queue(const struct bfs_csr *g, uint32_t src) {
  uint8_t seen[BFS_MAX_NODES];
  uint32_t ring[BFS_MAX_NODES];
  uint32_t head = 0u;
  uint32_t tail = 0u;
  uint32_t reached = 0u;
  for (uint32_t i = 0u; i < g->count; ++i) {
    seen[i] = 0u;
  }
  seen[src] = 1u;
  ring[tail++ & (BFS_MAX_NODES - 1u)] = src;
  while (head != tail) {
    uint32_t u = ring[head++ & (BFS_MAX_NODES - 1u)];
    ++reached;
    for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
      uint32_t v = g->edges[e];
      if (seen[v] == 0u) {
        seen[v] = 1u;
        ring[tail++ & (BFS_MAX_NODES - 1u)] = v;
      }
    }
  }
  return reached;
}

static uint32_t bfs_csr_bitset_visited(const struct bfs_csr *g, uint32_t src) {
  uint64_t visited = 1ull << src;
  uint32_t queue[BFS_MAX_NODES];
  uint32_t qh = 0u;
  uint32_t qt = 0u;
  queue[qt++] = src;
  while (qh < qt) {
    uint32_t u = queue[qh++];
    for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
      uint32_t v = g->edges[e];
      uint64_t bit = 1ull << v;
      if ((visited & bit) == 0ull) {
        visited |= bit;
        queue[qt++] = v;
      }
    }
  }
  return (uint32_t)(visited ^ (visited >> 32u));
}

static uint32_t bfs_csr_level_frontier(const struct bfs_csr *g, uint32_t src) {
  uint8_t seen[BFS_MAX_NODES];
  uint32_t cur[BFS_MAX_NODES];
  uint32_t nxt[BFS_MAX_NODES];
  uint32_t cur_n = 1u;
  uint32_t depth = 0u;
  for (uint32_t i = 0u; i < g->count; ++i) {
    seen[i] = 0u;
  }
  seen[src] = 1u;
  cur[0] = src;
  while (cur_n > 0u) {
    uint32_t nxt_n = 0u;
    for (uint32_t i = 0u; i < cur_n; ++i) {
      uint32_t u = cur[i];
      for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
        uint32_t v = g->edges[e];
        if (seen[v] == 0u) {
          seen[v] = 1u;
          nxt[nxt_n++] = v;
        }
      }
    }
    if (nxt_n > 0u) {
      ++depth;
    }
    for (uint32_t i = 0u; i < nxt_n; ++i) {
      cur[i] = nxt[i];
    }
    cur_n = nxt_n;
  }
  return depth;
}

static uint32_t bfs_csr_ptr_walk(const struct bfs_csr *g, uint32_t src) {
  uint8_t seen[BFS_MAX_NODES];
  uint32_t queue[BFS_MAX_NODES];
  uint32_t *qh = queue;
  uint32_t *qt = queue;
  uint32_t order = 0u;
  uint32_t acc = 0u;
  for (uint32_t i = 0u; i < g->count; ++i) {
    seen[i] = 0u;
  }
  seen[src] = 1u;
  *qt++ = src;
  while (qh < qt) {
    uint32_t u = *qh++;
    acc += (order++) * (u + 1u);
    const uint32_t *p = g->edges + g->offsets[u];
    const uint32_t *end = g->edges + g->offsets[u + 1u];
    while (p < end) {
      uint32_t v = *p++;
      if (seen[v] == 0u) {
        seen[v] = 1u;
        *qt++ = v;
      }
    }
  }
  return acc;
}

static uint32_t bfs_list_dist(const struct bfs_list *g, uint32_t src, uint32_t dst) {
  uint32_t dist[BFS_MAX_NODES];
  uint32_t queue[BFS_MAX_NODES];
  uint32_t qh = 0u;
  uint32_t qt = 0u;
  for (uint32_t i = 0u; i < g->count; ++i) {
    dist[i] = BFS_INF;
  }
  dist[src] = 0u;
  queue[qt++] = src;
  while (qh < qt) {
    uint32_t u = queue[qh++];
    for (uint32_t e = g->head[u]; e != BFS_INF; e = g->next[e]) {
      uint32_t v = g->to[e];
      if (dist[v] == BFS_INF) {
        dist[v] = dist[u] + 1u;
        queue[qt++] = v;
      }
    }
  }
  return dist[dst];
}

static uint32_t bfs_csr_count_paths(const struct bfs_csr *g, uint32_t src, uint32_t dst) {
  uint32_t dist[BFS_MAX_NODES];
  uint32_t ways[BFS_MAX_NODES];
  uint32_t queue[BFS_MAX_NODES];
  uint32_t qh = 0u;
  uint32_t qt = 0u;
  for (uint32_t i = 0u; i < g->count; ++i) {
    dist[i] = BFS_INF;
    ways[i] = 0u;
  }
  dist[src] = 0u;
  ways[src] = 1u;
  queue[qt++] = src;
  while (qh < qt) {
    uint32_t u = queue[qh++];
    for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
      uint32_t v = g->edges[e];
      if (dist[v] == BFS_INF) {
        dist[v] = dist[u] + 1u;
        ways[v] = ways[u];
        queue[qt++] = v;
      } else if (dist[v] == dist[u] + 1u) {
        ways[v] += ways[u];
      }
    }
  }
  return ways[dst];
}

static uint32_t bfs_grid_manhattan(const uint8_t *walls, uint32_t rows, uint32_t cols, uint32_t src, uint32_t dst) {
  static const int32_t dr[4] = {-1, 1, 0, 0};
  static const int32_t dc[4] = {0, 0, -1, 1};
  uint32_t dist[BFS_MAX_NODES];
  uint32_t queue[BFS_MAX_NODES];
  uint32_t total = rows * cols;
  uint32_t qh = 0u;
  uint32_t qt = 0u;
  for (uint32_t i = 0u; i < total; ++i) {
    dist[i] = BFS_INF;
  }
  dist[src] = 0u;
  queue[qt++] = src;
  while (qh < qt) {
    uint32_t u = queue[qh++];
    if (u == dst) {
      return dist[u];
    }
    int32_t r = (int32_t)(u / cols);
    int32_t c = (int32_t)(u % cols);
    for (uint32_t d = 0u; d < 4u; ++d) {
      int32_t nr = r + dr[d];
      int32_t nc = c + dc[d];
      if (nr >= 0 && nr < (int32_t)rows && nc >= 0 && nc < (int32_t)cols) {
        uint32_t v = (uint32_t)nr * cols + (uint32_t)nc;
        if (walls[v] == 0u && dist[v] == BFS_INF) {
          dist[v] = dist[u] + 1u;
          queue[qt++] = v;
        }
      }
    }
  }
  return BFS_INF;
}

static uint32_t bfs_csr_multi_source(const struct bfs_csr *g, uint32_t src_mask) {
  uint32_t dist[BFS_MAX_NODES];
  uint32_t queue[BFS_MAX_NODES];
  uint32_t qh = 0u;
  uint32_t qt = 0u;
  uint32_t max_d = 0u;
  for (uint32_t i = 0u; i < g->count; ++i) {
    if (i < 32u && ((src_mask & (1u << i)) != 0u)) {
      dist[i] = 0u;
      queue[qt++] = i;
    } else {
      dist[i] = BFS_INF;
    }
  }
  while (qh < qt) {
    uint32_t u = queue[qh++];
    for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
      uint32_t v = g->edges[e];
      if (dist[v] == BFS_INF) {
        dist[v] = dist[u] + 1u;
        if (dist[v] > max_d) {
          max_d = dist[v];
        }
        queue[qt++] = v;
      }
    }
  }
  return max_d;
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
    head[u] = BFS_INF;
    offsets[u] = ecnt;
    uint32_t v1 = (u + 1u) % n;
    uint32_t v2 = (u + 3u + (seed & 1u)) % n;
    uint32_t v3 = (u * 5u + 1u) % n;
    uint32_t nbrs[3] = {v1, v2, v3};
    for (uint32_t k = 0u; k < 3u; ++k) {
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

  uint8_t walls[16u];
  for (uint32_t i = 0u; i < 16u; ++i) {
    walls[i] = (uint8_t)(((i == 5u || i == 9u || i == 10u) && ((seed & 2u) == 0u)) ? 1u : 0u);
  }
  walls[0] = 0u;
  walls[15] = 0u;

  struct bfs_csr g_csr = {offsets, edges, n};
  struct bfs_list g_list = {head, to, next, n};
  uint32_t src = seed & 3u;
  uint32_t dst = 12u | (seed & 3u);

  uint32_t acc = 0u;
  acc ^= bfs_matrix_dist(adj, n, src, dst);
  acc ^= bfs_matrix_early_exit(adj, n, src, dst) << 1u;
  acc ^= bfs_matrix_parent(adj, n, src, dst);
  acc ^= bfs_csr_queue(&g_csr, src);
  acc ^= bfs_csr_ring_queue(&g_csr, src) << 2u;
  acc ^= bfs_csr_bitset_visited(&g_csr, src);
  acc ^= bfs_csr_level_frontier(&g_csr, src) << 3u;
  acc ^= bfs_csr_ptr_walk(&g_csr, src);
  acc ^= bfs_list_dist(&g_list, src, dst) << 1u;
  acc ^= bfs_csr_count_paths(&g_csr, src, dst);
  acc ^= bfs_grid_manhattan(walls, 4u, 4u, 0u, 15u);
  acc ^= bfs_csr_multi_source(&g_csr, 0x05u | (1u << (seed & 3u)));
  acc ^= (argc > 0 && argv != NULL && argv[0] != NULL && argv[0][0] == 0) ? 1u : 0u;
  return (int)(acc & 0x7fu);
}
