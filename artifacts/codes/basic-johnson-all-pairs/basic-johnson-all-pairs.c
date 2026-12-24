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

typedef struct {
    uint32_t node;
    uint32_t dist;
} HeapItem;

/* Contrasts Johnson potential computation, reweighting, restoration, matrix/CSR Dijkstra, cycle abort, and diameter. */

static int64_t johnson_super_source_potentials(size_t n, const Edge *edges, size_t m, int64_t *h) {
    for (size_t i = 0; i < n; ++i) { h[i] = 0; }
    for (size_t k = 0; k < n; ++k) {
        for (size_t e = 0; e < m; ++e) {
            uint32_t u = edges[e].from, v = edges[e].to;
            if (h[u] + edges[e].weight < h[v]) { h[v] = h[u] + edges[e].weight; }
        }
    }
    int64_t sum = 0;
    for (size_t i = 0; i < n; ++i) { sum += h[i]; }
    return sum;
}

static int64_t johnson_potentials_early_exit(size_t n, const Edge *edges, size_t m, int64_t *h) {
    for (size_t i = 0; i < n; ++i) { h[i] = 0; }
    for (size_t k = 0; k < n; ++k) {
        uint8_t changed = 0u;
        for (size_t e = 0; e < m; ++e) {
            uint32_t u = edges[e].from, v = edges[e].to;
            if (h[u] + edges[e].weight < h[v]) { h[v] = h[u] + edges[e].weight; changed = 1u; }
        }
        if (!changed) { break; }
    }
    int64_t sum = 0;
    for (size_t i = 0; i < n; ++i) { sum += h[i]; }
    return sum;
}

static uint32_t johnson_reweight_edgelist(const Edge *edges, size_t m, const int64_t *h, uint32_t *out_w) {
    uint32_t sum = 0u;
    for (size_t e = 0; e < m; ++e) {
        int64_t rw = edges[e].weight + h[edges[e].from] - h[edges[e].to];
        out_w[e] = (rw >= 0) ? (uint32_t)rw : 0u;
        sum += out_w[e];
    }
    return sum;
}

static uint32_t johnson_reweight_csr(const CsrSigned *g, const int64_t *h, uint32_t *out_w) {
    uint32_t sum = 0u;
    for (size_t u = 0; u < g->n; ++u) {
        for (size_t e = g->row_ptr[u]; e < g->row_ptr[u + 1]; ++e) {
            int64_t rw = g->weights[e] + h[u] - h[g->col_idx[e]];
            out_w[e] = (rw >= 0) ? (uint32_t)rw : 0u;
            sum += out_w[e];
        }
    }
    return sum;
}

static uint32_t johnson_verify_nonneg_weights(const Edge *edges, size_t m, const int64_t *h) {
    uint32_t violations = 0u;
    for (size_t e = 0; e < m; ++e) {
        if (edges[e].weight + h[edges[e].from] - h[edges[e].to] < 0) { ++violations; }
    }
    return violations;
}

static int64_t johnson_restore_row_distances(size_t n, size_t src, const uint32_t *reweighted, const int64_t *h, int64_t *out) {
    const int64_t inf = INT64_MAX / 4;
    int64_t sum = 0;
    for (size_t v = 0; v < n; ++v) {
        if (reweighted[v] == UINT32_MAX) { out[v] = inf; }
        else { out[v] = (int64_t)reweighted[v] + h[v] - h[src]; sum += out[v]; }
    }
    return sum;
}

static int64_t johnson_single_source_dijkstra(const CsrSigned *g, const uint32_t *rw, const int64_t *h, size_t src) {
    uint32_t dist[64];
    uint8_t seen[64] = {0};
    for (size_t i = 0; i < g->n; ++i) { dist[i] = UINT32_MAX; }
    dist[src] = 0u;
    for (size_t step = 0; step < g->n; ++step) {
        size_t u = g->n;
        uint32_t best = UINT32_MAX;
        for (size_t i = 0; i < g->n; ++i) {
            if (!seen[i] && dist[i] < best) { best = dist[i]; u = i; }
        }
        if (u == g->n) { break; }
        seen[u] = 1u;
        for (size_t e = g->row_ptr[u]; e < g->row_ptr[u + 1]; ++e) {
            uint32_t v = g->col_idx[e], w = rw[e];
            if (best <= UINT32_MAX - w && best + w < dist[v]) { dist[v] = best + w; }
        }
    }
    int64_t sum = 0;
    for (size_t v = 0; v < g->n; ++v) {
        if (dist[v] != UINT32_MAX) { sum += (int64_t)dist[v] + h[v] - h[src]; }
    }
    return sum;
}

