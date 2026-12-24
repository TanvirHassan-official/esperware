#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t n;
    uint32_t m;
    const uint32_t *u;
    const uint32_t *v;
} CcEdgeList;

typedef struct {
    uint32_t n;
    const uint32_t *offsets;
    const uint32_t *targets;
} CcCsr;

/* Variants contrast BFS/DFS (matrix & CSR), DSU (compression/halving/splitting), bitset, and label propagation. */

uint32_t cc_bfs_adj(const uint8_t *adj, uint32_t n, uint32_t *label) {
    uint32_t queue[64];
    uint32_t comps = 0u;
    if (n > 64u) { return 0u; }
    for (uint32_t i = 0u; i < n; ++i) { label[i] = UINT32_MAX; }
    for (uint32_t s = 0u; s < n; ++s) {
        if (label[s] != UINT32_MAX) { continue; }
        uint32_t head = 0u, tail = 0u;
        label[s] = comps;
        queue[tail++] = s;
        while (head < tail) {
            uint32_t u = queue[head++];
            for (uint32_t v = 0u; v < n; ++v) {
                if (adj[(size_t)u * n + v] != 0u && label[v] == UINT32_MAX) {
                    label[v] = comps;
                    queue[tail++] = v;
                }
            }
        }
        ++comps;
    }
    return comps;
}

uint32_t cc_dfs_iter_adj(const uint8_t *adj, uint32_t n, uint32_t *label) {
    uint32_t stack[64];
    uint32_t comps = 0u;
    if (n > 64u) { return 0u; }
    for (uint32_t i = 0u; i < n; ++i) { label[i] = UINT32_MAX; }
    for (uint32_t s = 0u; s < n; ++s) {
        if (label[s] != UINT32_MAX) { continue; }
        uint32_t top = 0u;
        label[s] = comps;
        stack[top++] = s;
        while (top > 0u) {
            uint32_t u = stack[--top];
            for (uint32_t v = 0u; v < n; ++v) {
                if (adj[(size_t)u * n + v] != 0u && label[v] == UINT32_MAX) {
                    label[v] = comps;
                    stack[top++] = v;
                }
            }
        }
        ++comps;
    }
    return comps;
}

uint32_t cc_bfs_csr(const CcCsr *g, uint32_t *label) {
    uint32_t queue[64];
    uint32_t comps = 0u;
    if (g->n > 64u) { return 0u; }
    for (uint32_t i = 0u; i < g->n; ++i) { label[i] = UINT32_MAX; }
    for (uint32_t s = 0u; s < g->n; ++s) {
        if (label[s] != UINT32_MAX) { continue; }
        uint32_t head = 0u, tail = 0u;
        label[s] = comps;
        queue[tail++] = s;
        while (head < tail) {
            uint32_t u = queue[head++];
            for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
                uint32_t v = g->targets[e];
                if (label[v] == UINT32_MAX) {
                    label[v] = comps;
                    queue[tail++] = v;
                }
            }
        }
        ++comps;
    }
    return comps;
}

uint32_t cc_dfs_iter_csr(const CcCsr *g, uint32_t *label) {
    uint32_t stack[64];
    uint32_t comps = 0u;
    if (g->n > 64u) { return 0u; }
    for (uint32_t i = 0u; i < g->n; ++i) { label[i] = UINT32_MAX; }
    for (uint32_t s = 0u; s < g->n; ++s) {
        if (label[s] != UINT32_MAX) { continue; }
        uint32_t top = 0u;
        label[s] = comps;
        stack[top++] = s;
        while (top > 0u) {
            uint32_t u = stack[--top];
            for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
                uint32_t v = g->targets[e];
                if (label[v] == UINT32_MAX) {
                    label[v] = comps;
                    stack[top++] = v;
                }
            }
        }
        ++comps;
    }
    return comps;
}

uint32_t cc_dsu_path_compress_rank(const CcEdgeList *edges, uint32_t *parent) {
    uint8_t rank[64] = {0};
    uint32_t comps = edges->n;
    if (edges->n > 64u) { return 0u; }
    for (uint32_t i = 0u; i < edges->n; ++i) { parent[i] = i; }
    for (uint32_t e = 0u; e < edges->m; ++e) {
        uint32_t ru = edges->u[e], rv = edges->v[e];
        while (parent[ru] != ru) { ru = parent[ru]; }
        for (uint32_t x = edges->u[e]; x != ru; ) {
            uint32_t nxt = parent[x];
            parent[x] = ru;
            x = nxt;
        }
        while (parent[rv] != rv) { rv = parent[rv]; }
        for (uint32_t x = edges->v[e]; x != rv; ) {
            uint32_t nxt = parent[x];
            parent[x] = rv;
            x = nxt;
        }
        if (ru != rv) {
            if (rank[ru] < rank[rv]) { uint32_t t = ru; ru = rv; rv = t; }
            parent[rv] = ru;
            if (rank[ru] == rank[rv]) { ++rank[ru]; }
            --comps;
        }
    }
    return comps;
}

