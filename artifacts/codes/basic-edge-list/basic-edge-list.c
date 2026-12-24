#include <stddef.h>
#include <stdint.h>

#define EL_MAX_NODES 32u
#define EL_MAX_EDGES 64u
#define EL_INF UINT32_MAX

struct edge_aos {
  uint32_t src;
  uint32_t dst;
  uint32_t weight;
};

struct edge_soa {
  const uint32_t *src;
  const uint32_t *dst;
  const uint32_t *weight;
  uint32_t count;
};

/* Contrasts AoS vs SoA edge lists, linear vs binary lookup, sorting, deduplication, and CSR conversion. */

static uint32_t edgelist_has_edge_aos(const struct edge_aos *edges, uint32_t m, uint32_t u,
                                      uint32_t v) {
  for (uint32_t i = 0u; i < m; ++i) {
    if (edges[i].src == u && edges[i].dst == v) {
      return 1u;
    }
  }
  return 0u;
}

static uint32_t edgelist_has_edge_soa(const struct edge_soa *g, uint32_t u, uint32_t v) {
  for (uint32_t i = 0u; i < g->count; ++i) {
    if (g->src[i] == u && g->dst[i] == v) {
      return 1u;
    }
  }
  return 0u;
}

static uint32_t edgelist_total_weight_aos(const struct edge_aos *edges, uint32_t m) {
  uint32_t sum = 0u;
  for (uint32_t i = 0u; i < m; ++i) {
    sum += edges[i].weight;
  }
  return sum;
}

static uint32_t edgelist_total_weight_soa(const struct edge_soa *g) {
  uint32_t sum = 0u;
  for (uint32_t i = 0u; i < g->count; ++i) {
    sum += g->weight[i];
  }
  return sum;
}

static uint32_t edgelist_degree_undirected(const struct edge_aos *edges, uint32_t m, uint32_t n,
                                           uint32_t *deg) {
  uint32_t max_deg = 0u;
  for (uint32_t i = 0u; i < n; ++i) {
    deg[i] = 0u;
  }
  for (uint32_t i = 0u; i < m; ++i) {
    uint32_t u = edges[i].src;
    uint32_t v = edges[i].dst;
    if (u < n) {
      deg[u] += 1u;
      if (deg[u] > max_deg) {
        max_deg = deg[u];
      }
    }
    if (v < n) {
      deg[v] += 1u;
      if (deg[v] > max_deg) {
        max_deg = deg[v];
      }
    }
  }
  return max_deg;
}

static uint32_t edgelist_find_min_weight(const struct edge_aos *edges, uint32_t m) {
  uint32_t best_w = EL_INF;
  uint32_t best_i = 0u;
  for (uint32_t i = 0u; i < m; ++i) {
    if (edges[i].weight < best_w) {
      best_w = edges[i].weight;
      best_i = i;
    }
  }
  return best_w == EL_INF ? 0u : best_w + best_i;
}

static uint32_t edgelist_sort_by_src_dst(struct edge_aos *edges, uint32_t m) {
  uint32_t swaps = 0u;
  for (uint32_t i = 1u; i < m; ++i) {
    struct edge_aos key = edges[i];
    uint32_t j = i;
    while (j > 0u &&
           (edges[j - 1u].src > key.src ||
            (edges[j - 1u].src == key.src && edges[j - 1u].dst > key.dst))) {
      edges[j] = edges[j - 1u];
      --j;
      ++swaps;
    }
    edges[j] = key;
  }
  return swaps;
}

static uint32_t edgelist_binary_search(const struct edge_aos *edges, uint32_t m, uint32_t u,
                                       uint32_t v) {
  uint32_t lo = 0u;
  uint32_t hi = m;
  while (lo < hi) {
    uint32_t mid = lo + (hi - lo) / 2u;
    if (edges[mid].src < u || (edges[mid].src == u && edges[mid].dst < v)) {
      lo = mid + 1u;
    } else if (edges[mid].src > u || edges[mid].dst > v) {
      hi = mid;
    } else {
      return edges[mid].weight;
    }
  }
  return 0u;
}

