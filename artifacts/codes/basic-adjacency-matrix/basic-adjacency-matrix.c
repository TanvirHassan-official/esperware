#include <stddef.h>
#include <stdint.h>

#define ADJMAT_MAX_N 64u
#define ADJMAT_INF UINT32_MAX

/* Contrasts byte, bitpacked, weighted, symmetric, and transposed adjacency matrix lowerings. */

static uint8_t adjmat_has_edge_byte(const uint8_t *mat, uint32_t n, uint32_t u, uint32_t v) {
  return mat[(size_t)u * (size_t)n + (size_t)v] != 0u ? 1u : 0u;
}

static uint32_t adjmat_set_edge_undirected(uint8_t *mat, uint32_t n, uint32_t u, uint32_t v,
                                           uint8_t val) {
  mat[(size_t)u * (size_t)n + (size_t)v] = val;
  mat[(size_t)v * (size_t)n + (size_t)u] = val;
  return (uint32_t)val + (u ^ v);
}

static uint32_t adjmat_out_degree_row(const uint8_t *mat, uint32_t n, uint32_t u) {
  size_t row = (size_t)u * (size_t)n;
  uint32_t deg = 0u;
  for (uint32_t v = 0u; v < n; ++v) {
    deg += mat[row + (size_t)v] != 0u ? 1u : 0u;
  }
  return deg;
}

static uint32_t adjmat_in_degree_col(const uint8_t *mat, uint32_t n, uint32_t v) {
  uint32_t deg = 0u;
  for (uint32_t u = 0u; u < n; ++u) {
    deg += mat[(size_t)u * (size_t)n + (size_t)v] != 0u ? 1u : 0u;
  }
  return deg;
}

static uint32_t adjmat_count_edges_full(const uint8_t *mat, uint32_t n) {
  uint32_t count = 0u;
  size_t total = (size_t)n * (size_t)n;
  for (size_t i = 0u; i < total; ++i) {
    count += mat[i] != 0u ? 1u : 0u;
  }
  return count;
}

static uint32_t adjmat_count_edges_upper(const uint8_t *mat, uint32_t n) {
  uint32_t count = 0u;
  for (uint32_t u = 0u; u < n; ++u) {
    size_t row = (size_t)u * (size_t)n;
    for (uint32_t v = u + 1u; v < n; ++v) {
      count += mat[row + (size_t)v] != 0u ? 1u : 0u;
    }
  }
  return count;
}

static uint32_t adjmat_is_symmetric(const uint8_t *mat, uint32_t n) {
  for (uint32_t u = 0u; u < n; ++u) {
    size_t row = (size_t)u * (size_t)n;
    for (uint32_t v = u + 1u; v < n; ++v) {
      uint8_t a = mat[row + (size_t)v] != 0u ? 1u : 0u;
      uint8_t b = mat[(size_t)v * (size_t)n + (size_t)u] != 0u ? 1u : 0u;
      if (a != b) {
        return 0u;
      }
    }
  }
  return 1u;
}

static uint32_t adjmat_transpose_square(const uint8_t *src, uint8_t *dst, uint32_t n) {
  uint32_t trace = 0u;
  for (uint32_t u = 0u; u < n; ++u) {
    size_t row = (size_t)u * (size_t)n;
    for (uint32_t v = 0u; v < n; ++v) {
      dst[(size_t)v * (size_t)n + (size_t)u] = src[row + (size_t)v];
    }
    trace += dst[row + (size_t)u] != 0u ? 1u : 0u;
  }
  return trace;
}

static uint32_t adjmat_bitpacked_has_edge(const uint64_t *rows, uint32_t u, uint32_t v) {
  return (uint32_t)((rows[u] >> (v & 63u)) & 1u);
}

static uint32_t adjmat_bitpacked_out_degree(const uint64_t *rows, uint32_t u) {
  uint64_t w = rows[u];
  uint32_t count = 0u;
  while (w != 0u) {
    w &= (w - 1u);
    ++count;
  }
  return count;
}

static uint32_t adjmat_weighted_min_neighbor(const uint32_t *weights, uint32_t n, uint32_t u) {
  size_t row = (size_t)u * (size_t)n;
  uint32_t best_w = ADJMAT_INF;
  uint32_t best_v = n;
  for (uint32_t v = 0u; v < n; ++v) {
    uint32_t w = weights[row + (size_t)v];
    if (w > 0u && w < best_w) {
      best_w = w;
      best_v = v;
    }
  }
  return best_v == n ? 0u : best_w + best_v;
}

static uint32_t adjmat_two_hop_count(const uint8_t *mat, uint32_t n, uint32_t src, uint32_t dst) {
  size_t row = (size_t)src * (size_t)n;
  uint32_t walks = 0u;
  for (uint32_t k = 0u; k < n; ++k) {
    uint32_t a = mat[row + (size_t)k] != 0u ? 1u : 0u;
    uint32_t b = mat[(size_t)k * (size_t)n + (size_t)dst] != 0u ? 1u : 0u;
    walks += a * b;
  }
  return walks;
}

int main(int argc, char **argv) {
  const uint32_t n = 16u;
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  uint8_t mat[16u * 16u];
  uint8_t trans[16u * 16u];
  uint64_t bit_rows[16u];
  uint32_t weights[16u * 16u];

  for (uint32_t u = 0u; u < n; ++u) {
    bit_rows[u] = 0u;
    for (uint32_t v = 0u; v < n; ++v) {
      uint32_t h = (u * 7u + v * 13u + seed) & 7u;
      uint8_t edge = (u != v && h < 3u) ? 1u : 0u;
      mat[(size_t)u * (size_t)n + (size_t)v] = edge;
      weights[(size_t)u * (size_t)n + (size_t)v] = edge ? (h * 5u + u + 1u) : 0u;
      if (edge) {
        bit_rows[u] |= UINT64_C(1) << v;
      }
    }
  }

  uint32_t acc = 0u;
  uint32_t u0 = seed % n;
  uint32_t v0 = (seed + 5u) % n;
  if (u0 == v0) {
    v0 = (v0 + 1u) % n;
  }

  acc += adjmat_has_edge_byte(mat, n, u0, v0);
  acc += adjmat_is_symmetric(mat, n);
  acc += adjmat_set_edge_undirected(mat, n, u0, v0, 1u);
  acc += adjmat_out_degree_row(mat, n, u0);
  acc += adjmat_in_degree_col(mat, n, v0);
  acc += adjmat_count_edges_full(mat, n);
  acc += adjmat_count_edges_upper(mat, n);
  acc += adjmat_transpose_square(mat, trans, n);
  acc += adjmat_bitpacked_has_edge(bit_rows, u0, v0);
  acc += adjmat_bitpacked_out_degree(bit_rows, u0);
  acc += adjmat_weighted_min_neighbor(weights, n, u0);
  acc += adjmat_two_hop_count(mat, n, u0, v0);
  acc += trans[(size_t)v0 * (size_t)n + (size_t)u0];

  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
