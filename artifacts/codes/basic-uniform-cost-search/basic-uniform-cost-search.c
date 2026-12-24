#include <stddef.h>
#include <stdint.h>

#define UCS_MAX_NODES 64u
#define UCS_MAX_HEAP 128u
#define UCS_INF UINT32_MAX

struct ucs_csr {
  const uint32_t *offsets;
  const uint32_t *edges;
  const uint32_t *weights;
  uint32_t count;
};

struct ucs_heap_item {
  uint32_t node;
  uint32_t dist;
};

/* Contrasts priority queue lowerings, graph layouts, early-exit vs full SSSP, and minimax cost for UCS. */

static void ucs_heap_push(struct ucs_heap_item *heap, uint32_t *sz, uint32_t node, uint32_t dist) {
  uint32_t i = (*sz)++;
  while (i > 0u) {
    uint32_t p = (i - 1u) / 2u;
    if (heap[p].dist <= dist) {
      break;
    }
    heap[i] = heap[p];
    i = p;
  }
  heap[i].node = node;
  heap[i].dist = dist;
}

static struct ucs_heap_item ucs_heap_pop(struct ucs_heap_item *heap, uint32_t *sz) {
  struct ucs_heap_item top = heap[0];
  struct ucs_heap_item last = heap[--(*sz)];
  uint32_t i = 0u;
  while (2u * i + 1u < *sz) {
    uint32_t c = 2u * i + 1u;
    if (c + 1u < *sz && heap[c + 1u].dist < heap[c].dist) {
      ++c;
    }
    if (last.dist <= heap[c].dist) {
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

static uint32_t ucs_matrix_linear(const uint32_t *wmat, uint32_t n, uint32_t src, uint32_t dst) {
  uint32_t dist[UCS_MAX_NODES];
  uint8_t settled[UCS_MAX_NODES];
  for (uint32_t i = 0u; i < n; ++i) {
    dist[i] = UCS_INF;
    settled[i] = 0u;
  }
  dist[src] = 0u;
  for (uint32_t step = 0u; step < n; ++step) {
    uint32_t u = UCS_INF;
    for (uint32_t i = 0u; i < n; ++i) {
      if (settled[i] == 0u && dist[i] != UCS_INF && (u == UCS_INF || dist[i] < dist[u])) {
        u = i;
      }
    }
    if (u == UCS_INF || u == dst) {
      break;
    }
    settled[u] = 1u;
    size_t row = (size_t)u * (size_t)n;
    for (uint32_t v = 0u; v < n; ++v) {
      uint32_t w = wmat[row + (size_t)v];
      if (w != UCS_INF && settled[v] == 0u && dist[u] + w < dist[v]) {
        dist[v] = dist[u] + w;
      }
    }
  }
  return dist[dst];
}

static uint32_t ucs_matrix_full_sssp(const uint32_t *wmat, uint32_t n, uint32_t src) {
  uint32_t dist[UCS_MAX_NODES];
  uint8_t settled[UCS_MAX_NODES];
  uint32_t sum = 0u;
  for (uint32_t i = 0u; i < n; ++i) {
    dist[i] = UCS_INF;
    settled[i] = 0u;
  }
  dist[src] = 0u;
  for (uint32_t step = 0u; step < n; ++step) {
    uint32_t u = UCS_INF;
    for (uint32_t i = 0u; i < n; ++i) {
      if (settled[i] == 0u && dist[i] != UCS_INF && (u == UCS_INF || dist[i] < dist[u])) {
        u = i;
      }
    }
    if (u == UCS_INF) {
      break;
    }
    settled[u] = 1u;
    sum += dist[u];
    size_t row = (size_t)u * (size_t)n;
    for (uint32_t v = 0u; v < n; ++v) {
      uint32_t w = wmat[row + (size_t)v];
      if (w != UCS_INF && settled[v] == 0u && dist[u] + w < dist[v]) {
        dist[v] = dist[u] + w;
      }
    }
  }
  return sum;
}

static uint32_t ucs_csr_linear(const struct ucs_csr *g, uint32_t src, uint32_t dst) {
  uint32_t dist[UCS_MAX_NODES];
  uint8_t settled[UCS_MAX_NODES];
  for (uint32_t i = 0u; i < g->count; ++i) {
    dist[i] = UCS_INF;
    settled[i] = 0u;
  }
  dist[src] = 0u;
  for (uint32_t step = 0u; step < g->count; ++step) {
    uint32_t u = UCS_INF;
    for (uint32_t i = 0u; i < g->count; ++i) {
      if (settled[i] == 0u && dist[i] != UCS_INF && (u == UCS_INF || dist[i] < dist[u])) {
        u = i;
      }
    }
    if (u == UCS_INF || u == dst) {
      break;
    }
    settled[u] = 1u;
    for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
      uint32_t v = g->edges[e];
      uint32_t nd = dist[u] + g->weights[e];
      if (nd < dist[v]) {
        dist[v] = nd;
      }
    }
  }
  return dist[dst];
}

static uint32_t ucs_csr_heap(const struct ucs_csr *g, uint32_t src, uint32_t dst) {
  uint32_t dist[UCS_MAX_NODES];
  struct ucs_heap_item heap[UCS_MAX_HEAP];
  uint32_t hsz = 0u;
  for (uint32_t i = 0u; i < g->count; ++i) {
    dist[i] = UCS_INF;
  }
  dist[src] = 0u;
  ucs_heap_push(heap, &hsz, src, 0u);
  while (hsz > 0u) {
    struct ucs_heap_item cur = ucs_heap_pop(heap, &hsz);
    if (cur.dist > dist[cur.node]) {
      continue;
    }
    if (cur.node == dst) {
      return cur.dist;
    }
    for (uint32_t e = g->offsets[cur.node]; e < g->offsets[cur.node + 1u]; ++e) {
      uint32_t v = g->edges[e];
      uint32_t nd = cur.dist + g->weights[e];
      if (nd < dist[v] && hsz < UCS_MAX_HEAP) {
        dist[v] = nd;
        ucs_heap_push(heap, &hsz, v, nd);
      }
    }
  }
  return UCS_INF;
}

static uint32_t ucs_csr_heap_full(const struct ucs_csr *g, uint32_t src) {
  uint32_t dist[UCS_MAX_NODES];
  struct ucs_heap_item heap[UCS_MAX_HEAP];
  uint32_t hsz = 0u, sum = 0u;
  for (uint32_t i = 0u; i < g->count; ++i) {
    dist[i] = UCS_INF;
  }
  dist[src] = 0u;
  ucs_heap_push(heap, &hsz, src, 0u);
  while (hsz > 0u) {
    struct ucs_heap_item cur = ucs_heap_pop(heap, &hsz);
    if (cur.dist > dist[cur.node]) {
      continue;
    }
    for (uint32_t e = g->offsets[cur.node]; e < g->offsets[cur.node + 1u]; ++e) {
      uint32_t v = g->edges[e];
      uint32_t nd = cur.dist + g->weights[e];
      if (nd < dist[v] && hsz < UCS_MAX_HEAP) {
        dist[v] = nd;
        ucs_heap_push(heap, &hsz, v, nd);
      }
    }
  }
  for (uint32_t i = 0u; i < g->count; ++i) {
    if (dist[i] != UCS_INF) {
      sum += dist[i];
    }
  }
  return sum;
}

static uint32_t ucs_csr_heap_parent(const struct ucs_csr *g, uint32_t src, uint32_t dst) {
  uint32_t dist[UCS_MAX_NODES], parent[UCS_MAX_NODES];
  struct ucs_heap_item heap[UCS_MAX_HEAP];
  uint32_t hsz = 0u;
  for (uint32_t i = 0u; i < g->count; ++i) {
    dist[i] = UCS_INF;
    parent[i] = UCS_INF;
  }
  dist[src] = 0u;
  parent[src] = src;
  ucs_heap_push(heap, &hsz, src, 0u);
  while (hsz > 0u) {
    struct ucs_heap_item cur = ucs_heap_pop(heap, &hsz);
    if (cur.dist > dist[cur.node]) {
      continue;
    }
    if (cur.node == dst) {
      break;
    }
    for (uint32_t e = g->offsets[cur.node]; e < g->offsets[cur.node + 1u]; ++e) {
      uint32_t v = g->edges[e];
      uint32_t nd = cur.dist + g->weights[e];
      if (nd < dist[v] && hsz < UCS_MAX_HEAP) {
        dist[v] = nd;
        parent[v] = cur.node;
        ucs_heap_push(heap, &hsz, v, nd);
      }
    }
  }
  if (parent[dst] == UCS_INF) {
    return 0u;
  }
  uint32_t acc = 0u;
  for (uint32_t cur = dst; cur != src; cur = parent[cur]) {
    acc += cur + dist[cur];
  }
  return acc;
}

static uint32_t ucs_csr_sorted_array(const struct ucs_csr *g, uint32_t src, uint32_t dst) {
  uint32_t dist[UCS_MAX_NODES];
  struct ucs_heap_item arr[UCS_MAX_HEAP];
  uint32_t sz = 0u;
  for (uint32_t i = 0u; i < g->count; ++i) {
    dist[i] = UCS_INF;
  }
  dist[src] = 0u;
  arr[sz].node = src;
  arr[sz++].dist = 0u;
  while (sz > 0u) {
    struct ucs_heap_item cur = arr[--sz];
    if (cur.dist > dist[cur.node]) {
      continue;
    }
    if (cur.node == dst) {
      return cur.dist;
    }
    for (uint32_t e = g->offsets[cur.node]; e < g->offsets[cur.node + 1u]; ++e) {
      uint32_t v = g->edges[e];
      uint32_t nd = cur.dist + g->weights[e];
      if (nd < dist[v] && sz < UCS_MAX_HEAP) {
        dist[v] = nd;
        uint32_t k = sz++;
        while (k > 0u && arr[k - 1u].dist < nd) {
          arr[k] = arr[k - 1u];
          --k;
        }
        arr[k].node = v;
        arr[k].dist = nd;
      }
    }
  }
  return UCS_INF;
}

static uint32_t ucs_csr_dial_buckets(const struct ucs_csr *g, uint32_t src, uint32_t dst) {
  uint32_t dist[UCS_MAX_NODES];
  uint32_t buckets[64u][16u];
  uint32_t bsz[64u];
  for (uint32_t i = 0u; i < 64u; ++i) {
    bsz[i] = 0u;
  }
  for (uint32_t i = 0u; i < g->count; ++i) {
    dist[i] = UCS_INF;
  }
  dist[src] = 0u;
  buckets[0][bsz[0]++] = src;
  uint32_t d = 0u, rem = 1u;
  while (rem > 0u) {
    uint32_t b = d & 63u;
    if (bsz[b] == 0u) {
      ++d;
      continue;
    }
    uint32_t u = buckets[b][--bsz[b]];
    --rem;
    if (dist[u] != d) {
      continue;
    }
    if (u == dst) {
      return d;
    }
    for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
      uint32_t v = g->edges[e];
      uint32_t nd = d + g->weights[e];
      if (nd < dist[v] && bsz[nd & 63u] < 16u) {
        dist[v] = nd;
        buckets[nd & 63u][bsz[nd & 63u]++] = v;
        ++rem;
      }
    }
  }
  return UCS_INF;
}

static uint32_t ucs_csr_ptr_walk(const struct ucs_csr *g, uint32_t src, uint32_t dst) {
  uint32_t dist[UCS_MAX_NODES];
  struct ucs_heap_item heap[UCS_MAX_HEAP];
  uint32_t hsz = 0u;
  for (uint32_t i = 0u; i < g->count; ++i) {
    dist[i] = UCS_INF;
  }
  dist[src] = 0u;
  ucs_heap_push(heap, &hsz, src, 0u);
  while (hsz > 0u) {
    struct ucs_heap_item cur = ucs_heap_pop(heap, &hsz);
    if (cur.dist > dist[cur.node]) {
      continue;
    }
    if (cur.node == dst) {
      return cur.dist;
    }
    const uint32_t *ep = g->edges + g->offsets[cur.node];
    const uint32_t *wp = g->weights + g->offsets[cur.node];
    const uint32_t *end = g->edges + g->offsets[cur.node + 1u];
    while (ep < end) {
      uint32_t v = *ep++;
      uint32_t nd = cur.dist + *wp++;
      if (nd < dist[v] && hsz < UCS_MAX_HEAP) {
        dist[v] = nd;
        ucs_heap_push(heap, &hsz, v, nd);
      }
    }
  }
  return UCS_INF;
}

static uint32_t ucs_csr_bitset_closed(const struct ucs_csr *g, uint32_t src, uint32_t dst) {
  uint32_t dist[UCS_MAX_NODES];
  uint64_t closed = 0ull;
  for (uint32_t i = 0u; i < g->count; ++i) {
    dist[i] = UCS_INF;
  }
  dist[src] = 0u;
  for (uint32_t step = 0u; step < g->count; ++step) {
    uint32_t u = UCS_INF;
    for (uint32_t i = 0u; i < g->count; ++i) {
      if ((closed & (1ull << i)) == 0ull && dist[i] != UCS_INF && (u == UCS_INF || dist[i] < dist[u])) {
        u = i;
      }
    }
    if (u == UCS_INF || u == dst) {
      break;
    }
    closed |= (1ull << u);
    for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
      uint32_t v = g->edges[e];
      uint32_t nd = dist[u] + g->weights[e];
      if (nd < dist[v]) {
        dist[v] = nd;
      }
    }
  }
  return dist[dst];
}

