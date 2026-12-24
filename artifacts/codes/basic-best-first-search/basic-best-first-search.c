#include <stddef.h>
#include <stdint.h>

#define BEST_MAX_NODES 64u
#define BEST_MAX_HEAP 128u
#define BEST_INF UINT32_MAX

struct best_csr {
  const uint32_t *offsets;
  const uint32_t *edges;
  const uint32_t *weights;
  uint32_t count;
};

struct best_heap_item {
  uint32_t node;
  uint32_t score;
};

struct best_coord {
  int32_t x;
  int32_t y;
};

/* Contrasts priority queue lowerings, integer heuristics, greedy vs A*-style scoring, and beam search. */

static uint32_t best_abs_diff(int32_t a, int32_t b) {
  int64_t d = (int64_t)a - (int64_t)b;
  return (uint32_t)(d < 0 ? -d : d);
}

static uint32_t best_h_manhattan(const struct best_coord *pos, uint32_t u, uint32_t dst) {
  return best_abs_diff(pos[u].x, pos[dst].x) + best_abs_diff(pos[u].y, pos[dst].y);
}

static uint32_t best_h_chebyshev(const struct best_coord *pos, uint32_t u, uint32_t dst) {
  uint32_t dx = best_abs_diff(pos[u].x, pos[dst].x);
  uint32_t dy = best_abs_diff(pos[u].y, pos[dst].y);
  return dx > dy ? dx : dy;
}

static uint32_t best_h_l2sq(const struct best_coord *pos, uint32_t u, uint32_t dst) {
  uint32_t dx = best_abs_diff(pos[u].x, pos[dst].x);
  uint32_t dy = best_abs_diff(pos[u].y, pos[dst].y);
  return dx * dx + dy * dy;
}

static void best_heap_push(struct best_heap_item *heap, uint32_t *sz, uint32_t node, uint32_t score) {
  uint32_t i = (*sz)++;
  while (i > 0u) {
    uint32_t p = (i - 1u) / 2u;
    if (heap[p].score <= score) {
      break;
    }
    heap[i] = heap[p];
    i = p;
  }
  heap[i].node = node;
  heap[i].score = score;
}

static struct best_heap_item best_heap_pop(struct best_heap_item *heap, uint32_t *sz) {
  struct best_heap_item top = heap[0];
  struct best_heap_item last = heap[--(*sz)];
  uint32_t i = 0u;
  while (2u * i + 1u < *sz) {
    uint32_t c = 2u * i + 1u;
    if (c + 1u < *sz && heap[c + 1u].score < heap[c].score) {
      ++c;
    }
    if (last.score <= heap[c].score) {
      break;
    }
    heap[i] = heap[c];
    i = c;
  }
  if (*sz > 0u) {
    heap[i] = last;
  }
  return top;
}

static uint32_t best_linear_manhattan(const struct best_csr *g, const struct best_coord *pos, uint32_t src, uint32_t dst) {
  uint8_t state[BEST_MAX_NODES];
  uint32_t score[BEST_MAX_NODES];
  for (uint32_t i = 0u; i < g->count; ++i) {
    state[i] = 0u;
    score[i] = BEST_INF;
  }
  state[src] = 1u;
  score[src] = best_h_manhattan(pos, src, dst);
  uint32_t visits = 0u;
  while (visits < g->count) {
    uint32_t best = BEST_INF;
    for (uint32_t i = 0u; i < g->count; ++i) {
      if (state[i] == 1u && (best == BEST_INF || score[i] < score[best])) {
        best = i;
      }
    }
    if (best == BEST_INF) {
      break;
    }
    state[best] = 2u;
    ++visits;
    if (best == dst) {
      return visits;
    }
    for (uint32_t e = g->offsets[best]; e < g->offsets[best + 1u]; ++e) {
      uint32_t v = g->edges[e];
      if (state[v] == 0u) {
        state[v] = 1u;
        score[v] = best_h_manhattan(pos, v, dst);
      }
    }
  }
  return visits;
}