uint32_t cc_dsu_path_halving_size(const CcEdgeList *edges, uint32_t *parent) {
    uint32_t size[64];
    uint32_t comps = edges->n;
    if (edges->n > 64u) { return 0u; }
    for (uint32_t i = 0u; i < edges->n; ++i) { parent[i] = i; size[i] = 1u; }
    for (uint32_t e = 0u; e < edges->m; ++e) {
        uint32_t ru = edges->u[e], rv = edges->v[e];
        while (parent[ru] != ru) {
            parent[ru] = parent[parent[ru]];
            ru = parent[ru];
        }
        while (parent[rv] != rv) {
            parent[rv] = parent[parent[rv]];
            rv = parent[rv];
        }
        if (ru != rv) {
            if (size[ru] < size[rv]) { uint32_t t = ru; ru = rv; rv = t; }
            parent[rv] = ru;
            size[ru] += size[rv];
            --comps;
        }
    }
    return comps;
}

uint32_t cc_dsu_path_splitting(const CcEdgeList *edges, uint32_t *parent) {
    uint32_t comps = edges->n;
    if (edges->n > 64u) { return 0u; }
    for (uint32_t i = 0u; i < edges->n; ++i) { parent[i] = i; }
    for (uint32_t e = 0u; e < edges->m; ++e) {
        uint32_t ru = edges->u[e], rv = edges->v[e];
        while (parent[ru] != ru) {
            uint32_t nxt = parent[ru];
            parent[ru] = parent[nxt];
            ru = nxt;
        }
        while (parent[rv] != rv) {
            uint32_t nxt = parent[rv];
            parent[rv] = parent[nxt];
            rv = nxt;
        }
        if (ru != rv) {
            if (ru < rv) { parent[rv] = ru; } else { parent[ru] = rv; }
            --comps;
        }
    }
    return comps;
}

uint32_t cc_dsu_upper_matrix(const uint8_t *adj, uint32_t n) {
    uint32_t parent[64];
    uint32_t comps = n;
    if (n > 64u) { return 0u; }
    for (uint32_t i = 0u; i < n; ++i) { parent[i] = i; }
    for (uint32_t u = 0u; u < n; ++u) {
        for (uint32_t v = u + 1u; v < n; ++v) {
            if (adj[(size_t)u * n + v] == 0u) { continue; }
            uint32_t ru = u, rv = v;
            while (parent[ru] != ru) { ru = parent[ru]; }
            while (parent[rv] != rv) { rv = parent[rv]; }
            if (ru != rv) {
                parent[rv] = ru;
                --comps;
            }
        }
    }
    return comps;
}

uint32_t cc_bitset_bfs(const uint64_t *rows, uint32_t n, uint32_t *label) {
    uint64_t unvisited = (n >= 64u) ? ~UINT64_C(0) : ((UINT64_C(1) << n) - 1u);
    uint32_t comps = 0u;
    if (n > 64u) { return 0u; }
    while (unvisited != 0u) {
        uint32_t s = 0u;
        while (((unvisited >> s) & 1u) == 0u) { ++s; }
        uint64_t frontier = UINT64_C(1) << s;
        unvisited &= ~frontier;
        while (frontier != 0u) {
            uint64_t next = 0u;
            for (uint32_t u = 0u; u < n; ++u) {
                if (((frontier >> u) & 1u) != 0u) {
                    label[u] = comps;
                    next |= rows[u];
                }
            }
            frontier = next & unvisited;
            unvisited &= ~frontier;
        }
        ++comps;
    }
    return comps;
}

