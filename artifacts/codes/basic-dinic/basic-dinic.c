#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t to;
    uint32_t rev;
    uint32_t next;
    int64_t cap;
} DnEdge;

typedef struct {
    size_t n;
    uint32_t head[20];
    DnEdge edges[256];
    uint32_t count;
} DnGraph;

typedef struct {
    size_t n;
    uint32_t offsets[21];
    uint32_t to[256];
    uint32_t rev[256];
    int64_t cap[256];
} DnCsr;

/* Contrasts matrix vs edge list vs CSR, current-arc pointer, iterative DFS, scaling, and unit network. */

static void dn_build_graph(const int64_t *cap, size_t n, DnGraph *g) {
    g->n = n;
    g->count = 0u;
    for (size_t i = 0u; i < n; i++) {
        g->head[i] = UINT32_MAX;
    }
    for (size_t u = 0u; u < n; u++) {
        for (size_t v = 0u; v < n; v++) {
            if (cap[u * n + v] > 0) {
                uint32_t fwd = g->count++;
                uint32_t bwd = g->count++;
                g->edges[fwd] = (DnEdge){(uint32_t)v, bwd, g->head[u], cap[u * n + v]};
                g->edges[bwd] = (DnEdge){(uint32_t)u, fwd, g->head[v], 0};
                g->head[u] = fwd;
                g->head[v] = bwd;
            }
        }
    }
}

static bool dn_bfs_mat(const int64_t *res, size_t n, size_t s, size_t t, int32_t *lvl, int64_t min_cap) {
    uint32_t q[16];
    for (size_t i = 0u; i < n; i++) {
        lvl[i] = -1;
    }
    size_t head = 0u;
    size_t tail = 0u;
    lvl[s] = 0;
    q[tail++] = (uint32_t)s;
    while (head < tail) {
        size_t u = q[head++];
        for (size_t v = 0u; v < n; v++) {
            if (lvl[v] < 0 && res[u * n + v] >= min_cap && res[u * n + v] > 0) {
                lvl[v] = lvl[u] + 1;
                q[tail++] = (uint32_t)v;
            }
        }
    }
    return lvl[t] >= 0;
}

static bool dn_bfs_edges(const DnGraph *g, size_t s, size_t t, int32_t *lvl, int64_t min_cap) {
    uint32_t q[20];
    for (size_t i = 0u; i < g->n; i++) {
        lvl[i] = -1;
    }
    size_t head = 0u;
    size_t tail = 0u;
    lvl[s] = 0;
    q[tail++] = (uint32_t)s;
    while (head < tail) {
        uint32_t u = q[head++];
        for (uint32_t e = g->head[u]; e != UINT32_MAX; e = g->edges[e].next) {
            uint32_t v = g->edges[e].to;
            if (lvl[v] < 0 && g->edges[e].cap >= min_cap && g->edges[e].cap > 0) {
                lvl[v] = lvl[u] + 1;
                q[tail++] = v;
            }
        }
    }
    return lvl[t] >= 0;
}

static int64_t dn_dfs_mat_no_ptr(int64_t *res, size_t n, size_t u, size_t t, int64_t pushed, const int32_t *lvl, int64_t min_cap) {
    if (pushed == 0 || u == t) {
        return pushed;
    }
    for (size_t v = 0u; v < n; v++) {
        int64_t c = res[u * n + v];
        if (lvl[v] == lvl[u] + 1 && c >= min_cap && c > 0) {
            int64_t lim = (pushed < c) ? pushed : c;
            int64_t tr = dn_dfs_mat_no_ptr(res, n, v, t, lim, lvl, min_cap);
            if (tr > 0) {
                res[u * n + v] -= tr;
                res[v * n + u] += tr;
                return tr;
            }
        }
    }
    return 0;
}

static int64_t dn_matrix_no_ptr(const int64_t *cap, size_t n, size_t s, size_t t) {
    int64_t res[256];
    int32_t lvl[16];
    for (size_t i = 0u; i < n * n; i++) {
        res[i] = cap[i];
    }
    int64_t flow = 0;
    while (dn_bfs_mat(res, n, s, t, lvl, 1)) {
        for (;;) {
            int64_t tr = dn_dfs_mat_no_ptr(res, n, s, t, INT64_MAX / 4, lvl, 1);
            if (tr == 0) {
                break;
            }
            flow += tr;
        }
    }
    return flow;
}

