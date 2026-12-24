#include <stddef.h>
#include <stdint.h>

typedef struct {
    const uint32_t *row_ptr;
    const uint32_t *col_idx;
    uint32_t left_count;
    uint32_t right_count;
} BipartiteCsr;

/* Variants contrast matrix, CSR, and bitset graph layouts, DFS order, and Kuhn baseline. */

static uint32_t hk_bfs_layers_matrix(const uint8_t *adj, uint32_t left_n, uint32_t right_n,
                                     const uint32_t *pair_u, const uint32_t *pair_v,
                                     uint32_t *dist) {
    uint32_t queue[32];
    uint32_t head = 0u, tail = 0u, inf = left_n + right_n + 1u, found_len = inf;
    for (uint32_t u = 0u; u < left_n; ++u) {
        if (pair_u[u] == UINT32_MAX) {
            dist[u] = 0u;
            queue[tail++] = u;
        } else {
            dist[u] = inf;
        }
    }
    while (head < tail) {
        uint32_t u = queue[head++];
        if (dist[u] >= found_len) continue;
        for (uint32_t v = 0u; v < right_n; ++v) {
            if (adj[(size_t)u * right_n + v] == 0u) continue;
            uint32_t w = pair_v[v];
            if (w == UINT32_MAX) found_len = dist[u] + 1u;
            else if (dist[w] == inf) { dist[w] = dist[u] + 1u; queue[tail++] = w; }
        }
    }
    return found_len < inf ? 1u : 0u;
}

static uint32_t hk_bfs_layers_csr(const BipartiteCsr *csr, const uint32_t *pair_u,
                                  const uint32_t *pair_v, uint32_t *dist) {
    uint32_t queue[32];
    uint32_t head = 0u, tail = 0u, inf = csr->left_count + csr->right_count + 1u, found = 0u;
    for (uint32_t u = 0u; u < csr->left_count; ++u) {
        if (pair_u[u] == UINT32_MAX) { dist[u] = 0u; queue[tail++] = u; }
        else dist[u] = inf;
    }
    while (head < tail) {
        uint32_t u = queue[head++];
        for (uint32_t e = csr->row_ptr[u]; e < csr->row_ptr[u + 1u]; ++e) {
            uint32_t w = pair_v[csr->col_idx[e]];
            if (w == UINT32_MAX) found = 1u;
            else if (dist[w] == inf) { dist[w] = dist[u] + 1u; queue[tail++] = w; }
        }
    }
    return found;
}

static uint32_t hk_bfs_layers_bitset(const uint64_t *rows, uint32_t left_n, uint32_t right_n,
                                     const uint32_t *pair_u, const uint32_t *pair_v,
                                     uint32_t *dist) {
    uint32_t queue[32];
    uint32_t head = 0u, tail = 0u, inf = left_n + right_n + 1u, found = 0u;
    for (uint32_t u = 0u; u < left_n; ++u) {
        if (pair_u[u] == UINT32_MAX) { dist[u] = 0u; queue[tail++] = u; }
        else dist[u] = inf;
    }
    while (head < tail) {
        uint32_t u = queue[head++];
        uint64_t mask = rows[u];
        for (uint32_t v = 0u; v < right_n; ++v) {
            if (((mask >> v) & 1u) == 0u) continue;
            uint32_t w = pair_v[v];
            if (w == UINT32_MAX) found = 1u;
            else if (dist[w] == inf) { dist[w] = dist[u] + 1u; queue[tail++] = w; }
        }
    }
    return found;
}

static uint32_t hk_dfs_augment_rec(const uint8_t *adj, uint32_t right_n, uint32_t u,
                                   uint32_t *pair_u, uint32_t *pair_v, uint32_t *dist,
                                   uint32_t inf) {
    for (uint32_t v = 0u; v < right_n; ++v) {
        if (adj[(size_t)u * right_n + v] == 0u) continue;
        uint32_t w = pair_v[v];
        if (w == UINT32_MAX ||
            (dist[w] == dist[u] + 1u &&
             hk_dfs_augment_rec(adj, right_n, w, pair_u, pair_v, dist, inf))) {
            pair_u[u] = v;
            pair_v[v] = u;
            return 1u;
        }
    }
    dist[u] = inf;
    return 0u;
}

