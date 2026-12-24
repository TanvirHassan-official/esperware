#include <stddef.h>
#include <stdint.h>

typedef struct {
    size_t n;
    const size_t *row_ptr;
    const uint32_t *col_idx;
    const uint32_t *weights;
} CsrGraph;

typedef struct {
    uint32_t node;
    uint32_t dist;
} HeapItem;

/* Contrasts matrix/CSR layouts, linear/heap/bucket queues, early-stop, paths, counts, and bidirectional search. */

static uint32_t dijkstra_matrix_linear_scan(const uint32_t *mat, size_t n, size_t src, uint32_t *dist) {
    uint8_t seen[64] = {0};
    for (size_t i = 0; i < n; ++i) { dist[i] = UINT32_MAX; }
    dist[src] = 0u;
    for (size_t step = 0; step < n; ++step) {
        size_t u = n;
        uint32_t best = UINT32_MAX;
        for (size_t i = 0; i < n; ++i) {
            if (!seen[i] && dist[i] < best) { best = dist[i]; u = i; }
        }
        if (u == n) { break; }
        seen[u] = 1u;
        for (size_t v = 0; v < n; ++v) {
            uint32_t w = mat[u * n + v];
            if (w != UINT32_MAX && best <= UINT32_MAX - w && best + w < dist[v]) {
                dist[v] = best + w;
            }
        }
    }
    uint32_t sum = 0u;
    for (size_t i = 0; i < n; ++i) { sum += (dist[i] == UINT32_MAX) ? 0u : dist[i]; }
    return sum;
}

static uint32_t dijkstra_matrix_branchless_relax(const uint32_t *mat, size_t n, size_t src, uint32_t *dist) {
    uint8_t seen[64] = {0};
    for (size_t i = 0; i < n; ++i) { dist[i] = UINT32_MAX; }
    dist[src] = 0u;
    for (size_t step = 0; step < n; ++step) {
        size_t u = n;
        uint32_t best = UINT32_MAX;
        for (size_t i = 0; i < n; ++i) {
            if (!seen[i] && dist[i] < best) { best = dist[i]; u = i; }
        }
        if (u == n) { break; }
        seen[u] = 1u;
        for (size_t v = 0; v < n; ++v) {
            uint32_t w = mat[u * n + v];
            uint64_t cand = (uint64_t)best + (uint64_t)w;
            uint32_t bounded = (cand < (uint64_t)UINT32_MAX) ? (uint32_t)cand : UINT32_MAX;
            uint32_t mask = 0u - (uint32_t)(bounded < dist[v]);
            dist[v] = (bounded & mask) | (dist[v] & ~mask);
        }
    }
    uint32_t sum = 0u;
    for (size_t i = 0; i < n; ++i) { sum += (dist[i] == UINT32_MAX) ? 0u : dist[i]; }
    return sum;
}

static uint32_t dijkstra_matrix_early_stop(const uint32_t *mat, size_t n, size_t src, size_t dst) {
    uint32_t dist[64];
    uint8_t seen[64] = {0};
    for (size_t i = 0; i < n; ++i) { dist[i] = UINT32_MAX; }
    dist[src] = 0u;
    for (size_t step = 0; step < n; ++step) {
        size_t u = n;
        uint32_t best = UINT32_MAX;
        for (size_t i = 0; i < n; ++i) {
            if (!seen[i] && dist[i] < best) { best = dist[i]; u = i; }
        }
        if (u == n || u == dst) { break; }
        seen[u] = 1u;
        for (size_t v = 0; v < n; ++v) {
            uint32_t w = mat[u * n + v];
            if (w != UINT32_MAX && best <= UINT32_MAX - w && best + w < dist[v]) {
                dist[v] = best + w;
            }
        }
    }
    return dist[dst];
}

static uint32_t dijkstra_matrix_parent_path(const uint32_t *mat, size_t n, size_t src, size_t dst) {
    uint32_t dist[64], parent[64];
    uint8_t seen[64] = {0};
    for (size_t i = 0; i < n; ++i) { dist[i] = UINT32_MAX; parent[i] = (uint32_t)n; }
    dist[src] = 0u;
    for (size_t step = 0; step < n; ++step) {
        size_t u = n;
        uint32_t best = UINT32_MAX;
        for (size_t i = 0; i < n; ++i) {
            if (!seen[i] && dist[i] < best) { best = dist[i]; u = i; }
        }
        if (u == n || u == dst) { break; }
        seen[u] = 1u;
        for (size_t v = 0; v < n; ++v) {
            uint32_t w = mat[u * n + v];
            if (w != UINT32_MAX && best <= UINT32_MAX - w && best + w < dist[v]) {
                dist[v] = best + w; parent[v] = (uint32_t)u;
            }
        }
    }
    uint32_t hops = 0u;
    for (size_t cur = dst; cur != src && parent[cur] < n && hops < n; cur = parent[cur]) { ++hops; }
    return hops;
}