static int64_t dn_dfs_mat_ptr(int64_t *res, size_t n, size_t u, size_t t, int64_t pushed, const int32_t *lvl, size_t *ptr, int64_t min_cap) {
    if (pushed == 0 || u == t) {
        return pushed;
    }
    for (; ptr[u] < n; ptr[u]++) {
        size_t v = ptr[u];
        int64_t c = res[u * n + v];
        if (lvl[v] == lvl[u] + 1 && c >= min_cap && c > 0) {
            int64_t lim = (pushed < c) ? pushed : c;
            int64_t tr = dn_dfs_mat_ptr(res, n, v, t, lim, lvl, ptr, min_cap);
            if (tr > 0) {
                res[u * n + v] -= tr;
                res[v * n + u] += tr;
                return tr;
            }
        }
    }
    return 0;
}

static int64_t dn_matrix_cur_ptr(const int64_t *cap, size_t n, size_t s, size_t t) {
    int64_t res[256];
    int32_t lvl[16];
    for (size_t i = 0u; i < n * n; i++) {
        res[i] = cap[i];
    }
    int64_t flow = 0;
    while (dn_bfs_mat(res, n, s, t, lvl, 1)) {
        size_t ptr[16] = {0};
        for (;;) {
            int64_t tr = dn_dfs_mat_ptr(res, n, s, t, INT64_MAX / 4, lvl, ptr, 1);
            if (tr == 0) {
                break;
            }
            flow += tr;
        }
    }
    return flow;
}

static int64_t dn_dfs_edges_no_ptr(DnGraph *g, uint32_t u, uint32_t t, int64_t pushed, const int32_t *lvl, int64_t min_cap) {
    if (pushed == 0 || u == t) {
        return pushed;
    }
    for (uint32_t e = g->head[u]; e != UINT32_MAX; e = g->edges[e].next) {
        uint32_t v = g->edges[e].to;
        int64_t c = g->edges[e].cap;
        if (lvl[v] == lvl[u] + 1 && c >= min_cap && c > 0) {
            int64_t lim = (pushed < c) ? pushed : c;
            int64_t tr = dn_dfs_edges_no_ptr(g, v, t, lim, lvl, min_cap);
            if (tr > 0) {
                g->edges[e].cap -= tr;
                g->edges[g->edges[e].rev].cap += tr;
                return tr;
            }
        }
    }
    return 0;
}

static int64_t dn_edges_no_ptr(const int64_t *cap, size_t n, size_t s, size_t t) {
    DnGraph g;
    dn_build_graph(cap, n, &g);
    int32_t lvl[20];
    int64_t flow = 0;
    while (dn_bfs_edges(&g, s, t, lvl, 1)) {
        for (;;) {
            int64_t tr = dn_dfs_edges_no_ptr(&g, (uint32_t)s, (uint32_t)t, INT64_MAX / 4, lvl, 1);
            if (tr == 0) {
                break;
            }
            flow += tr;
        }
    }
    return flow;
}

static int64_t dn_dfs_edges_ptr(DnGraph *g, uint32_t u, uint32_t t, int64_t pushed, const int32_t *lvl, uint32_t *ptr, int64_t min_cap) {
    if (pushed == 0 || u == t) {
        return pushed;
    }
    for (uint32_t e = ptr[u]; e != UINT32_MAX; e = g->edges[e].next) {
        ptr[u] = e;
        uint32_t v = g->edges[e].to;
        int64_t c = g->edges[e].cap;
        if (lvl[v] == lvl[u] + 1 && c >= min_cap && c > 0) {
            int64_t lim = (pushed < c) ? pushed : c;
            int64_t tr = dn_dfs_edges_ptr(g, v, t, lim, lvl, ptr, min_cap);
            if (tr > 0) {
                g->edges[e].cap -= tr;
                g->edges[g->edges[e].rev].cap += tr;
                return tr;
            }
        }
    }
    ptr[u] = UINT32_MAX;
    return 0;
}

