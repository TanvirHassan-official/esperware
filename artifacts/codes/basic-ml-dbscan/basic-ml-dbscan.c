#include <stddef.h>
#include <stdint.h>

struct point2d {
  int32_t x;
  int32_t y;
};

struct dsu {
  uint8_t parent[48];
  uint8_t rank[48];
};

// Contrast: L2/L1/Chebyshev/SoA range queries, bitset adjacency, BFS/stack-DFS/rec-DFS/union-find expansion.
uint32_t popcount_u64(uint64_t mask) {
  uint32_t count = 0;
  while (mask != 0u) {
    mask &= mask - 1u;
    ++count;
  }
  return count;
}

size_t region_query_l2_aos(const struct point2d *points, size_t count,
                           size_t center, int64_t eps_sq, uint8_t *neighbors) {
  size_t found = 0;
  int64_t cx = points[center].x;
  int64_t cy = points[center].y;
  for (size_t i = 0; i < count; ++i) {
    int64_t dx = (int64_t)points[i].x - cx;
    int64_t dy = (int64_t)points[i].y - cy;
    if (dx * dx + dy * dy <= eps_sq)
      neighbors[found++] = (uint8_t)i;
  }
  return found;
}

size_t region_query_l1_aos(const struct point2d *points, size_t count,
                           size_t center, int64_t eps, uint8_t *neighbors) {
  size_t found = 0;
  int64_t cx = points[center].x;
  int64_t cy = points[center].y;
  for (size_t i = 0; i < count; ++i) {
    int64_t dx = (int64_t)points[i].x - cx;
    int64_t dy = (int64_t)points[i].y - cy;
    int64_t dist = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
    if (dist <= eps)
      neighbors[found++] = (uint8_t)i;
  }
  return found;
}

size_t region_query_chebyshev(const struct point2d *points, size_t count,
                              size_t center, int64_t eps, uint8_t *neighbors) {
  size_t found = 0;
  int64_t cx = points[center].x;
  int64_t cy = points[center].y;
  for (size_t i = 0; i < count; ++i) {
    int64_t dx = (int64_t)points[i].x - cx;
    int64_t dy = (int64_t)points[i].y - cy;
    int64_t ax = dx < 0 ? -dx : dx;
    int64_t ay = dy < 0 ? -dy : dy;
    if ((ax > ay ? ax : ay) <= eps)
      neighbors[found++] = (uint8_t)i;
  }
  return found;
}

size_t region_query_soa_l2(const int32_t *xs, const int32_t *ys, size_t count,
                           size_t center, int64_t eps_sq, uint8_t *neighbors) {
  size_t found = 0;
  int64_t cx = xs[center];
  int64_t cy = ys[center];
  for (size_t i = 0; i < count; ++i) {
    int64_t dx = (int64_t)xs[i] - cx;
    int64_t dy = (int64_t)ys[i] - cy;
    if (dx * dx + dy * dy <= eps_sq)
      neighbors[found++] = (uint8_t)i;
  }
  return found;
}

size_t build_adj_bitsets(const struct point2d *points, size_t count,
                         int64_t eps_sq, uint64_t *adj) {
  size_t edges = 0;
  for (size_t i = 0; i < count; ++i) {
    uint64_t mask = 0;
    for (size_t j = 0; j < count; ++j) {
      int64_t dx = (int64_t)points[i].x - (int64_t)points[j].x;
      int64_t dy = (int64_t)points[i].y - (int64_t)points[j].y;
      if (dx * dx + dy * dy <= eps_sq)
        mask |= (uint64_t)1u << j;
    }
    adj[i] = mask;
    edges += popcount_u64(mask);
  }
  return edges;
}