static uint32_t edgelist_dedup_sorted(struct edge_aos *edges, uint32_t m) {
  if (m == 0u) {
    return 0u;
  }
  uint32_t out = 0u;
  for (uint32_t i = 1u; i < m; ++i) {
    if (edges[i].src == edges[out].src && edges[i].dst == edges[out].dst) {
      if (edges[i].weight < edges[out].weight) {
        edges[out].weight = edges[i].weight;
      }
    } else {
      edges[++out] = edges[i];
    }
  }
  return out + 1u;
}

static uint32_t edgelist_reverse_direction(struct edge_aos *edges, uint32_t m) {
  uint32_t checksum = 0u;
  for (uint32_t i = 0u; i < m; ++i) {
    uint32_t tmp = edges[i].src;
    edges[i].src = edges[i].dst;
    edges[i].dst = tmp;
    checksum += edges[i].src ^ (edges[i].dst << 1u);
  }
  return checksum;
}

static uint32_t edgelist_filter_min_weight(const struct edge_aos *edges, uint32_t m,
                                           uint32_t threshold, struct edge_aos *out) {
  uint32_t kept = 0u;
  for (uint32_t i = 0u; i < m; ++i) {
    if (edges[i].weight >= threshold) {
      out[kept++] = edges[i];
    }
  }
  return kept;
}

static uint32_t edgelist_build_row_offsets(const struct edge_aos *sorted, uint32_t m, uint32_t n,
                                           uint32_t *offsets) {
  for (uint32_t i = 0u; i <= n; ++i) {
    offsets[i] = 0u;
  }
  for (uint32_t i = 0u; i < m; ++i) {
    if (sorted[i].src < n) {
      offsets[sorted[i].src + 1u] += 1u;
    }
  }
  for (uint32_t i = 0u; i < n; ++i) {
    offsets[i + 1u] += offsets[i];
  }
  return offsets[n];
}

int main(int argc, char **argv) {
  const uint32_t n = 16u;
  const uint32_t m = 48u;
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  struct edge_aos edges[EL_MAX_EDGES];
  struct edge_aos filtered[EL_MAX_EDGES];
  uint32_t src_soa[EL_MAX_EDGES];
  uint32_t dst_soa[EL_MAX_EDGES];
  uint32_t wt_soa[EL_MAX_EDGES];
  uint32_t deg[EL_MAX_NODES];
  uint32_t offsets[EL_MAX_NODES + 1u];

  for (uint32_t i = 0u; i < m; ++i) {
    uint32_t u = (i * 7u + seed) % n;
    uint32_t v = (u + 1u + (i % 5u)) % n;
    uint32_t w = (i * 11u + seed) % 23u + 1u;
    edges[i].src = u;
    edges[i].dst = v;
    edges[i].weight = w;
    src_soa[i] = u;
    dst_soa[i] = v;
    wt_soa[i] = w;
  }

  struct edge_soa soa;
  soa.src = src_soa;
  soa.dst = dst_soa;
  soa.weight = wt_soa;
  soa.count = m;

  uint32_t u0 = edges[seed % m].src;
  uint32_t v0 = edges[seed % m].dst;
  uint32_t acc = 0u;

  acc += edgelist_has_edge_aos(edges, m, u0, v0);
  acc += edgelist_has_edge_soa(&soa, u0, v0);
  acc += edgelist_total_weight_aos(edges, m);
  acc += edgelist_total_weight_soa(&soa);
  acc += edgelist_degree_undirected(edges, m, n, deg);
  acc += edgelist_find_min_weight(edges, m);
  acc += edgelist_sort_by_src_dst(edges, m);
  acc += edgelist_binary_search(edges, m, u0, v0);
  uint32_t uniq = edgelist_dedup_sorted(edges, m);
  acc += uniq;
  acc += edgelist_build_row_offsets(edges, uniq, n, offsets);
  acc += edgelist_filter_min_weight(edges, uniq, 10u, filtered);
  acc += edgelist_reverse_direction(filtered, uniq > 0u ? (uniq & 7u) : 0u);

  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