static int64_t dn_edges_cur_ptr(const int64_t *cap, size_t n, size_t s, size_t t) {
    DnGraph g;
    dn_build_graph(cap, n, &g);
    int32_t lvl[20];
    uint32_t ptr[20];
    int64_t flow = 0;
    while (dn_bfs_edges(&g, s, t, lvl, 1)) {
        for (size_t i = 0u; i < n; i++) {
            ptr[i] = g.head[i];
        }
        for (;;) {
            int64_t tr = dn_dfs_edges_ptr(&g, (uint32_t)s, (uint32_t)t, INT64_MAX / 4, lvl, ptr, 1);
            if (tr == 0) {
                break;
            }
            flow += tr;
        }
    }
    return flow;
}

static int64_t dn_edges_iter_dfs(const int64_t *cap, size_t n, size_t s, size_t t) {
    DnGraph g;
    dn_build_graph(cap, n, &g);
    int32_t lvl[20];
    uint32_t ptr[20];
    int64_t flow = 0;
    while (dn_bfs_edges(&g, s, t, lvl, 1)) {
        for (size_t i = 0u; i < n; i++) {
            ptr[i] = g.head[i];
        }
        uint32_t path_e[20];
        uint32_t path_v[20];
        size_t top = 0u;
        path_v[top] = (uint32_t)s;
        for (;;) {
            uint32_t u = path_v[top];
            if (u == t) {
                int64_t bot = INT64_MAX / 4;
                for (size_t i = 0u; i < top; i++) {
                    if (g.edges[path_e[i]].cap < bot) {
                        bot = g.edges[path_e[i]].cap;
                    }
                }
                for (size_t i = 0u; i < top; i++) {
                    uint32_t e = path_e[i];
                    g.edges[e].cap -= bot;
                    g.edges[g.edges[e].rev].cap += bot;
                }
                flow += bot;
                top = 0u;
                continue;
            }
            uint32_t e = ptr[u];
            while (e != UINT32_MAX && !(lvl[g.edges[e].to] == lvl[u] + 1 && g.edges[e].cap > 0)) {
                e = g.edges[e].next;
            }
            ptr[u] = e;
            if (e != UINT32_MAX) {
                path_e[top] = e;
                path_v[++top] = g.edges[e].to;
            } else {
                lvl[u] = -1;
                if (top == 0u) {
                    break;
                }
                top--;
            }
        }
    }
    return flow;
}

static int64_t dn_csr_dfs(DnCsr *g, uint32_t u, uint32_t t, int64_t pushed, const int32_t *lvl, uint32_t *ptr) {
    if (pushed == 0 || u == t) {
        return pushed;
    }
    for (; ptr[u] < g->offsets[u + 1u]; ptr[u]++) {
        uint32_t e = ptr[u];
        uint32_t v = g->to[e];
        if (lvl[v] == lvl[u] + 1 && g->cap[e] > 0) {
            int64_t lim = (pushed < g->cap[e]) ? pushed : g->cap[e];
            int64_t tr = dn_csr_dfs(g, v, t, lim, lvl, ptr);
            if (tr > 0) {
                g->cap[e] -= tr;
                g->cap[g->rev[e]] += tr;
                return tr;
            }
        }
    }
    return 0;
}