static uint32_t hk_dfs_augment_csr_rec(const BipartiteCsr *csr, uint32_t u,
                                       uint32_t *pair_u, uint32_t *pair_v,
                                       uint32_t *dist, uint32_t inf) {
    for (uint32_t e = csr->row_ptr[u]; e < csr->row_ptr[u + 1u]; ++e) {
        uint32_t v = csr->col_idx[e];
        uint32_t w = pair_v[v];
        if (w == UINT32_MAX ||
            (dist[w] == dist[u] + 1u &&
             hk_dfs_augment_csr_rec(csr, w, pair_u, pair_v, dist, inf))) {
            pair_u[u] = v;
            pair_v[v] = u;
            return 1u;
        }
    }
    dist[u] = inf;
    return 0u;
}

static uint32_t hk_dfs_augment_iter(const uint8_t *adj, uint32_t right_n, uint32_t start_u,
                                    uint32_t *pair_u, uint32_t *pair_v, uint32_t *dist,
                                    uint32_t inf) {
    uint32_t stk_u[32], stk_v[32], top = 1u;
    stk_u[0] = start_u;
    stk_v[0] = 0u;
    while (top > 0u) {
        uint32_t u = stk_u[top - 1u], v = stk_v[top - 1u];
        if (v >= right_n) { dist[u] = inf; --top; continue; }
        stk_v[top - 1u] = v + 1u;
        if (adj[(size_t)u * right_n + v] == 0u) continue;
        uint32_t w = pair_v[v];
        if (w == UINT32_MAX) {
            pair_u[u] = v;
            pair_v[v] = u;
            while (--top > 0u) {
                uint32_t pu = stk_u[top - 1u], pv = stk_v[top - 1u] - 1u;
                pair_u[pu] = pv;
                pair_v[pv] = pu;
            }
            return 1u;
        }
        if (dist[w] == dist[u] + 1u && top < 32u) { stk_u[top] = w; stk_v[top++] = 0u; }
    }
    return 0u;
}

static uint32_t hk_match_matrix(const uint8_t *adj, uint32_t left_n, uint32_t right_n,
                                uint32_t *pair_u, uint32_t *pair_v) {
    uint32_t dist[32];
    uint32_t matching = 0u, inf = left_n + right_n + 1u;
    for (uint32_t u = 0u; u < left_n; ++u) pair_u[u] = UINT32_MAX;
    for (uint32_t v = 0u; v < right_n; ++v) pair_v[v] = UINT32_MAX;
    while (hk_bfs_layers_matrix(adj, left_n, right_n, pair_u, pair_v, dist)) {
        for (uint32_t u = 0u; u < left_n; ++u) {
            if (pair_u[u] == UINT32_MAX &&
                hk_dfs_augment_rec(adj, right_n, u, pair_u, pair_v, dist, inf)) {
                ++matching;
            }
        }
    }
    return matching;
}

static uint32_t hk_match_csr(const BipartiteCsr *csr, uint32_t *pair_u, uint32_t *pair_v) {
    uint32_t dist[32];
    uint32_t matching = 0u, inf = csr->left_count + csr->right_count + 1u;
    for (uint32_t u = 0u; u < csr->left_count; ++u) pair_u[u] = UINT32_MAX;
    for (uint32_t v = 0u; v < csr->right_count; ++v) pair_v[v] = UINT32_MAX;
    while (hk_bfs_layers_csr(csr, pair_u, pair_v, dist)) {
        for (uint32_t u = 0u; u < csr->left_count; ++u) {
            if (pair_u[u] == UINT32_MAX &&
                hk_dfs_augment_csr_rec(csr, u, pair_u, pair_v, dist, inf)) {
                ++matching;
            }
        }
    }
    return matching;
}

static uint32_t hk_greedy_prematch_matrix(const uint8_t *adj, uint32_t left_n, uint32_t right_n,
                                          uint32_t *pair_u, uint32_t *pair_v) {
    uint32_t dist[32];
    uint32_t matching = 0u, inf = left_n + right_n + 1u;
    for (uint32_t u = 0u; u < left_n; ++u) pair_u[u] = UINT32_MAX;
    for (uint32_t v = 0u; v < right_n; ++v) pair_v[v] = UINT32_MAX;
    for (uint32_t u = 0u; u < left_n; ++u) {
        for (uint32_t v = 0u; v < right_n; ++v) {
            if (adj[(size_t)u * right_n + v] != 0u && pair_v[v] == UINT32_MAX) {
                pair_u[u] = v;
                pair_v[v] = u;
                ++matching;
                break;
            }
        }
    }
    while (hk_bfs_layers_matrix(adj, left_n, right_n, pair_u, pair_v, dist)) {
        for (uint32_t u = 0u; u < left_n; ++u) {
            if (pair_u[u] == UINT32_MAX &&
                hk_dfs_augment_iter(adj, right_n, u, pair_u, pair_v, dist, inf)) {
                ++matching;
            }
        }
    }
    return matching;
}