static uint32_t best_heap_manhattan(const struct best_csr *g, const struct best_coord *pos, uint32_t src, uint32_t dst) {
  uint8_t seen[BEST_MAX_NODES];
  struct best_heap_item heap[BEST_MAX_HEAP];
  uint32_t hsz = 0u, visits = 0u;
  for (uint32_t i = 0u; i < g->count; ++i) {
    seen[i] = 0u;
  }
  seen[src] = 1u;
  best_heap_push(heap, &hsz, src, best_h_manhattan(pos, src, dst));
  while (hsz > 0u) {
    struct best_heap_item cur = best_heap_pop(heap, &hsz);
    ++visits;
    if (cur.node == dst) {
      return visits;
    }
    for (uint32_t e = g->offsets[cur.node]; e < g->offsets[cur.node + 1u]; ++e) {
      uint32_t v = g->edges[e];
      if (seen[v] == 0u && hsz < BEST_MAX_HEAP) {
        seen[v] = 1u;
        best_heap_push(heap, &hsz, v, best_h_manhattan(pos, v, dst));
      }
    }
  }
  return visits;
}

static uint32_t best_heap_chebyshev(const struct best_csr *g, const struct best_coord *pos, uint32_t src, uint32_t dst) {
  uint8_t seen[BEST_MAX_NODES];
  struct best_heap_item heap[BEST_MAX_HEAP];
  uint32_t hsz = 0u, visits = 0u;
  for (uint32_t i = 0u; i < g->count; ++i) {
    seen[i] = 0u;
  }
  seen[src] = 1u;
  best_heap_push(heap, &hsz, src, best_h_chebyshev(pos, src, dst));
  while (hsz > 0u) {
    struct best_heap_item cur = best_heap_pop(heap, &hsz);
    ++visits;
    if (cur.node == dst) {
      return visits;
    }
    for (uint32_t e = g->offsets[cur.node]; e < g->offsets[cur.node + 1u]; ++e) {
      uint32_t v = g->edges[e];
      if (seen[v] == 0u && hsz < BEST_MAX_HEAP) {
        seen[v] = 1u;
        best_heap_push(heap, &hsz, v, best_h_chebyshev(pos, v, dst));
      }
    }
  }
  return visits;
}

static uint32_t best_heap_l2sq(const struct best_csr *g, const struct best_coord *pos, uint32_t src, uint32_t dst) {
  uint8_t seen[BEST_MAX_NODES];
  struct best_heap_item heap[BEST_MAX_HEAP];
  uint32_t hsz = 0u, visits = 0u;
  for (uint32_t i = 0u; i < g->count; ++i) {
    seen[i] = 0u;
  }
  seen[src] = 1u;
  best_heap_push(heap, &hsz, src, best_h_l2sq(pos, src, dst));
  while (hsz > 0u) {
    struct best_heap_item cur = best_heap_pop(heap, &hsz);
    ++visits;
    if (cur.node == dst) {
      return visits;
    }
    for (uint32_t e = g->offsets[cur.node]; e < g->offsets[cur.node + 1u]; ++e) {
      uint32_t v = g->edges[e];
      if (seen[v] == 0u && hsz < BEST_MAX_HEAP) {
        seen[v] = 1u;
        best_heap_push(heap, &hsz, v, best_h_l2sq(pos, v, dst));
      }
    }
  }
  return visits;
}

static uint32_t best_sorted_array(const struct best_csr *g, const struct best_coord *pos, uint32_t src, uint32_t dst) {
  uint8_t seen[BEST_MAX_NODES];
  struct best_heap_item arr[BEST_MAX_NODES];
  uint32_t sz = 0u, visits = 0u;
  for (uint32_t i = 0u; i < g->count; ++i) {
    seen[i] = 0u;
  }
  seen[src] = 1u;
  arr[sz].node = src;
  arr[sz++].score = best_h_manhattan(pos, src, dst);
  while (sz > 0u) {
    uint32_t u = arr[--sz].node;
    ++visits;
    if (u == dst) {
      return visits;
    }
    for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
      uint32_t v = g->edges[e];
      if (seen[v] == 0u) {
        seen[v] = 1u;
        uint32_t sc = best_h_manhattan(pos, v, dst);
        uint32_t k = sz++;
        while (k > 0u && arr[k - 1u].score < sc) {
          arr[k] = arr[k - 1u];
          --k;
        }
        arr[k].node = v;
        arr[k].score = sc;
      }
    }
  }
  return visits;
}