static int64_t dn_csr_cur_ptr(const int64_t *cap, size_t n, size_t s, size_t t) {
    DnCsr g = {0};
    g.n = n;
    uint32_t rev_map[256] = {0};
    uint32_t pos = 0u;
    for (size_t u = 0u; u < n; u++) {
        g.offsets[u] = pos;
        for (size_t v = 0u; v < n; v++) {
            if (cap[u * n + v] > 0 || cap[v * n + u] > 0) {
                rev_map[u * n + v] = pos;
                g.to[pos] = (uint32_t)v;
                g.cap[pos] = cap[u * n + v];
                pos++;
            }
        }
    }
    g.offsets[n] = pos;
    for (size_t u = 0u; u < n; u++) {
        for (uint32_t e = g.offsets[u]; e < g.offsets[u + 1u]; e++) {
            g.rev[e] = rev_map[(size_t)g.to[e] * n + u];
        }
    }
    int32_t lvl[20];
    uint32_t ptr[20];
    uint32_t q[20];
    int64_t flow = 0;
    for (;;) {
        for (size_t i = 0u; i < n; i++) {
            lvl[i] = -1;
            ptr[i] = g.offsets[i];
        }
        size_t head = 0u;
        size_t tail = 0u;
        lvl[s] = 0;
        q[tail++] = (uint32_t)s;
        while (head < tail) {
            uint32_t u = q[head++];
            for (uint32_t e = g.offsets[u]; e < g.offsets[u + 1u]; e++) {
                uint32_t v = g.to[e];
                if (lvl[v] < 0 && g.cap[e] > 0) {
                    lvl[v] = lvl[u] + 1;
                    q[tail++] = v;
                }
            }
        }
        if (lvl[t] < 0) {
            break;
        }
        for (;;) {
            int64_t tr = dn_csr_dfs(&g, (uint32_t)s, (uint32_t)t, INT64_MAX / 4, lvl, ptr);
            if (tr == 0) {
                break;
            }
            flow += tr;
        }
    }
    return flow;
}

static int64_t dn_cap_scaling_edges(const int64_t *cap, size_t n, size_t s, size_t t) {
    DnGraph g;
    dn_build_graph(cap, n, &g);
    int64_t max_c = 0;
    for (size_t i = 0u; i < n * n; i++) {
        if (cap[i] > max_c) {
            max_c = cap[i];
        }
    }
    int64_t delta = 1;
    while (delta <= max_c / 2) {
        delta *= 2;
    }
    int32_t lvl[20];
    uint32_t ptr[20];
    int64_t flow = 0;
    while (delta > 0) {
        while (dn_bfs_edges(&g, s, t, lvl, delta)) {
            for (size_t i = 0u; i < n; i++) {
                ptr[i] = g.head[i];
            }
            for (;;) {
                int64_t tr = dn_dfs_edges_ptr(&g, (uint32_t)s, (uint32_t)t, INT64_MAX / 4, lvl, ptr, delta);
                if (tr == 0) {
                    break;
                }
                flow += tr;
            }
        }
        delta /= 2;
    }
    return flow;
}

static int64_t dn_cap_scaling_matrix(const int64_t *cap, size_t n, size_t s, size_t t) {
    int64_t res[256];
    int64_t max_c = 0;
    for (size_t i = 0u; i < n * n; i++) {
        res[i] = cap[i];
        if (cap[i] > max_c) {
            max_c = cap[i];
        }
    }
    int64_t delta = 1;
    while (delta <= max_c / 2) {
        delta *= 2;
    }
    int32_t lvl[16];
    int64_t flow = 0;
    while (delta > 0) {
        while (dn_bfs_mat(res, n, s, t, lvl, delta)) {
            size_t ptr[16] = {0};
            for (;;) {
                int64_t tr = dn_dfs_mat_ptr(res, n, s, t, INT64_MAX / 4, lvl, ptr, delta);
                if (tr == 0) {
                    break;
                }
                flow += tr;
            }
        }
        delta /= 2;
    }
    return flow;
}

static int64_t dn_unit_network_edges(const int64_t *cap, size_t n, size_t s, size_t t) {
    int64_t unit[256] = {0};
    for (size_t i = 0u; i < n * n; i++) {
        unit[i] = (cap[i] > 0) ? 1 : 0;
    }
    return dn_edges_cur_ptr(unit, n, s, t);
}

static int64_t dn_bipartite_match(const uint8_t *bp, size_t left, size_t right) {
    size_t n = left + right + 2u;
    size_t s = left + right;
    size_t t = s + 1u;
    int64_t cap[256] = {0};
    for (size_t u = 0u; u < left; u++) {
        cap[s * n + u] = 1;
        for (size_t v = 0u; v < right; v++) {
            if (bp[u * right + v] != 0u) {
                cap[u * n + (left + v)] = 1;
            }
        }
    }
    for (size_t v = 0u; v < right; v++) {
        cap[(left + v) * n + t] = 1;
    }
    return dn_edges_cur_ptr(cap, n, s, t);
}