size_t expand_cluster_bfs(const struct point2d *points, size_t count,
                          size_t start, int64_t eps_sq, size_t min_pts,
                          int8_t *labels, int8_t cluster_id) {
  uint8_t queue[48];
  uint8_t neighbors[48];
  size_t head = 0, tail = 0, size = 1;
  labels[start] = cluster_id;
  queue[tail++] = (uint8_t)start;
  while (head < tail) {
    size_t current = queue[head++];
    size_t n = region_query_l2_aos(points, count, current, eps_sq, neighbors);
    if (n < min_pts)
      continue;
    for (size_t j = 0; j < n; ++j) {
      size_t idx = neighbors[j];
      if (labels[idx] == -1) {
        labels[idx] = cluster_id;
        queue[tail++] = (uint8_t)idx;
        ++size;
      } else if (labels[idx] == 0) {
        labels[idx] = cluster_id;
        ++size;
      }
    }
  }
  return size;
}

size_t expand_cluster_stack_dfs(const struct point2d *points, size_t count,
                                size_t start, int64_t eps, size_t min_pts,
                                int8_t *labels, int8_t cluster_id) {
  uint8_t stack[48];
  uint8_t neighbors[48];
  size_t top = 0, size = 1;
  labels[start] = cluster_id;
  stack[top++] = (uint8_t)start;
  while (top > 0) {
    size_t current = stack[--top];
    size_t n = region_query_l1_aos(points, count, current, eps, neighbors);
    if (n < min_pts)
      continue;
    for (size_t j = 0; j < n; ++j) {
      size_t idx = neighbors[j];
      if (labels[idx] == -1) {
        labels[idx] = cluster_id;
        stack[top++] = (uint8_t)idx;
        ++size;
      } else if (labels[idx] == 0) {
        labels[idx] = cluster_id;
        ++size;
      }
    }
  }
  return size;
}

size_t expand_cluster_rec_dfs(const struct point2d *points, size_t count,
                              size_t current, int64_t eps, size_t min_pts,
                              int8_t *labels, int8_t cluster_id) {
  uint8_t neighbors[48];
  labels[current] = cluster_id;
  size_t size = 1;
  size_t n = region_query_chebyshev(points, count, current, eps, neighbors);
  if (n < min_pts)
    return size;
  for (size_t j = 0; j < n; ++j) {
    size_t idx = neighbors[j];
    if (labels[idx] == -1)
      size += expand_cluster_rec_dfs(points, count, idx, eps, min_pts, labels,
                                     cluster_id);
    else if (labels[idx] == 0) {
      labels[idx] = cluster_id;
      ++size;
    }
  }
  return size;
}

size_t expand_cluster_bitset(const uint64_t *adj, size_t count, size_t start,
                             size_t min_pts, int8_t *labels,
                             int8_t cluster_id) {
  uint64_t frontier = (uint64_t)1u << start;
  uint64_t visited = frontier;
  labels[start] = cluster_id;
  size_t size = 1;
  while (frontier != 0u) {
    uint64_t next = 0;
    for (size_t i = 0; i < count; ++i) {
      if ((frontier & ((uint64_t)1u << i)) == 0u)
        continue;
      if (popcount_u64(adj[i]) < min_pts)
        continue;
      uint64_t fresh = adj[i] & ~visited;
      next |= fresh;
      visited |= fresh;
    }
    for (size_t j = 0; j < count; ++j) {
      if (next & ((uint64_t)1u << j)) {
        if (labels[j] <= 0) {
          labels[j] = cluster_id;
          ++size;
        }
      }
    }
    frontier = next;
  }
  return size;
}

uint8_t dsu_find_compress(struct dsu *d, uint8_t x) {
  if (d->parent[x] != x)
    d->parent[x] = dsu_find_compress(d, d->parent[x]);
  return d->parent[x];
}