uint32_t cc_label_propagation(const uint8_t *adj, uint32_t n, uint32_t *label) {
    if (n > 64u) { return 0u; }
    for (uint32_t i = 0u; i < n; ++i) { label[i] = i; }
    uint32_t changed = 1u;
    while (changed != 0u) {
        changed = 0u;
        for (uint32_t u = 0u; u < n; ++u) {
            uint32_t best = label[u];
            for (uint32_t v = 0u; v < n; ++v) {
                if (adj[(size_t)u * n + v] != 0u && label[v] < best) {
                    best = label[v];
                }
            }
            if (best < label[u]) {
                label[u] = best;
                changed = 1u;
            }
        }
    }
    uint32_t comps = 0u;
    for (uint32_t i = 0u; i < n; ++i) {
        if (label[i] == i) { ++comps; }
    }
    return comps;
}

uint32_t cc_largest_component_size_csr(const CcCsr *g) {
    uint8_t seen[64] = {0};
    uint32_t queue[64];
    uint32_t best = 0u;
    if (g->n > 64u) { return 0u; }
    for (uint32_t s = 0u; s < g->n; ++s) {
        if (seen[s] != 0u) { continue; }
        uint32_t head = 0u, tail = 0u;
        seen[s] = 1u;
        queue[tail++] = s;
        while (head < tail) {
            uint32_t u = queue[head++];
            for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
                uint32_t v = g->targets[e];
                if (seen[v] == 0u) {
                    seen[v] = 1u;
                    queue[tail++] = v;
                }
            }
        }
        if (tail > best) { best = tail; }
    }
    return best;
}

uint32_t cc_canonical_relabel(uint32_t *label, uint32_t n) {
    uint32_t map[64];
    uint32_t next_id = 0u;
    if (n > 64u) { return 0u; }
    for (uint32_t i = 0u; i < n; ++i) { map[i] = UINT32_MAX; }
    for (uint32_t i = 0u; i < n; ++i) {
        uint32_t id = label[i];
        if (id < n) {
            if (map[id] == UINT32_MAX) { map[id] = next_id++; }
            label[i] = map[id];
        }
    }
    return next_id;
}

int main(int argc, char **argv) {
    const uint32_t n = 20u;
    uint32_t seed = (argc > 0 && argv[0] != NULL) ? (uint32_t)(unsigned char)argv[0][0] : 0u;
    seed ^= (uint32_t)argc * 19u;

    uint8_t adj[20 * 20] = {0};
    uint64_t rows[20] = {0};
    uint32_t eu[20 * 10], ev[20 * 10];
    uint32_t m = 0u;
    for (uint32_t u = 0u; u < n; ++u) {
        for (uint32_t v = u + 1u; v < n; ++v) {
            if ((u % 4u) == (v % 4u) && ((u + v + seed) % 2u) == 0u) {
                adj[(size_t)u * n + v] = 1u;
                adj[(size_t)v * n + u] = 1u;
                rows[u] |= UINT64_C(1) << v;
                rows[v] |= UINT64_C(1) << u;
                eu[m] = u;
                ev[m] = v;
                ++m;
            }
        }
    }
    uint32_t offsets[21] = {0};
    uint32_t targets[20 * 20];
    uint32_t ecnt = 0u;
    for (uint32_t u = 0u; u < n; ++u) {
        offsets[u] = ecnt;
        for (uint32_t v = 0u; v < n; ++v) {
            if (adj[(size_t)u * n + v] != 0u) { targets[ecnt++] = v; }
        }
    }
    offsets[n] = ecnt;
    CcCsr csr = {n, offsets, targets};
    CcEdgeList el = {n, m, eu, ev};

    uint32_t lbl[20] = {0};
    uint32_t acc = 0u;
    acc += cc_bfs_adj(adj, n, lbl) * 3u + lbl[n - 1u];
    acc += cc_dfs_iter_adj(adj, n, lbl) * 5u + lbl[1];
    acc += cc_bfs_csr(&csr, lbl) * 7u + lbl[2];
    acc += cc_dfs_iter_csr(&csr, lbl) * 11u + lbl[3];
    acc += cc_dsu_path_compress_rank(&el, lbl) * 13u;
    acc += cc_dsu_path_halving_size(&el, lbl) * 17u;
    acc += cc_dsu_path_splitting(&el, lbl) * 19u;
    acc += cc_dsu_upper_matrix(adj, n) * 23u;
    acc += cc_bitset_bfs(rows, n, lbl) * 29u + lbl[4];
    acc += cc_label_propagation(adj, n, lbl) * 31u + lbl[5];
    acc += cc_canonical_relabel(lbl, n) * 37u + lbl[n - 1u];
    acc += cc_largest_component_size_csr(&csr) * 41u;
    acc += (uint32_t)(argv[0][0] == 0);
    return (int)(acc & 0x7fu);
}