static uint32_t ucs_csr_count_min_paths(const struct ucs_csr *g, uint32_t src, uint32_t dst) {
  uint32_t dist[UCS_MAX_NODES], ways[UCS_MAX_NODES];
  struct ucs_heap_item heap[UCS_MAX_HEAP];
  uint32_t hsz = 0u;
  for (uint32_t i = 0u; i < g->count; ++i) {
    dist[i] = UCS_INF;
    ways[i] = 0u;
  }
  dist[src] = 0u;
  ways[src] = 1u;
  ucs_heap_push(heap, &hsz, src, 0u);
  while (hsz > 0u) {
    struct ucs_heap_item cur = ucs_heap_pop(heap, &hsz);
    if (cur.dist > dist[cur.node]) {
      continue;
    }
    for (uint32_t e = g->offsets[cur.node]; e < g->offsets[cur.node + 1u]; ++e) {
      uint32_t v = g->edges[e];
      uint32_t nd = cur.dist + g->weights[e];
      if (nd < dist[v] && hsz < UCS_MAX_HEAP) {
        dist[v] = nd;
        ways[v] = ways[cur.node];
        ucs_heap_push(heap, &hsz, v, nd);
      } else if (nd == dist[v]) {
        ways[v] += ways[cur.node];
      }
    }
  }
  return ways[dst];
}

