#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t from;
    uint32_t to;
    int64_t weight;
} Edge;

typedef struct {
    size_t n;
    const size_t *row_ptr;
    const uint32_t *col_idx;
    const int64_t *weights;
} CsrSigned;

/* Contrasts edge-list sweeps, early-exit, branchless, double-buffer, hop bounds, cycle checks, and SPFA queues. */

static int64_t bf_edgelist_basic(size_t n, const Edge *edges, size_t m, size_t src) {
    const int64_t inf = INT64_MAX / 4;
    int64_t dist[64];
    for (size_t i = 0; i < n; ++i) { dist[i] = inf; }
    dist[src] = 0;
    for (size_t k = 1; k < n; ++k) {
        for (size_t e = 0; e < m; ++e) {
            uint32_t u = edges[e].from, v = edges[e].to;
            if (dist[u] < inf && dist[u] + edges[e].weight < dist[v]) {
                dist[v] = dist[u] + edges[e].weight;
            }
        }
    }
    int64_t sum = 0;
    for (size_t i = 0; i < n; ++i) { sum += (dist[i] < inf) ? dist[i] : 0; }
    return sum;
}

static int64_t bf_edgelist_early_exit(size_t n, const Edge *edges, size_t m, size_t src) {
    const int64_t inf = INT64_MAX / 4;
    int64_t dist[64];
    for (size_t i = 0; i < n; ++i) { dist[i] = inf; }
    dist[src] = 0;
    for (size_t k = 1; k < n; ++k) {
        uint8_t changed = 0u;
        for (size_t e = 0; e < m; ++e) {
            uint32_t u = edges[e].from, v = edges[e].to;
            if (dist[u] < inf && dist[u] + edges[e].weight < dist[v]) {
                dist[v] = dist[u] + edges[e].weight;
                changed = 1u;
            }
        }
        if (!changed) { break; }
    }
    int64_t sum = 0;
    for (size_t i = 0; i < n; ++i) { sum += (dist[i] < inf) ? dist[i] : 0; }
    return sum;
}

static int64_t bf_edgelist_reverse_order(size_t n, const Edge *edges, size_t m, size_t src) {
    const int64_t inf = INT64_MAX / 4;
    int64_t dist[64];
    for (size_t i = 0; i < n; ++i) { dist[i] = inf; }
    dist[src] = 0;
    for (size_t k = 1; k < n; ++k) {
        uint8_t changed = 0u;
        for (size_t e = m; e > 0; --e) {
            uint32_t u = edges[e - 1].from, v = edges[e - 1].to;
            if (dist[u] < inf && dist[u] + edges[e - 1].weight < dist[v]) {
                dist[v] = dist[u] + edges[e - 1].weight;
                changed = 1u;
            }
        }
        if (!changed) { break; }
    }
    int64_t sum = 0;
    for (size_t i = 0; i < n; ++i) { sum += (dist[i] < inf) ? dist[i] : 0; }
    return sum;
}

static int64_t bf_edgelist_branchless_relax(size_t n, const Edge *edges, size_t m, size_t src) {
    const int64_t inf = INT64_MAX / 4;
    int64_t dist[64];
    for (size_t i = 0; i < n; ++i) { dist[i] = inf; }
    dist[src] = 0;
    for (size_t k = 1; k < n; ++k) {
        for (size_t e = 0; e < m; ++e) {
            uint32_t u = edges[e].from, v = edges[e].to;
            int64_t cand = (dist[u] < inf) ? (dist[u] + edges[e].weight) : inf;
            uint64_t mask = 0u - (uint64_t)(cand < dist[v]);
            dist[v] = (int64_t)(((uint64_t)cand & mask) | ((uint64_t)dist[v] & ~mask));
        }
    }
    int64_t sum = 0;
    for (size_t i = 0; i < n; ++i) { sum += (dist[i] < inf) ? dist[i] : 0; }
    return sum;
}

static uint32_t bf_edgelist_detect_neg_cycle(size_t n, const Edge *edges, size_t m, size_t src) {
    const int64_t inf = INT64_MAX / 4;
    int64_t dist[64];
    for (size_t i = 0; i < n; ++i) { dist[i] = inf; }
    dist[src] = 0;
    for (size_t k = 1; k < n; ++k) {
        for (size_t e = 0; e < m; ++e) {
            uint32_t u = edges[e].from, v = edges[e].to;
            if (dist[u] < inf && dist[u] + edges[e].weight < dist[v]) {
                dist[v] = dist[u] + edges[e].weight;
            }
        }
    }
    for (size_t e = 0; e < m; ++e) {
        uint32_t u = edges[e].from, v = edges[e].to;
        if (dist[u] < inf && dist[u] + edges[e].weight < dist[v]) { return 1u; }
    }
    return 0u;
}