static uint32_t dijkstra_matrix_bitset_visited(const uint32_t *mat, size_t n, size_t src) {
    uint32_t dist[64];
    for (size_t i = 0; i < n; ++i) { dist[i] = UINT32_MAX; }
    dist[src] = 0u;
    uint64_t unsettled = (n >= 64u) ? UINT64_MAX : ((UINT64_C(1) << n) - 1u);
    while (unsettled != 0u) {
        size_t u = n;
        uint32_t best = UINT32_MAX;
        uint64_t rem = unsettled;
        for (size_t i = 0; rem != 0u && i < n; ++i, rem >>= 1u) {
            if ((rem & 1u) != 0u && dist[i] < best) { best = dist[i]; u = i; }
        }
        if (u == n) { break; }
        unsettled &= ~(UINT64_C(1) << u);
        for (size_t v = 0; v < n; ++v) {
            uint32_t w = mat[u * n + v];
            if (((unsettled >> v) & 1u) != 0u && w != UINT32_MAX && best <= UINT32_MAX - w && best + w < dist[v]) {
                dist[v] = best + w;
            }
        }
    }
    uint32_t sum = 0u;
    for (size_t i = 0; i < n; ++i) { sum ^= (dist[i] == UINT32_MAX) ? 0u : dist[i]; }
    return sum;
}

static uint32_t dijkstra_csr_binary_heap(const CsrGraph *g, size_t src, uint32_t *dist) {
    HeapItem heap[256];
    size_t hsz = 0;
    for (size_t i = 0; i < g->n; ++i) { dist[i] = UINT32_MAX; }
    dist[src] = 0u;
    heap[hsz++] = (HeapItem){(uint32_t)src, 0u};
    while (hsz > 0) {
        HeapItem top = heap[0];
        heap[0] = heap[--hsz];
        for (size_t i = 0;;) {
            size_t l = 2 * i + 1, r = 2 * i + 2, s = i;
            if (l < hsz && heap[l].dist < heap[s].dist) { s = l; }
            if (r < hsz && heap[r].dist < heap[s].dist) { s = r; }
            if (s == i) { break; }
            HeapItem t = heap[i]; heap[i] = heap[s]; heap[s] = t; i = s;
        }
        if (top.dist != dist[top.node]) { continue; }
        for (size_t e = g->row_ptr[top.node]; e < g->row_ptr[top.node + 1]; ++e) {
            uint32_t v = g->col_idx[e], w = g->weights[e];
            if (top.dist <= UINT32_MAX - w && top.dist + w < dist[v] && hsz < 256u) {
                dist[v] = top.dist + w;
                size_t i = hsz++;
                heap[i] = (HeapItem){v, dist[v]};
                while (i > 0 && heap[i].dist < heap[(i - 1) / 2].dist) {
                    HeapItem t = heap[i]; heap[i] = heap[(i - 1) / 2]; heap[(i - 1) / 2] = t; i = (i - 1) / 2;
                }
            }
        }
    }
    uint32_t sum = 0u;
    for (size_t i = 0; i < g->n; ++i) { sum += (dist[i] == UINT32_MAX) ? 0u : dist[i]; }
    return sum;
}