size_t dbscan_union_find(const uint64_t *adj, size_t count, size_t min_pts,
                         int8_t *labels) {
  struct dsu d;
  uint8_t is_core[48];
  for (size_t i = 0; i < count; ++i) {
    d.parent[i] = (uint8_t)i;
    d.rank[i] = 0;
    is_core[i] = (uint8_t)(popcount_u64(adj[i]) >= min_pts);
    labels[i] = 0;
  }
  for (size_t i = 0; i < count; ++i) {
    if (!is_core[i])
      continue;
    for (size_t j = i + 1; j < count; ++j) {
      if (!is_core[j] || (adj[i] & ((uint64_t)1u << j)) == 0u)
        continue;
      uint8_t ri = dsu_find_compress(&d, (uint8_t)i);
      uint8_t rj = dsu_find_compress(&d, (uint8_t)j);
      if (ri == rj)
        continue;
      if (d.rank[ri] < d.rank[rj])
        d.parent[ri] = rj;
      else if (d.rank[ri] > d.rank[rj])
        d.parent[rj] = ri;
      else {
        d.parent[rj] = ri;
        ++d.rank[ri];
      }
    }
  }
  int8_t root_to_id[48] = {0};
  size_t clusters = 0;
  for (size_t i = 0; i < count; ++i) {
    if (!is_core[i])
      continue;
    uint8_t r = dsu_find_compress(&d, (uint8_t)i);
    if (root_to_id[r] == 0)
      root_to_id[r] = (int8_t)(++clusters);
    labels[i] = root_to_id[r];
  }
  return clusters;
}

int main(int argc, char **argv) {
  struct point2d points[48];
  int32_t xs[48];
  int32_t ys[48];
  uint64_t adj[48];
  int8_t l_bfs[48], l_stk[48], l_rec[48], l_bit[48], l_uf[48];
  uint8_t probe[48];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < 48; ++i) {
    seed = seed * 1664525u + 1013904223u;
    int32_t px = (int32_t)((i % 3) * 40) - 40 + (int32_t)((seed >> 16) & 0x1fu) - 16;
    seed = seed * 1664525u + 1013904223u;
    int32_t py = (int32_t)((i / 16) * 30) - 30 + (int32_t)((seed >> 16) & 0x1fu) - 16;
    points[i].x = px;
    points[i].y = py;
    xs[i] = px;
    ys[i] = py;
    l_bfs[i] = l_stk[i] = l_rec[i] = l_bit[i] = -1;
    l_uf[i] = 0;
  }

  size_t edges = build_adj_bitsets(points, 48, 225, adj);
  uint32_t digest = (uint32_t)edges;
  digest = digest * 31u +
           (uint32_t)region_query_soa_l2(xs, ys, 48, (size_t)argc % 48, 225, probe);

  int8_t id_bfs = 0, id_stk = 0, id_rec = 0, id_bit = 0;
  for (size_t i = 0; i < 48; ++i) {
    if (l_bfs[i] == -1 && region_query_l2_aos(points, 48, i, 225, probe) >= 3)
      digest = digest * 31u +
               (uint32_t)expand_cluster_bfs(points, 48, i, 225, 3, l_bfs, ++id_bfs);
    if (l_stk[i] == -1 && region_query_l1_aos(points, 48, i, 18, probe) >= 3)
      digest = digest * 31u +
               (uint32_t)expand_cluster_stack_dfs(points, 48, i, 18, 3, l_stk, ++id_stk);
    if (l_rec[i] == -1 && region_query_chebyshev(points, 48, i, 14, probe) >= 3)
      digest = digest * 31u +
               (uint32_t)expand_cluster_rec_dfs(points, 48, i, 14, 3, l_rec, ++id_rec);
    if (l_bit[i] == -1 && popcount_u64(adj[i]) >= 3)
      digest = digest * 31u +
               (uint32_t)expand_cluster_bitset(adj, 48, i, 3, l_bit, ++id_bit);
  }
  digest = digest * 31u + (uint32_t)dbscan_union_find(adj, 48, 3, l_uf);
  for (size_t i = 0; i < 48; ++i)
    digest = digest * 31u + (uint32_t)(uint8_t)l_bfs[i] +
             (uint32_t)(uint8_t)l_stk[i] + (uint32_t)(uint8_t)l_rec[i] +
             (uint32_t)(uint8_t)l_bit[i] + (uint32_t)(uint8_t)l_uf[i];
  return (int)(digest & 0x7fu) + (argv[0][0] == 0);
}