static uint32_t bf_edgelist_parent_reconstruct(size_t n, const Edge *edges, size_t m, size_t src, size_t dst) {
    const int64_t inf = INT64_MAX / 4;
    int64_t dist[64];
    uint32_t parent[64];
    for (size_t i = 0; i < n; ++i) { dist[i] = inf; parent[i] = (uint32_t)n; }
    dist[src] = 0;
    for (size_t k = 1; k < n; ++k) {
        uint8_t changed = 0u;
        for (size_t e = 0; e < m; ++e) {
            uint32_t u = edges[e].from, v = edges[e].to;
            if (dist[u] < inf && dist[u] + edges[e].weight < dist[v]) {
                dist[v] = dist[u] + edges[e].weight; parent[v] = u; changed = 1u;
            }
        }
        if (!changed) { break; }
    }
    uint32_t hops = 0u;
    for (size_t cur = dst; cur != src && parent[cur] < n && hops < n; cur = parent[cur]) { ++hops; }
    return hops;
}

static int64_t bf_edgelist_double_buffered(size_t n, const Edge *edges, size_t m, size_t src) {
    const int64_t inf = INT64_MAX / 4;
    int64_t prev[64], curr[64];
    for (size_t i = 0; i < n; ++i) { prev[i] = inf; }
    prev[src] = 0;
    for (size_t k = 1; k < n; ++k) {
        for (size_t i = 0; i < n; ++i) { curr[i] = prev[i]; }
        uint8_t changed = 0u;
        for (size_t e = 0; e < m; ++e) {
            uint32_t u = edges[e].from, v = edges[e].to;
            if (prev[u] < inf && prev[u] + edges[e].weight < curr[v]) {
                curr[v] = prev[u] + edges[e].weight; changed = 1u;
            }
        }
        for (size_t i = 0; i < n; ++i) { prev[i] = curr[i]; }
        if (!changed) { break; }
    }
    int64_t sum = 0;
    for (size_t i = 0; i < n; ++i) { sum += (prev[i] < inf) ? prev[i] : 0; }
    return sum;
}

static int64_t bf_edgelist_hop_bounded(size_t n, const Edge *edges, size_t m, size_t src, size_t dst, size_t max_hops) {
    const int64_t inf = INT64_MAX / 4;
    int64_t prev[64], curr[64];
    for (size_t i = 0; i < n; ++i) { prev[i] = inf; }
    prev[src] = 0;
    for (size_t k = 0; k < max_hops; ++k) {
        for (size_t i = 0; i < n; ++i) { curr[i] = prev[i]; }
        for (size_t e = 0; e < m; ++e) {
            uint32_t u = edges[e].from, v = edges[e].to;
            if (prev[u] < inf && prev[u] + edges[e].weight < curr[v]) {
                curr[v] = prev[u] + edges[e].weight;
            }
        }
        for (size_t i = 0; i < n; ++i) { prev[i] = curr[i]; }
    }
    return (prev[dst] < inf) ? prev[dst] : -1;
}

static int64_t bf_edgelist_yen_alternating(size_t n, const Edge *edges, size_t m, size_t src) {
    const int64_t inf = INT64_MAX / 4;
    int64_t dist[64];
    for (size_t i = 0; i < n; ++i) { dist[i] = inf; }
    dist[src] = 0;
    for (size_t k = 1; k < n; ++k) {
        uint8_t changed = 0u;
        for (size_t e = 0; e < m; ++e) {
            uint32_t u = edges[e].from, v = edges[e].to;
            if (u < v && dist[u] < inf && dist[u] + edges[e].weight < dist[v]) {
                dist[v] = dist[u] + edges[e].weight; changed = 1u;
            }
        }
        for (size_t e = m; e > 0; --e) {
            uint32_t u = edges[e - 1].from, v = edges[e - 1].to;
            if (u >= v && dist[u] < inf && dist[u] + edges[e - 1].weight < dist[v]) {
                dist[v] = dist[u] + edges[e - 1].weight; changed = 1u;
            }
        }
        if (!changed) { break; }
    }
    int64_t sum = 0;
    for (size_t i = 0; i < n; ++i) { sum += (dist[i] < inf) ? dist[i] : 0; }
    return sum;
}

static int64_t bf_csr_spfa_fifo(const CsrSigned *g, size_t src) {
    const int64_t inf = INT64_MAX / 4;
    int64_t dist[64];
    uint32_t queue[64];
    uint8_t in_q[64] = {0};
    for (size_t i = 0; i < g->n; ++i) { dist[i] = inf; }
    size_t head = 0, tail = 0;
    dist[src] = 0; queue[tail++] = (uint32_t)src; in_q[src] = 1u;
    while (head != tail) {
        uint32_t u = queue[head]; head = (head + 1u) % 64u; in_q[u] = 0u;
        for (size_t e = g->row_ptr[u]; e < g->row_ptr[u + 1]; ++e) {
            uint32_t v = g->col_idx[e];
            if (dist[u] + g->weights[e] < dist[v]) {
                dist[v] = dist[u] + g->weights[e];
                if (!in_q[v]) { queue[tail] = v; tail = (tail + 1u) % 64u; in_q[v] = 1u; }
            }
        }
    }
    int64_t sum = 0;
    for (size_t i = 0; i < g->n; ++i) { sum += (dist[i] < inf) ? dist[i] : 0; }
    return sum;
}