static uint32_t best_matrix_greedy(const uint8_t *adj, uint32_t n, const struct best_coord *pos, uint32_t src, uint32_t dst) {
  uint8_t state[BEST_MAX_NODES];
  uint32_t h[BEST_MAX_NODES];
  for (uint32_t i = 0u; i < n; ++i) {
    state[i] = 0u;
    h[i] = best_h_manhattan(pos, i, dst);
  }
  state[src] = 1u;
  uint32_t visits = 0u;
  while (visits < n) {
    uint32_t best = BEST_INF;
    for (uint32_t i = 0u; i < n; ++i) {
      if (state[i] == 1u && (best == BEST_INF || h[i] < h[best])) {
        best = i;
      }
    }
    if (best == BEST_INF) {
      break;
    }
    state[best] = 2u;
    ++visits;
    if (best == dst) {
      return visits;
    }
    size_t row = (size_t)best * (size_t)n;
    for (uint32_t v = 0u; v < n; ++v) {
      if (adj[row + (size_t)v] != 0u && state[v] == 0u) {
        state[v] = 1u;
      }
    }
  }
  return visits;
}

static uint32_t best_astar_weighted_heap(const struct best_csr *g, const struct best_coord *pos, uint32_t src, uint32_t dst, uint32_t w_h) {
  uint32_t gscore[BEST_MAX_NODES];
  struct best_heap_item heap[BEST_MAX_HEAP];
  uint32_t hsz = 0u;
  for (uint32_t i = 0u; i < g->count; ++i) {
    gscore[i] = BEST_INF;
  }
  gscore[src] = 0u;
  best_heap_push(heap, &hsz, src, w_h * best_h_manhattan(pos, src, dst));
  while (hsz > 0u) {
    struct best_heap_item cur = best_heap_pop(heap, &hsz);
    uint32_t u = cur.node;
    if (u == dst) {
      return gscore[dst];
    }
    for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
      uint32_t v = g->edges[e];
      uint32_t nd = gscore[u] + g->weights[e];
      if (nd < gscore[v] && hsz < BEST_MAX_HEAP) {
        gscore[v] = nd;
        best_heap_push(heap, &hsz, v, nd + w_h * best_h_manhattan(pos, v, dst));
      }
    }
  }
  return BEST_INF;
}

static uint32_t best_astar_heap(const struct best_csr *g, const struct best_coord *pos, uint32_t src, uint32_t dst) {
  return best_astar_weighted_heap(g, pos, src, dst, 1u);
}

static uint32_t best_weighted_astar(const struct best_csr *g, const struct best_coord *pos, uint32_t src, uint32_t dst) {
  return best_astar_weighted_heap(g, pos, src, dst, 2u);
}

static uint32_t best_bucket_greedy(const struct best_csr *g, const struct best_coord *pos, uint32_t src, uint32_t dst) {
  uint8_t seen[BEST_MAX_NODES];
  uint32_t buckets[64u][8u];
  uint32_t bsz[64u];
  for (uint32_t i = 0u; i < 64u; ++i) {
    bsz[i] = 0u;
  }
  for (uint32_t i = 0u; i < g->count; ++i) {
    seen[i] = 0u;
  }
  uint32_t h0 = best_h_manhattan(pos, src, dst) & 63u;
  seen[src] = 1u;
  buckets[h0][bsz[h0]++] = src;
  uint32_t visits = 0u;
  for (uint32_t b = 0u; b < 64u;) {
    if (bsz[b] == 0u) {
      ++b;
      continue;
    }
    uint32_t u = buckets[b][--bsz[b]];
    ++visits;
    if (u == dst) {
      return visits;
    }
    for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
      uint32_t v = g->edges[e];
      if (seen[v] == 0u) {
        seen[v] = 1u;
        uint32_t hv = best_h_manhattan(pos, v, dst) & 63u;
        if (bsz[hv] < 8u) {
          buckets[hv][bsz[hv]++] = v;
          if (hv < b) {
            b = hv;
          }
        }
      }
    }
  }
  return visits;
}