static uint32_t hk_kuhn_augment_matrix(const uint8_t *adj, uint32_t right_n, uint32_t u,
                                       uint32_t *pair_v, uint8_t *seen) {
    for (uint32_t v = 0u; v < right_n; ++v) {
        if (adj[(size_t)u * right_n + v] == 0u || seen[v] != 0u) continue;
        seen[v] = 1u;
        if (pair_v[v] == UINT32_MAX ||
            hk_kuhn_augment_matrix(adj, right_n, pair_v[v], pair_v, seen)) {
            pair_v[v] = u;
            return 1u;
        }
    }
    return 0u;
}

static uint32_t hk_match_kuhn_baseline(const uint8_t *adj, uint32_t left_n, uint32_t right_n,
                                       uint32_t *pair_v) {
    uint32_t matching = 0u;
    for (uint32_t v = 0u; v < right_n; ++v) pair_v[v] = UINT32_MAX;
    for (uint32_t u = 0u; u < left_n; ++u) {
        uint8_t seen[32] = {0};
        matching += hk_kuhn_augment_matrix(adj, right_n, u, pair_v, seen);
    }
    return matching;
}

static uint32_t hk_konig_vertex_cover_size(const uint8_t *adj, uint32_t left_n, uint32_t right_n,
                                           const uint32_t *pair_u, const uint32_t *pair_v) {
    uint8_t vis_l[32] = {0}, vis_r[32] = {0};
    uint32_t queue[32], head = 0u, tail = 0u, cover = 0u;
    for (uint32_t u = 0u; u < left_n; ++u) {
        if (pair_u[u] == UINT32_MAX) { vis_l[u] = 1u; queue[tail++] = u; }
    }
    while (head < tail) {
        uint32_t u = queue[head++];
        for (uint32_t v = 0u; v < right_n; ++v) {
            if (adj[(size_t)u * right_n + v] == 0u || vis_r[v] != 0u) continue;
            if (pair_u[u] == v) continue;
            vis_r[v] = 1u;
            if (pair_v[v] != UINT32_MAX && vis_l[pair_v[v]] == 0u) {
                vis_l[pair_v[v]] = 1u;
                queue[tail++] = pair_v[v];
            }
        }
    }
    for (uint32_t u = 0u; u < left_n; ++u) cover += (uint32_t)(vis_l[u] == 0u);
    for (uint32_t v = 0u; v < right_n; ++v) cover += (uint32_t)(vis_r[v] != 0u);
    return cover;
}

int main(int argc, char **argv) {
    uint32_t seed = (argc > 0 && argv[0] != NULL) ? (uint32_t)(unsigned char)argv[0][0] : 1u;
    seed ^= (uint32_t)argc * 17u;
    enum { N = 12u };
    uint8_t adj[N * N] = {0};
    uint64_t rows[N] = {0};
    uint32_t row_ptr[N + 1u] = {0}, col_idx[N * N] = {0}, edge_pos = 0u;
    for (uint32_t u = 0u; u < N; ++u) {
        row_ptr[u] = edge_pos;
        for (uint32_t v = 0u; v < N; ++v) {
            uint32_t h = (u * 31u + v * 17u + seed) % 11u;
            if (h < 4u || v == u || v == (u + 1u) % N) {
                adj[(size_t)u * N + v] = 1u;
                rows[u] |= (uint64_t)1u << v;
                col_idx[edge_pos++] = v;
            }
        }
    }
    row_ptr[N] = edge_pos;
    BipartiteCsr csr = {row_ptr, col_idx, N, N};
    uint32_t pair_u[N], pair_v[N], dist[N];
    uint32_t acc = 0u;
    acc += hk_match_matrix(adj, N, N, pair_u, pair_v);
    acc += hk_konig_vertex_cover_size(adj, N, N, pair_u, pair_v) * 3u;
    acc += hk_bfs_layers_bitset(rows, N, N, pair_u, pair_v, dist) * 5u;
    acc += hk_match_csr(&csr, pair_u, pair_v) * 7u;
    acc += hk_greedy_prematch_matrix(adj, N, N, pair_u, pair_v) * 11u;
    acc += hk_match_kuhn_baseline(adj, N, N, pair_v) * 13u;
    uint32_t arg_bit = (argc > 0 && argv[0] != NULL && argv[0][0] == 0) ? 1u : 0u;
    return (int)((acc ^ arg_bit) & 0x7fu);
}