static int64_t johnson_full_matrix_reweighted(size_t n, const int64_t *mat, const int64_t *h) {
    const int64_t inf = INT64_MAX / 4;
    int64_t total = 0;
    for (size_t s = 0; s < n; ++s) {
        uint32_t dist[64];
        uint8_t seen[64] = {0};
        for (size_t i = 0; i < n; ++i) { dist[i] = UINT32_MAX; }
        dist[s] = 0u;
        for (size_t step = 0; step < n; ++step) {
            size_t u = n;
            uint32_t best = UINT32_MAX;
            for (size_t i = 0; i < n; ++i) {
                if (!seen[i] && dist[i] < best) { best = dist[i]; u = i; }
            }
            if (u == n) { break; }
            seen[u] = 1u;
            for (size_t v = 0; v < n; ++v) {
                if (mat[u * n + v] >= inf) { continue; }
                uint32_t w = (uint32_t)(mat[u * n + v] + h[u] - h[v]);
                if (best <= UINT32_MAX - w && best + w < dist[v]) { dist[v] = best + w; }
            }
        }
        for (size_t v = 0; v < n; ++v) {
            if (dist[v] != UINT32_MAX) { total += (int64_t)dist[v] + h[v] - h[s]; }
        }
    }
    return total;
}

static int64_t johnson_full_csr_linear(const CsrSigned *g, const uint32_t *rw, const int64_t *h) {
    int64_t total = 0;
    for (size_t s = 0; s < g->n; ++s) {
        uint32_t dist[64];
        uint8_t seen[64] = {0};
        for (size_t i = 0; i < g->n; ++i) { dist[i] = UINT32_MAX; }
        dist[s] = 0u;
        for (size_t step = 0; step < g->n; ++step) {
            size_t u = g->n;
            uint32_t best = UINT32_MAX;
            for (size_t i = 0; i < g->n; ++i) {
                if (!seen[i] && dist[i] < best) { best = dist[i]; u = i; }
            }
            if (u == g->n) { break; }
            seen[u] = 1u;
            for (size_t e = g->row_ptr[u]; e < g->row_ptr[u + 1]; ++e) {
                uint32_t v = g->col_idx[e], w = rw[e];
                if (best <= UINT32_MAX - w && best + w < dist[v]) { dist[v] = best + w; }
            }
        }
        for (size_t v = 0; v < g->n; ++v) {
            if (dist[v] != UINT32_MAX) { total += (int64_t)dist[v] + h[v] - h[s]; }
        }
    }
    return total;
}

static int64_t johnson_full_csr_heap(const CsrSigned *g, const uint32_t *rw, const int64_t *h) {
    int64_t total = 0;
    HeapItem heap[256];
    for (size_t s = 0; s < g->n; ++s) {
        uint32_t dist[64];
        size_t hsz = 0;
        for (size_t i = 0; i < g->n; ++i) { dist[i] = UINT32_MAX; }
        dist[s] = 0u; heap[hsz++] = (HeapItem){(uint32_t)s, 0u};
        while (hsz > 0) {
            HeapItem top = heap[0]; heap[0] = heap[--hsz];
            for (size_t i = 0;;) {
                size_t l = 2 * i + 1, r = 2 * i + 2, m = i;
                if (l < hsz && heap[l].dist < heap[m].dist) { m = l; }
                if (r < hsz && heap[r].dist < heap[m].dist) { m = r; }
                if (m == i) { break; }
                HeapItem t = heap[i]; heap[i] = heap[m]; heap[m] = t; i = m;
            }
            if (top.dist != dist[top.node]) { continue; }
            for (size_t e = g->row_ptr[top.node]; e < g->row_ptr[top.node + 1]; ++e) {
                uint32_t v = g->col_idx[e], w = rw[e];
                if (top.dist <= UINT32_MAX - w && top.dist + w < dist[v] && hsz < 256u) {
                    dist[v] = top.dist + w; size_t i = hsz++; heap[i] = (HeapItem){v, dist[v]};
                    while (i > 0 && heap[i].dist < heap[(i - 1) / 2].dist) {
                        HeapItem t = heap[i]; heap[i] = heap[(i - 1) / 2]; heap[(i - 1) / 2] = t; i = (i - 1) / 2;
                    }
                }
            }
        }
        for (size_t v = 0; v < g->n; ++v) {
            if (dist[v] != UINT32_MAX) { total += (int64_t)dist[v] + h[v] - h[s]; }
        }
    }
    return total;
}