static uint32_t best_heap_parent_cost(const struct best_csr *g, const struct best_coord *pos, uint32_t src, uint32_t dst) {
  uint32_t parent[BEST_MAX_NODES];
  uint32_t pweight[BEST_MAX_NODES];
  struct best_heap_item heap[BEST_MAX_HEAP];
  uint32_t hsz = 0u;
  for (uint32_t i = 0u; i < g->count; ++i) {
    parent[i] = BEST_INF;
    pweight[i] = 0u;
  }
  parent[src] = src;
  best_heap_push(heap, &hsz, src, best_h_manhattan(pos, src, dst));
  while (hsz > 0u) {
    uint32_t u = best_heap_pop(heap, &hsz).node;
    if (u == dst) {
      break;
    }
    for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
      uint32_t v = g->edges[e];
      if (parent[v] == BEST_INF && hsz < BEST_MAX_HEAP) {
        parent[v] = u;
        pweight[v] = g->weights[e];
        best_heap_push(heap, &hsz, v, best_h_manhattan(pos, v, dst));
      }
    }
  }
  if (parent[dst] == BEST_INF) {
    return 0u;
  }
  uint32_t total = 0u;
  for (uint32_t cur = dst; cur != src; cur = parent[cur]) {
    total += pweight[cur];
  }
  return total;
}

static uint32_t best_grid_manhattan(const uint8_t *walls, uint32_t rows, uint32_t cols, uint32_t src, uint32_t dst) {
  static const int32_t dr[4] = {-1, 1, 0, 0};
  static const int32_t dc[4] = {0, 0, -1, 1};
  uint8_t seen[BEST_MAX_NODES];
  struct best_heap_item heap[BEST_MAX_HEAP];
  uint32_t total = rows * cols, hsz = 0u, visits = 0u;
  for (uint32_t i = 0u; i < total; ++i) {
    seen[i] = 0u;
  }
  seen[src] = 1u;
  best_heap_push(heap, &hsz, src, best_abs_diff((int32_t)(src / cols), (int32_t)(dst / cols)) + best_abs_diff((int32_t)(src % cols), (int32_t)(dst % cols)));
  while (hsz > 0u) {
    uint32_t u = best_heap_pop(heap, &hsz).node;
    ++visits;
    if (u == dst) {
      return visits;
    }
    int32_t r = (int32_t)(u / cols), c = (int32_t)(u % cols);
    for (uint32_t d = 0u; d < 4u; ++d) {
      int32_t nr = r + dr[d], nc = c + dc[d];
      if (nr >= 0 && nr < (int32_t)rows && nc >= 0 && nc < (int32_t)cols) {
        uint32_t v = (uint32_t)nr * cols + (uint32_t)nc;
        if (walls[v] == 0u && seen[v] == 0u && hsz < BEST_MAX_HEAP) {
          seen[v] = 1u;
          uint32_t hv = best_abs_diff(nr, (int32_t)(dst / cols)) + best_abs_diff(nc, (int32_t)(dst % cols));
          best_heap_push(heap, &hsz, v, hv);
        }
      }
    }
  }
  return visits;
}