static uint32_t dijkstra_csr_binary_heap_early_stop(const CsrGraph *g, size_t src, size_t dst) {
    uint32_t dist[64];
    HeapItem heap[256];
    size_t hsz = 0;
    for (size_t i = 0; i < g->n; ++i) { dist[i] = UINT32_MAX; }
    dist[src] = 0u;
    heap[hsz++] = (HeapItem){(uint32_t)src, 0u};
    while (hsz > 0) {
        HeapItem top = heap[0];
        heap[0] = heap[--hsz];
        for (size_t i = 0;;) {
            size_t l = 2 * i + 1, r = 2 * i + 2, s = i;
            if (l < hsz && heap[l].dist < heap[s].dist) { s = l; }
            if (r < hsz && heap[r].dist < heap[s].dist) { s = r; }
            if (s == i) { break; }
            HeapItem t = heap[i]; heap[i] = heap[s]; heap[s] = t; i = s;
        }
        if (top.dist != dist[top.node]) { continue; }
        if ((size_t)top.node == dst) { return top.dist; }
        for (size_t e = g->row_ptr[top.node]; e < g->row_ptr[top.node + 1]; ++e) {
            uint32_t v = g->col_idx[e], w = g->weights[e];
            if (top.dist <= UINT32_MAX - w && top.dist + w < dist[v] && hsz < 256u) {
                dist[v] = top.dist + w;
                size_t i = hsz++;
                heap[i] = (HeapItem){v, dist[v]};
                while (i > 0 && heap[i].dist < heap[(i - 1) / 2].dist) {
                    HeapItem t = heap[i]; heap[i] = heap[(i - 1) / 2]; heap[(i - 1) / 2] = t; i = (i - 1) / 2;
                }
            }
        }
    }
    return dist[dst];
}

static uint32_t dijkstra_csr_four_ary_heap(const CsrGraph *g, size_t src) {
    uint32_t dist[64];
    HeapItem heap[256];
    size_t hsz = 0;
    for (size_t i = 0; i < g->n; ++i) { dist[i] = UINT32_MAX; }
    dist[src] = 0u;
    heap[hsz++] = (HeapItem){(uint32_t)src, 0u};
    while (hsz > 0) {
        HeapItem top = heap[0];
        heap[0] = heap[--hsz];
        for (size_t i = 0;;) {
            size_t s = i;
            for (size_t k = 1; k <= 4; ++k) {
                size_t c = 4 * i + k;
                if (c < hsz && heap[c].dist < heap[s].dist) { s = c; }
            }
            if (s == i) { break; }
            HeapItem t = heap[i]; heap[i] = heap[s]; heap[s] = t; i = s;
        }
        if (top.dist != dist[top.node]) { continue; }
        for (size_t e = g->row_ptr[top.node]; e < g->row_ptr[top.node + 1]; ++e) {
            uint32_t v = g->col_idx[e], w = g->weights[e];
            if (top.dist <= UINT32_MAX - w && top.dist + w < dist[v] && hsz < 256u) {
                dist[v] = top.dist + w;
                size_t i = hsz++;
                heap[i] = (HeapItem){v, dist[v]};
                while (i > 0 && heap[i].dist < heap[(i - 1) / 4].dist) {
                    HeapItem t = heap[i]; heap[i] = heap[(i - 1) / 4]; heap[(i - 1) / 4] = t; i = (i - 1) / 4;
                }
            }
        }
    }
    uint32_t sum = 0u;
    for (size_t i = 0; i < g->n; ++i) { sum += (dist[i] == UINT32_MAX) ? 0u : dist[i]; }
    return sum;
}

static uint32_t dijkstra_csr_dial_buckets(const CsrGraph *g, size_t src, uint32_t max_w) {
    uint32_t dist[64];
    int32_t head[32], next[64];
    uint32_t span = (max_w + 1u <= 32u) ? (max_w + 1u) : 32u;
    for (size_t i = 0; i < g->n; ++i) { dist[i] = UINT32_MAX; next[i] = -1; }
    for (uint32_t b = 0; b < span; ++b) { head[b] = -1; }
    dist[src] = 0u;
    head[0] = (int32_t)src;
    uint32_t cur = 0u, rem = 1u;
    while (rem > 0u) {
        while (head[cur % span] == -1) { ++cur; }
        uint32_t u = (uint32_t)head[cur % span];
        head[cur % span] = next[u];
        next[u] = -1;
        --rem;
        if (dist[u] != cur) { continue; }
        for (size_t e = g->row_ptr[u]; e < g->row_ptr[u + 1]; ++e) {
            uint32_t v = g->col_idx[e], w = g->weights[e];
            if (cur <= UINT32_MAX - w && cur + w < dist[v]) {
                dist[v] = cur + w;
                uint32_t slot = dist[v] % span;
                next[v] = head[slot];
                head[slot] = (int32_t)v;
                ++rem;
            }
        }
    }
    uint32_t sum = 0u;
    for (size_t i = 0; i < g->n; ++i) { sum += (dist[i] == UINT32_MAX) ? 0u : dist[i]; }
    return sum;
}