static int64_t bf_csr_spfa_slf(const CsrSigned *g, size_t src) {
    const int64_t inf = INT64_MAX / 4;
    int64_t dist[64];
    uint32_t dq[64];
    uint8_t in_q[64] = {0};
    for (size_t i = 0; i < g->n; ++i) { dist[i] = inf; }
    size_t head = 0, tail = 0;
    dist[src] = 0; dq[tail++] = (uint32_t)src; in_q[src] = 1u;
    while (head != tail) {
        uint32_t u = dq[head]; head = (head + 1u) % 64u; in_q[u] = 0u;
        for (size_t e = g->row_ptr[u]; e < g->row_ptr[u + 1]; ++e) {
            uint32_t v = g->col_idx[e];
            if (dist[u] + g->weights[e] < dist[v]) {
                dist[v] = dist[u] + g->weights[e];
                if (!in_q[v]) {
                    if (head != tail && dist[v] < dist[dq[head]]) {
                        head = (head + 63u) % 64u; dq[head] = v;
                    } else { dq[tail] = v; tail = (tail + 1u) % 64u; }
                    in_q[v] = 1u;
                }
            }
        }
    }
    int64_t sum = 0;
    for (size_t i = 0; i < g->n; ++i) { sum += (dist[i] < inf) ? dist[i] : 0; }
    return sum;
}

static uint32_t bf_csr_spfa_neg_cycle(const CsrSigned *g, size_t src) {
    const int64_t inf = INT64_MAX / 4;
    int64_t dist[64];
    uint32_t queue[64], count[64] = {0};
    uint8_t in_q[64] = {0};
    for (size_t i = 0; i < g->n; ++i) { dist[i] = inf; }
    size_t head = 0, tail = 0;
    dist[src] = 0; queue[tail++] = (uint32_t)src; in_q[src] = 1u; count[src] = 1u;
    while (head != tail) {
        uint32_t u = queue[head]; head = (head + 1u) % 64u; in_q[u] = 0u;
        for (size_t e = g->row_ptr[u]; e < g->row_ptr[u + 1]; ++e) {
            uint32_t v = g->col_idx[e];
            if (dist[u] + g->weights[e] < dist[v]) {
                dist[v] = dist[u] + g->weights[e];
                if (!in_q[v]) {
                    if (++count[v] >= g->n) { return 1u; }
                    queue[tail] = v; tail = (tail + 1u) % 64u; in_q[v] = 1u;
                }
            }
        }
    }
    return 0u;
}

int main(int argc, char **argv) {
    const size_t n = 16;
    uint32_t seed = (uint32_t)argc + ((argc > 0 && argv[0] != NULL) ? (uint32_t)(unsigned char)argv[0][0] : 0u);
    Edge edges[64];
    size_t row_ptr[17], m = 0;
    uint32_t col_idx[64];
    int64_t weights[64];
    for (size_t u = 0; u < n; ++u) {
        row_ptr[u] = m;
        for (size_t k = 1; k <= 3; ++k) {
            size_t v = (u + k) % n;
            int64_t w = (int64_t)((seed + (uint32_t)(u * 5u + k * 7u)) % 13u) + ((k == 3 && u % 4 == 0) ? -1 : 1);
            edges[m] = (Edge){(uint32_t)u, (uint32_t)v, w};
            col_idx[m] = (uint32_t)v;
            weights[m] = w;
            ++m;
        }
    }
    row_ptr[n] = m;
    CsrSigned g = {n, row_ptr, col_idx, weights};
    uint64_t acc = 0u;
    acc ^= (uint64_t)bf_edgelist_basic(n, edges, m, 0);
    acc ^= (uint64_t)bf_edgelist_early_exit(n, edges, m, 0);
    acc ^= (uint64_t)bf_edgelist_reverse_order(n, edges, m, 0);
    acc ^= (uint64_t)bf_edgelist_branchless_relax(n, edges, m, 0);
    acc ^= (uint64_t)bf_edgelist_detect_neg_cycle(n, edges, m, 0);
    acc ^= (uint64_t)bf_edgelist_parent_reconstruct(n, edges, m, 0, 12);
    acc ^= (uint64_t)bf_edgelist_double_buffered(n, edges, m, 0);
    acc ^= (uint64_t)bf_edgelist_hop_bounded(n, edges, m, 0, 12, 6);
    acc ^= (uint64_t)bf_edgelist_yen_alternating(n, edges, m, 0);
    acc ^= (uint64_t)bf_csr_spfa_fifo(&g, 0);
    acc ^= (uint64_t)bf_csr_spfa_slf(&g, 0);
    acc ^= (uint64_t)bf_csr_spfa_neg_cycle(&g, 0);
    acc ^= (uint64_t)((argc > 0 && argv[0] != NULL && argv[0][0] == 0) ? 1 : 0);
    return (int)(acc & 0x7fu);
}