static int64_t dn_min_cut_capacity(const int64_t *cap, size_t n, size_t s, size_t t) {
    int64_t res[256];
    int32_t lvl[16];
    for (size_t i = 0u; i < n * n; i++) {
        res[i] = cap[i];
    }
    while (dn_bfs_mat(res, n, s, t, lvl, 1)) {
        size_t ptr[16] = {0};
        while (dn_dfs_mat_ptr(res, n, s, t, INT64_MAX / 4, lvl, ptr, 1) > 0) {
        }
    }
    int64_t cut = 0;
    for (size_t u = 0u; u < n; u++) {
        for (size_t v = 0u; v < n; v++) {
            if (lvl[u] >= 0 && lvl[v] < 0) {
                cut += cap[u * n + v];
            }
        }
    }
    return cut;
}

static int64_t dn_multi_phase_stats(const int64_t *cap, size_t n, size_t s, size_t t) {
    DnGraph g;
    dn_build_graph(cap, n, &g);
    int32_t lvl[20];
    uint32_t ptr[20];
    int64_t flow = 0;
    int64_t phases = 0;
    while (dn_bfs_edges(&g, s, t, lvl, 1)) {
        phases++;
        for (size_t i = 0u; i < n; i++) {
            ptr[i] = g.head[i];
        }
        for (;;) {
            int64_t tr = dn_dfs_edges_ptr(&g, (uint32_t)s, (uint32_t)t, INT64_MAX / 4, lvl, ptr, 1);
            if (tr == 0) {
                break;
            }
            flow += tr;
        }
    }
    return flow * 7 + phases;
}

int main(int argc, char **argv) {
    const size_t n = 10u;
    uint32_t seed = (uint32_t)argc;
    if (argc > 0 && argv != NULL && argv[0] != NULL) {
        seed ^= (uint32_t)(unsigned char)argv[0][0];
    }

    int64_t cap[100] = {0};
    for (size_t u = 0u; u < n; u++) {
        for (size_t v = u + 1u; v < n && v <= u + 3u; v++) {
            uint32_t h = (uint32_t)(u * 19u + v * 3u + seed);
            cap[u * n + v] = (int64_t)(h % 17u) + 1;
        }
    }

    uint8_t bp[25] = {0};
    for (size_t u = 0u; u < 5u; u++) {
        for (size_t v = 0u; v < 5u; v++) {
            bp[u * 5u + v] = (uint8_t)(((u * 5u + v * 7u + seed) % 3u) == 0u);
        }
    }

    int64_t acc = 0;
    acc = acc * 31 + dn_matrix_no_ptr(cap, n, 0u, n - 1u);
    acc = acc * 31 + dn_matrix_cur_ptr(cap, n, 0u, n - 1u);
    acc = acc * 31 + dn_edges_no_ptr(cap, n, 0u, n - 1u);
    acc = acc * 31 + dn_edges_cur_ptr(cap, n, 0u, n - 1u);
    acc = acc * 31 + dn_edges_iter_dfs(cap, n, 0u, n - 1u);
    acc = acc * 31 + dn_csr_cur_ptr(cap, n, 0u, n - 1u);
    acc = acc * 31 + dn_cap_scaling_edges(cap, n, 0u, n - 1u);
    acc = acc * 31 + dn_cap_scaling_matrix(cap, n, 0u, n - 1u);
    acc = acc * 31 + dn_unit_network_edges(cap, n, 0u, n - 1u);
    acc = acc * 31 + dn_bipartite_match(bp, 5u, 5u);
    acc = acc * 31 + dn_min_cut_capacity(cap, n, 0u, n - 1u);
    acc = acc * 31 + dn_multi_phase_stats(cap, n, 0u, n - 1u);
    uint64_t out = (uint64_t)acc ^ ((argc > 0 && argv != NULL && argv[0] != NULL && argv[0][0] == 0) ? 1u : 0u);
    return (int)(out & 0x7fu);
}