static uint32_t johnson_neg_cycle_abort(size_t n, const Edge *edges, size_t m) {
    int64_t h[64] = {0};
    for (size_t k = 0; k < n; ++k) {
        uint8_t changed = 0u;
        for (size_t e = 0; e < m; ++e) {
            uint32_t u = edges[e].from, v = edges[e].to;
            if (h[u] + edges[e].weight < h[v]) { h[v] = h[u] + edges[e].weight; changed = 1u; }
        }
        if (!changed) { return 0u; }
    }
    for (size_t e = 0; e < m; ++e) {
        if (h[edges[e].from] + edges[e].weight < h[edges[e].to]) { return UINT32_MAX; }
    }
    return 0u;
}

static int64_t johnson_diameter_eccentricity(const CsrSigned *g, const uint32_t *rw, const int64_t *h) {
    int64_t diam = 0;
    for (size_t s = 0; s < g->n; ++s) {
        uint32_t dist[64];
        uint8_t seen[64] = {0};
        for (size_t i = 0; i < g->n; ++i) { dist[i] = UINT32_MAX; }
        dist[s] = 0u;
        for (size_t step = 0; step < g->n; ++step) {
            size_t u = g->n;
            uint32_t best = UINT32_MAX;
            for (size_t i = 0; i < g->n; ++i) {
                if (!seen[i] && dist[i] < best) { best = dist[i]; u = i; }
            }
            if (u == g->n) { break; }
            seen[u] = 1u;
            for (size_t e = g->row_ptr[u]; e < g->row_ptr[u + 1]; ++e) {
                uint32_t v = g->col_idx[e], w = rw[e];
                if (best <= UINT32_MAX - w && best + w < dist[v]) { dist[v] = best + w; }
            }
        }
        for (size_t v = 0; v < g->n; ++v) {
            if (dist[v] != UINT32_MAX) {
                int64_t real = (int64_t)dist[v] + h[v] - h[s];
                if (real > diam) { diam = real; }
            }
        }
    }
    return diam;
}

int main(int argc, char **argv) {
    const size_t n = 12;
    const int64_t inf = INT64_MAX / 4;
    uint32_t seed = (uint32_t)argc + ((argc > 0 && argv[0] != NULL) ? (uint32_t)(unsigned char)argv[0][0] : 0u);
    Edge edges[48];
    int64_t mat[144], h[12], h2[12], restored[12];
    size_t row_ptr[13], m = 0;
    uint32_t col_idx[48], rw_edge[48], rw_csr[48], sample_row[12];
    int64_t weights[48];
    for (size_t i = 0; i < n * n; ++i) { mat[i] = inf; }
    for (size_t u = 0; u < n; ++u) {
        row_ptr[u] = m;
        mat[u * n + u] = 0;
        for (size_t k = 1; k <= 3; ++k) {
            size_t v = (u + k) % n;
            int64_t w = (int64_t)(1u + ((seed + (uint32_t)(u * 3u + k * 5u)) % 9u));
            edges[m] = (Edge){(uint32_t)u, (uint32_t)v, w};
            col_idx[m] = (uint32_t)v;
            weights[m] = w;
            mat[u * n + v] = w;
            ++m;
        }
        sample_row[u] = (uint32_t)(u * 2u);
    }
    row_ptr[n] = m;
    CsrSigned g = {n, row_ptr, col_idx, weights};
    uint64_t acc = 0u;
    acc ^= (uint64_t)johnson_super_source_potentials(n, edges, m, h);
    acc ^= (uint64_t)johnson_potentials_early_exit(n, edges, m, h2);
    acc ^= (uint64_t)johnson_reweight_edgelist(edges, m, h, rw_edge);
    acc ^= (uint64_t)johnson_reweight_csr(&g, h, rw_csr);
    acc ^= (uint64_t)johnson_verify_nonneg_weights(edges, m, h);
    acc ^= (uint64_t)johnson_restore_row_distances(n, 0, sample_row, h, restored);
    acc ^= (uint64_t)johnson_single_source_dijkstra(&g, rw_csr, h, 0);
    acc ^= (uint64_t)johnson_full_matrix_reweighted(n, mat, h);
    acc ^= (uint64_t)johnson_full_csr_linear(&g, rw_csr, h);
    acc ^= (uint64_t)johnson_full_csr_heap(&g, rw_csr, h);
    acc ^= (uint64_t)johnson_neg_cycle_abort(n, edges, m);
    acc ^= (uint64_t)johnson_diameter_eccentricity(&g, rw_csr, h);
    acc ^= (uint64_t)((argc > 0 && argv[0] != NULL && argv[0][0] == 0) ? 1 : 0);
    return (int)(acc & 0x7fu);
}