static uint32_t dijkstra_csr_two_level_buckets(const CsrGraph *g, size_t src) {
    uint32_t dist[64];
    int32_t fine[16], next[64];
    uint8_t queued[64] = {0};
    for (size_t i = 0; i < g->n; ++i) { dist[i] = UINT32_MAX; next[i] = -1; }
    dist[src] = 0u; queued[src] = 1u;
    uint32_t base = 0u, active = 1u;
    while (active > 0u) {
        for (size_t b = 0; b < 16u; ++b) { fine[b] = -1; }
        uint32_t next_base = UINT32_MAX;
        for (size_t i = 0; i < g->n; ++i) {
            if (!queued[i]) { continue; }
            if (dist[i] < base + 16u) {
                uint32_t slot = dist[i] - base;
                next[i] = fine[slot]; fine[slot] = (int32_t)i;
            } else if (dist[i] < next_base) { next_base = dist[i]; }
        }
        for (size_t b = 0; b < 16u; ++b) {
            while (fine[b] != -1) {
                uint32_t u = (uint32_t)fine[b]; fine[b] = next[u];
                if (!queued[u]) { continue; }
                queued[u] = 0u; --active;
                for (size_t e = g->row_ptr[u]; e < g->row_ptr[u + 1]; ++e) {
                    uint32_t v = g->col_idx[e], w = g->weights[e];
                    if (dist[u] <= UINT32_MAX - w && dist[u] + w < dist[v]) {
                        dist[v] = dist[u] + w;
                        if (!queued[v]) { queued[v] = 1u; ++active; }
                        if (dist[v] < base + 16u) { uint32_t s = dist[v] - base; next[v] = fine[s]; fine[s] = (int32_t)v; }
                    }
                }
            }
        }
        base = (next_base == UINT32_MAX) ? (base + 16u) : next_base;
    }
    uint32_t sum = 0u;
    for (size_t i = 0; i < g->n; ++i) { sum += (dist[i] == UINT32_MAX) ? 0u : dist[i]; }
    return sum;
}

static uint32_t dijkstra_csr_count_shortest_paths(const CsrGraph *g, size_t src, size_t dst) {
    uint32_t dist[64], ways[64] = {0};
    uint8_t seen[64] = {0};
    const uint32_t mod = 1000000007u;
    for (size_t i = 0; i < g->n; ++i) { dist[i] = UINT32_MAX; }
    dist[src] = 0u; ways[src] = 1u;
    for (size_t step = 0; step < g->n; ++step) {
        size_t u = g->n;
        uint32_t best = UINT32_MAX;
        for (size_t i = 0; i < g->n; ++i) {
            if (!seen[i] && dist[i] < best) { best = dist[i]; u = i; }
        }
        if (u == g->n) { break; }
        seen[u] = 1u;
        for (size_t e = g->row_ptr[u]; e < g->row_ptr[u + 1]; ++e) {
            uint32_t v = g->col_idx[e], w = g->weights[e];
            if (best <= UINT32_MAX - w) {
                uint32_t cand = best + w;
                if (cand < dist[v]) { dist[v] = cand; ways[v] = ways[u]; }
                else if (cand == dist[v]) { ways[v] = (ways[v] + ways[u]) % mod; }
            }
        }
    }
    return ways[dst];
}

