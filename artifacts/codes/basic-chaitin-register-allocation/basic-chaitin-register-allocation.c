#include <stddef.h>
#include <stdint.h>

struct color_result {
  uint8_t color[32];
  uint32_t spill_mask;
  size_t spill_count;
};

// Contrast: degree (popcount/matrix), simplify (first/min-deg), spill (max-deg/cost-ratio), strict vs Briggs optimistic, select (lowest/biased), coalesce, verify.
size_t live_build_interference(const uint32_t *live_sets, size_t n_points,
                               size_t n_vars, uint32_t *adj) {
  for (size_t v = 0; v < n_vars; ++v)
    adj[v] = 0;
  for (size_t p = 0; p < n_points; ++p) {
    uint32_t live = live_sets[p];
    for (size_t u = 0; u < n_vars; ++u) {
      if (((live >> u) & 1u) != 0u)
        adj[u] |= live & ~(1u << u);
    }
  }
  size_t edges = 0;
  for (size_t u = 0; u < n_vars; ++u) {
    for (size_t v = u + 1u; v < n_vars; ++v) {
      if (((adj[u] >> v) & 1u) != 0u)
        ++edges;
    }
  }
  return edges;
}

size_t graph_degree_popcount(uint32_t mask) {
  size_t count = 0;
  while (mask != 0u) {
    mask &= mask - 1u;
    ++count;
  }
  return count;
}

size_t graph_degree_flat_row(const uint8_t *adj_mat, size_t v, size_t n_vars,
                             uint32_t active) {
  size_t deg = 0;
  const uint8_t *row = adj_mat + v * n_vars;
  for (size_t u = 0; u < n_vars; ++u) {
    if (((active >> u) & 1u) != 0u && row[u] != 0u)
      ++deg;
  }
  return deg;
}

uint8_t simplify_first_low_degree(const uint32_t *adj, size_t n_vars,
                                  uint32_t active, size_t k) {
  for (uint8_t v = 0; v < (uint8_t)n_vars; ++v) {
    if (((active >> v) & 1u) == 0u)
      continue;
    if (graph_degree_popcount(adj[v] & active) < k)
      return v;
  }
  return 0xffu;
}

uint8_t simplify_min_degree(const uint32_t *adj, size_t n_vars, uint32_t active,
                            size_t k) {
  uint8_t best = 0xffu;
  size_t best_deg = k;
  for (uint8_t v = 0; v < (uint8_t)n_vars; ++v) {
    if (((active >> v) & 1u) == 0u)
      continue;
    size_t deg = graph_degree_popcount(adj[v] & active);
    if (deg < best_deg) {
      best_deg = deg;
      best = v;
    }
  }
  return best;
}

uint8_t spill_pick_max_degree(const uint32_t *adj, size_t n_vars,
                              uint32_t active) {
  uint8_t best = 0xffu;
  size_t best_deg = 0;
  for (uint8_t v = 0; v < (uint8_t)n_vars; ++v) {
    if (((active >> v) & 1u) == 0u)
      continue;
    size_t deg = graph_degree_popcount(adj[v] & active);
    if (best == 0xffu || deg > best_deg) {
      best_deg = deg;
      best = v;
    }
  }
  return best;
}

uint8_t spill_pick_min_cost_deg(const uint32_t *adj, const uint32_t *cost,
                                size_t n_vars, uint32_t active) {
  uint8_t best = 0xffu;
  uint64_t best_cost = 0;
  uint64_t best_deg = 1;
  for (uint8_t v = 0; v < (uint8_t)n_vars; ++v) {
    if (((active >> v) & 1u) == 0u)
      continue;
    uint64_t deg = (uint64_t)graph_degree_popcount(adj[v] & active);
    if (deg == 0u)
      deg = 1u;
    uint64_t c = (uint64_t)cost[v];
    // Compare cost[v]/deg[v] < best_cost/best_deg without division or floats.
    if (best == 0xffu || c * best_deg < best_cost * deg) {
      best = v;
      best_cost = c;
      best_deg = deg;
    }
  }
  return best;
}

uint8_t select_lowest_color(uint32_t used_mask, size_t k) {
  uint32_t avail = ~used_mask;
  for (uint8_t c = 0; c < (uint8_t)k; ++c) {
    if (((avail >> c) & 1u) != 0u)
      return c;
  }
  return 0xffu;
}

uint8_t select_biased_color(uint32_t used_mask, uint8_t pref_color, size_t k) {
  if (pref_color < (uint8_t)k && ((used_mask >> pref_color) & 1u) == 0u)
    return pref_color;
  return select_lowest_color(used_mask, k);
}

struct color_result chaitin_color_strict(const uint32_t *adj,
                                         const uint32_t *cost, size_t n_vars,
                                         size_t k) {
  struct color_result res;
  for (size_t i = 0; i < 32u; ++i)
    res.color[i] = 0xffu;
  res.spill_mask = 0;
  res.spill_count = 0;
  uint32_t active = (1u << n_vars) - 1u;
  uint8_t stack[32];
  size_t top = 0;
  while (active != 0u) {
    uint8_t v = simplify_first_low_degree(adj, n_vars, active, k);
    if (v != 0xffu) {
      stack[top++] = v;
    } else {
      v = spill_pick_min_cost_deg(adj, cost, n_vars, active);
      res.spill_mask |= 1u << v;
      ++res.spill_count;
    }
    active &= ~(1u << v);
  }
  while (top > 0) {
    uint8_t v = stack[--top];
    uint32_t used = 0;
    for (size_t u = 0; u < n_vars; ++u) {
      if (((adj[v] >> u) & 1u) != 0u && res.color[u] < (uint8_t)k)
        used |= 1u << res.color[u];
    }
    res.color[v] = select_lowest_color(used, k);
  }
  return res;
}