static uint32_t best_beam_search(const struct best_csr *g, const struct best_coord *pos, uint32_t src, uint32_t dst, uint32_t width) {
  uint8_t seen[BEST_MAX_NODES];
  uint32_t cur[BEST_MAX_NODES];
  struct best_heap_item cand[BEST_MAX_NODES];
  uint32_t cur_n = 1u, depth = 0u;
  for (uint32_t i = 0u; i < g->count; ++i) {
    seen[i] = 0u;
  }
  seen[src] = 1u;
  cur[0] = src;
  while (cur_n > 0u && depth < g->count) {
    uint32_t cn = 0u;
    for (uint32_t i = 0u; i < cur_n; ++i) {
      if (cur[i] == dst) {
        return depth;
      }
      for (uint32_t e = g->offsets[cur[i]]; e < g->offsets[cur[i] + 1u]; ++e) {
        uint32_t v = g->edges[e];
        if (seen[v] == 0u && cn < BEST_MAX_NODES) {
          seen[v] = 1u;
          uint32_t sc = best_h_manhattan(pos, v, dst);
          uint32_t k = cn++;
          while (k > 0u && cand[k - 1u].score > sc) {
            cand[k] = cand[k - 1u];
            --k;
          }
          cand[k].node = v;
          cand[k].score = sc;
        }
      }
    }
    cur_n = cn < width ? cn : width;
    for (uint32_t i = 0u; i < cur_n; ++i) {
      cur[i] = cand[i].node;
    }
    ++depth;
  }
  return BEST_INF;
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc ^ ((argc > 0 && argv != NULL && argv[0] != NULL) ? (uint32_t)(unsigned char)argv[0][0] : 0u);
  const uint32_t n = 16u;
  uint8_t adj[16u * 16u];
  uint32_t offsets[17u], edges[64u], weights[64u];
  struct best_coord pos[16u];
  uint32_t ecnt = 0u;

  for (uint32_t i = 0u; i < n * n; ++i) {
    adj[i] = 0u;
  }
  for (uint32_t u = 0u; u < n; ++u) {
    pos[u].x = (int32_t)(u % 4u);
    pos[u].y = (int32_t)(u / 4u);
  }
  for (uint32_t u = 0u; u < n; ++u) {
    offsets[u] = ecnt;
    uint32_t r = u / 4u, c = u % 4u;
    if (c + 1u < 4u) {
      uint32_t v = u + 1u;
      adj[(size_t)u * n + v] = 1u;
      edges[ecnt] = v;
      weights[ecnt++] = 1u + ((u + seed) & 3u);
    }
    if (r + 1u < 4u) {
      uint32_t v = u + 4u;
      adj[(size_t)u * n + v] = 1u;
      edges[ecnt] = v;
      weights[ecnt++] = 2u + ((u ^ seed) & 3u);
    }
    if (c + 1u < 4u && r + 1u < 4u) {
      uint32_t v = u + 5u;
      adj[(size_t)u * n + v] = 1u;
      edges[ecnt] = v;
      weights[ecnt++] = 3u + ((u + seed) & 1u);
    }
  }
  offsets[n] = ecnt;

  uint8_t walls[16u];
  for (uint32_t i = 0u; i < 16u; ++i) {
    walls[i] = (uint8_t)(((i == 5u || i == 9u) && ((seed & 1u) == 0u)) ? 1u : 0u);
  }
  walls[0] = 0u;
  walls[15] = 0u;

  struct best_csr g_csr = {offsets, edges, weights, n};
  uint32_t src = seed & 1u;
  uint32_t dst = 14u | (seed & 1u);

  uint32_t acc = 0u;
  acc ^= best_linear_manhattan(&g_csr, pos, src, dst);
  acc ^= best_heap_manhattan(&g_csr, pos, src, dst) << 1u;
  acc ^= best_heap_chebyshev(&g_csr, pos, src, dst);
  acc ^= best_heap_l2sq(&g_csr, pos, src, dst) << 2u;
  acc ^= best_sorted_array(&g_csr, pos, src, dst);
  acc ^= best_matrix_greedy(adj, n, pos, src, dst);
  acc ^= best_astar_heap(&g_csr, pos, src, dst);
  acc ^= best_weighted_astar(&g_csr, pos, src, dst) << 1u;
  acc ^= best_bucket_greedy(&g_csr, pos, src, dst);
  acc ^= best_heap_parent_cost(&g_csr, pos, src, dst);
  acc ^= best_grid_manhattan(walls, 4u, 4u, 0u, 15u);
  acc ^= best_beam_search(&g_csr, pos, src, dst, 3u);
  acc ^= (argc > 0 && argv != NULL && argv[0] != NULL && argv[0][0] == 0) ? 1u : 0u;
  return (int)(acc & 0x7fu);
}