static uint32_t ucs_csr_bottleneck(const struct ucs_csr *g, uint32_t src, uint32_t dst) {
  uint32_t best[UCS_MAX_NODES];
  struct ucs_heap_item heap[UCS_MAX_HEAP];
  uint32_t hsz = 0u;
  for (uint32_t i = 0u; i < g->count; ++i) {
    best[i] = UCS_INF;
  }
  best[src] = 0u;
  ucs_heap_push(heap, &hsz, src, 0u);
  while (hsz > 0u) {
    struct ucs_heap_item cur = ucs_heap_pop(heap, &hsz);
    if (cur.dist > best[cur.node]) {
      continue;
    }
    if (cur.node == dst) {
      return cur.dist;
    }
    for (uint32_t e = g->offsets[cur.node]; e < g->offsets[cur.node + 1u]; ++e) {
      uint32_t v = g->edges[e];
      uint32_t w = g->weights[e];
      uint32_t cand = cur.dist > w ? cur.dist : w;
      if (cand < best[v] && hsz < UCS_MAX_HEAP) {
        best[v] = cand;
        ucs_heap_push(heap, &hsz, v, cand);
      }
    }
  }
  return UCS_INF;
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc ^ ((argc > 0 && argv != NULL && argv[0] != NULL) ? (uint32_t)(unsigned char)argv[0][0] : 0u);
  const uint32_t n = 16u;
  uint32_t wmat[16u * 16u];
  uint32_t offsets[17u], edges[64u], weights[64u];
  uint32_t ecnt = 0u;

  for (uint32_t i = 0u; i < n * n; ++i) {
    wmat[i] = UCS_INF;
  }
  for (uint32_t u = 0u; u < n; ++u) {
    offsets[u] = ecnt;
    uint32_t v1 = (u + 1u) % n;
    uint32_t v2 = (u + 3u + (seed & 1u)) % n;
    uint32_t v3 = (u + 5u) % n;
    uint32_t nbrs[3] = {v1, v2, v3};
    for (uint32_t k = 0u; k < 3u; ++k) {
      uint32_t v = nbrs[k];
      if (v != u && wmat[(size_t)u * n + v] == UCS_INF) {
        uint32_t w = 1u + ((u * 3u + k + seed) & 7u);
        wmat[(size_t)u * n + v] = w;
        edges[ecnt] = v;
        weights[ecnt++] = w;
      }
    }
  }
  offsets[n] = ecnt;

  struct ucs_csr g_csr = {offsets, edges, weights, n};
  uint32_t src = seed & 3u;
  uint32_t dst = 12u | (seed & 3u);

  uint32_t acc = 0u;
  acc ^= ucs_matrix_linear(wmat, n, src, dst);
  acc ^= ucs_matrix_full_sssp(wmat, n, src);
  acc ^= ucs_csr_linear(&g_csr, src, dst);
  acc ^= ucs_csr_heap(&g_csr, src, dst) << 1u;
  acc ^= ucs_csr_heap_full(&g_csr, src);
  acc ^= ucs_csr_heap_parent(&g_csr, src, dst);
  acc ^= ucs_csr_sorted_array(&g_csr, src, dst);
  acc ^= ucs_csr_dial_buckets(&g_csr, src, dst);
  acc ^= ucs_csr_ptr_walk(&g_csr, src, dst);
  acc ^= ucs_csr_bitset_closed(&g_csr, src, dst);
  acc ^= ucs_csr_count_min_paths(&g_csr, src, dst);
  acc ^= ucs_csr_bottleneck(&g_csr, src, dst);
  acc ^= (argc > 0 && argv != NULL && argv[0] != NULL && argv[0][0] == 0) ? 1u : 0u;
  return (int)(acc & 0x7fu);
}