struct color_result briggs_optimistic_color(const uint32_t *adj,
                                            const uint32_t *cost,
                                            const uint8_t *move_hint,
                                            size_t n_vars, size_t k) {
  struct color_result res;
  for (size_t i = 0; i < 32u; ++i)
    res.color[i] = 0xffu;
  res.spill_mask = 0;
  res.spill_count = 0;
  uint32_t active = (1u << n_vars) - 1u;
  uint8_t stack[32];
  size_t top = 0;
  while (active != 0u) {
    uint8_t v = simplify_min_degree(adj, n_vars, active, k);
    if (v == 0xffu)
      v = spill_pick_min_cost_deg(adj, cost, n_vars, active);
    stack[top++] = v;
    active &= ~(1u << v);
  }
  while (top > 0) {
    uint8_t v = stack[--top];
    uint32_t used = 0;
    for (size_t u = 0; u < n_vars; ++u) {
      if (((adj[v] >> u) & 1u) != 0u && res.color[u] < (uint8_t)k)
        used |= 1u << res.color[u];
    }
    uint8_t pref =
        move_hint[v] < (uint8_t)n_vars ? res.color[move_hint[v]] : 0xffu;
    uint8_t c = select_biased_color(used, pref, k);
    res.color[v] = c;
    if (c == 0xffu) {
      res.spill_mask |= 1u << v;
      ++res.spill_count;
    }
  }
  return res;
}

uint32_t coalesce_briggs_safe(const uint32_t *adj, size_t n_vars, uint8_t u,
                              uint8_t v, size_t k) {
  if (((adj[u] >> v) & 1u) != 0u)
    return 0u;
  uint32_t combined = (adj[u] | adj[v]) & ~(1u << u) & ~(1u << v);
  size_t high = 0;
  for (size_t w = 0; w < n_vars; ++w) {
    if (((combined >> w) & 1u) != 0u && graph_degree_popcount(adj[w]) >= k)
      ++high;
  }
  return high < k ? 1u : 0u;
}

uint32_t verify_coloring_checksum(const uint32_t *adj, const uint8_t *color,
                                  size_t n_vars, size_t k) {
  uint32_t conflicts = 0;
  uint32_t hash = 0;
  for (size_t u = 0; u < n_vars; ++u) {
    hash = hash * 31u + (uint32_t)(color[u] & 0x1fu);
    if (color[u] >= (uint8_t)k)
      continue;
    for (size_t v = u + 1u; v < n_vars; ++v) {
      if (((adj[u] >> v) & 1u) != 0u && color[u] == color[v])
        ++conflicts;
    }
  }
  return (conflicts << 20u) ^ hash;
}

int main(int argc, char **argv) {
  const size_t n_vars = 12;
  const size_t n_points = 16;
  const size_t k = 4;
  uint32_t seed = (uint32_t)(argc > 0 ? argc : 1) + (uint8_t)argv[0][0];

  uint32_t live_sets[16];
  uint32_t cost[12];
  uint8_t move_hint[12];
  for (size_t p = 0; p < n_points; ++p) {
    uint32_t m = 0;
    for (size_t j = 0; j < 5u; ++j)
      m |= 1u << ((seed + p * 3u + j * 2u) % n_vars);
    live_sets[p] = m;
  }
  for (size_t v = 0; v < n_vars; ++v) {
    cost[v] = (uint32_t)(1u + ((seed + v * 7u) % 13u));
    move_hint[v] = (uint8_t)((v + 1u + (seed & 1u)) % n_vars);
  }

  uint32_t adj[12];
  size_t n_edges = live_build_interference(live_sets, n_points, n_vars, adj);
  uint8_t adj_mat[12 * 12];
  for (size_t u = 0; u < n_vars; ++u) {
    for (size_t v = 0; v < n_vars; ++v)
      adj_mat[u * n_vars + v] = (uint8_t)((adj[u] >> v) & 1u);
  }

  struct color_result r_strict = chaitin_color_strict(adj, cost, n_vars, k);
  struct color_result r_briggs =
      briggs_optimistic_color(adj, cost, move_hint, n_vars, k);

  uint32_t all = (1u << n_vars) - 1u;
  uint32_t acc = (uint32_t)n_edges;
  acc ^= (uint32_t)graph_degree_flat_row(adj_mat, seed % n_vars, n_vars, all);
  acc += spill_pick_max_degree(adj, n_vars, all);
  acc ^= coalesce_briggs_safe(adj, n_vars, 0u, (uint8_t)(1u + (seed & 3u)), k);
  acc += (uint32_t)r_strict.spill_count + (uint32_t)r_briggs.spill_count;
  acc ^= r_strict.spill_mask ^ r_briggs.spill_mask;
  acc += verify_coloring_checksum(adj, r_strict.color, n_vars, k);
  acc ^= verify_coloring_checksum(adj, r_briggs.color, n_vars, k);
  return (int)((acc + (uint32_t)(argv[0][0] == 0)) & 0x7fu);
}