static uint32_t dijkstra_csr_bidirectional_meet(const CsrGraph *fg, const CsrGraph *rg, size_t src, size_t dst) {
    uint32_t df[64], db[64];
    uint8_t sf[64] = {0}, sb[64] = {0};
    for (size_t i = 0; i < fg->n; ++i) { df[i] = UINT32_MAX; db[i] = UINT32_MAX; }
    df[src] = 0u; db[dst] = 0u;
    uint32_t mu = UINT32_MAX;
    for (size_t step = 0; step < fg->n; ++step) {
        size_t uf = fg->n, ub = fg->n;
        uint32_t bf = UINT32_MAX, bb = UINT32_MAX;
        for (size_t i = 0; i < fg->n; ++i) {
            if (!sf[i] && df[i] < bf) { bf = df[i]; uf = i; }
            if (!sb[i] && db[i] < bb) { bb = db[i]; ub = i; }
        }
        if (uf == fg->n && ub == fg->n) { break; }
        if (bf <= bb && uf != fg->n) {
            sf[uf] = 1u;
            for (size_t e = fg->row_ptr[uf]; e < fg->row_ptr[uf + 1]; ++e) {
                uint32_t v = fg->col_idx[e], w = fg->weights[e];
                if (bf <= UINT32_MAX - w && bf + w < df[v]) { df[v] = bf + w; }
                if (db[v] != UINT32_MAX && df[v] <= UINT32_MAX - db[v] && df[v] + db[v] < mu) { mu = df[v] + db[v]; }
            }
        } else if (ub != fg->n) {
            sb[ub] = 1u;
            for (size_t e = rg->row_ptr[ub]; e < rg->row_ptr[ub + 1]; ++e) {
                uint32_t v = rg->col_idx[e], w = rg->weights[e];
                if (bb <= UINT32_MAX - w && bb + w < db[v]) { db[v] = bb + w; }
                if (df[v] != UINT32_MAX && df[v] <= UINT32_MAX - db[v] && df[v] + db[v] < mu) { mu = df[v] + db[v]; }
            }
        }
        if (mu != UINT32_MAX && bf != UINT32_MAX && bb != UINT32_MAX && bf + bb >= mu) { break; }
    }
    return mu;
}

int main(int argc, char **argv) {
    const size_t n = 16;
    uint32_t mat[256];
    uint32_t seed = (uint32_t)argc + ((argc > 0 && argv[0] != NULL) ? (uint32_t)(unsigned char)argv[0][0] : 0u);
    for (size_t i = 0; i < n * n; ++i) { mat[i] = UINT32_MAX; }
    size_t row_ptr[17], r_row_ptr[17];
    uint32_t col_idx[64], weights[64], r_col_idx[64], r_weights[64];
    size_t ecnt = 0, rdeg[16] = {0};
    for (size_t u = 0; u < n; ++u) {
        row_ptr[u] = ecnt;
        mat[u * n + u] = 0u;
        for (size_t k = 1; k <= 3; ++k) {
            size_t v = (u + k + (size_t)((seed + (uint32_t)u) % 2u)) % n;
            uint32_t w = 1u + ((seed + (uint32_t)(u * 3u + k * 5u)) % 11u);
            if (v != u && mat[u * n + v] == UINT32_MAX) {
                mat[u * n + v] = w; col_idx[ecnt] = (uint32_t)v; weights[ecnt] = w; ++ecnt; ++rdeg[v];
            }
        }
    }
    row_ptr[n] = ecnt;
    r_row_ptr[0] = 0;
    for (size_t v = 0; v < n; ++v) { r_row_ptr[v + 1] = r_row_ptr[v] + rdeg[v]; rdeg[v] = r_row_ptr[v]; }
    for (size_t u = 0; u < n; ++u) {
        for (size_t e = row_ptr[u]; e < row_ptr[u + 1]; ++e) {
            size_t pos = rdeg[col_idx[e]]++; r_col_idx[pos] = (uint32_t)u; r_weights[pos] = weights[e];
        }
    }
    CsrGraph fg = {n, row_ptr, col_idx, weights};
    CsrGraph rg = {n, r_row_ptr, r_col_idx, r_weights};
    uint32_t d1[16], d2[16], d3[16];
    uint32_t acc = 0u;
    acc ^= dijkstra_matrix_linear_scan(mat, n, 0, d1);
    acc ^= dijkstra_matrix_branchless_relax(mat, n, 0, d2);
    acc ^= dijkstra_matrix_early_stop(mat, n, 0, 11);
    acc ^= dijkstra_matrix_parent_path(mat, n, 0, 11);
    acc ^= dijkstra_matrix_bitset_visited(mat, n, 0);
    acc ^= dijkstra_csr_binary_heap(&fg, 0, d3);
    acc ^= dijkstra_csr_binary_heap_early_stop(&fg, 0, 11);
    acc ^= dijkstra_csr_four_ary_heap(&fg, 0);
    acc ^= dijkstra_csr_dial_buckets(&fg, 0, 12u);
    acc ^= dijkstra_csr_two_level_buckets(&fg, 0);
    acc ^= dijkstra_csr_count_shortest_paths(&fg, 0, 11);
    acc ^= dijkstra_csr_bidirectional_meet(&fg, &rg, 0, 11);
    acc ^= (uint32_t)((argc > 0 && argv[0] != NULL && argv[0][0] == 0) ? 1 : 0);
    return (int)(acc & 0x7fu);
}
