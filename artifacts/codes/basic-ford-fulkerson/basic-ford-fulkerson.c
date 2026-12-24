#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t to;
    uint32_t rev;
    uint32_t next;
    int64_t cap;
} FfEdge;

typedef struct {
    size_t n;
    uint32_t head[20];
    FfEdge edges[256];
    uint32_t count;
} FfGraph;

typedef struct {
    size_t n;
    uint32_t offsets[21];
    uint32_t to[256];
    uint32_t rev[256];
    int64_t cap[256];
} FfCsr;

/* Contrasts recursive/iterative DFS, matrix vs edge list vs CSR, scaling, fattest path, and min-cut. */

static void ff_graph_init(FfGraph *g, size_t n) {
    g->n = n;
    g->count = 0u;
    for (size_t i = 0u; i < n; i++) {
        g->head[i] = UINT32_MAX;
    }
}

static void ff_graph_add(FfGraph *g, uint32_t u, uint32_t v, int64_t cap) {
    uint32_t fwd = g->count++;
    uint32_t bwd = g->count++;
    g->edges[fwd] = (FfEdge){v, bwd, g->head[u], cap};
    g->edges[bwd] = (FfEdge){u, fwd, g->head[v], 0};
    g->head[u] = fwd;
    g->head[v] = bwd;
}

static void ff_load_matrix(const int64_t *cap, size_t n, int64_t *res) {
    for (size_t i = 0u; i < n * n; i++) {
        res[i] = cap[i];
    }
}

static int64_t ff_dfs_rec_step(int64_t *res, size_t n, size_t u, size_t t, int64_t pushed, bool *vis, int64_t min_cap) {
    if (u == t) {
        return pushed;
    }
    vis[u] = true;
    for (size_t v = 0u; v < n; v++) {
        int64_t c = res[u * n + v];
        if (!vis[v] && c >= min_cap && c > 0) {
            int64_t lim = (pushed < c) ? pushed : c;
            int64_t tr = ff_dfs_rec_step(res, n, v, t, lim, vis, min_cap);
            if (tr > 0) {
                res[u * n + v] -= tr;
                res[v * n + u] += tr;
                return tr;
            }
        }
    }
    return 0;
}

static int64_t ff_dfs_rec_matrix(const int64_t *cap, size_t n, size_t s, size_t t) {
    int64_t res[256];
    ff_load_matrix(cap, n, res);
    int64_t flow = 0;
    for (;;) {
        bool vis[16] = {false};
        int64_t f = ff_dfs_rec_step(res, n, s, t, INT64_MAX / 4, vis, 1);
        if (f == 0) {
            break;
        }
        flow += f;
    }
    return flow;
}

static int64_t ff_dfs_iter_matrix(const int64_t *cap, size_t n, size_t s, size_t t) {
    int64_t res[256];
    ff_load_matrix(cap, n, res);
    int64_t flow = 0;
    for (;;) {
        uint32_t parent[16];
        uint32_t stack[16];
        for (size_t i = 0u; i < n; i++) {
            parent[i] = UINT32_MAX;
        }
        size_t top = 0u;
        parent[s] = (uint32_t)s;
        stack[top++] = (uint32_t)s;
        while (top > 0u && parent[t] == UINT32_MAX) {
            size_t u = stack[--top];
            for (size_t v = 0u; v < n; v++) {
                if (parent[v] == UINT32_MAX && res[u * n + v] > 0) {
                    parent[v] = (uint32_t)u;
                    stack[top++] = (uint32_t)v;
                }
            }
        }
        if (parent[t] == UINT32_MAX) {
            break;
        }
        int64_t bot = INT64_MAX / 4;
        for (size_t v = t; v != s; v = parent[v]) {
            int64_t c = res[(size_t)parent[v] * n + v];
            if (c < bot) {
                bot = c;
            }
        }
        for (size_t v = t; v != s; v = parent[v]) {
            size_t u = parent[v];
            res[u * n + v] -= bot;
            res[v * n + u] += bot;
        }
        flow += bot;
    }
    return flow;
}

static int64_t ff_dfs_edges_step(FfGraph *g, uint32_t u, uint32_t t, int64_t pushed, bool *vis, int64_t min_cap) {
    if (u == t) {
        return pushed;
    }
    vis[u] = true;
    for (uint32_t e = g->head[u]; e != UINT32_MAX; e = g->edges[e].next) {
        uint32_t v = g->edges[e].to;
        int64_t c = g->edges[e].cap;
        if (!vis[v] && c >= min_cap && c > 0) {
            int64_t lim = (pushed < c) ? pushed : c;
            int64_t tr = ff_dfs_edges_step(g, v, t, lim, vis, min_cap);
            if (tr > 0) {
                g->edges[e].cap -= tr;
                g->edges[g->edges[e].rev].cap += tr;
                return tr;
            }
        }
    }
    return 0;
}

static int64_t ff_dfs_rec_edges(const int64_t *cap, size_t n, size_t s, size_t t) {
    FfGraph g;
    ff_graph_init(&g, n);
    for (size_t u = 0u; u < n; u++) {
        for (size_t v = 0u; v < n; v++) {
            if (cap[u * n + v] > 0) {
                ff_graph_add(&g, (uint32_t)u, (uint32_t)v, cap[u * n + v]);
            }
        }
    }
    int64_t flow = 0;
    for (;;) {
        bool vis[20] = {false};
        int64_t f = ff_dfs_edges_step(&g, (uint32_t)s, (uint32_t)t, INT64_MAX / 4, vis, 1);
        if (f == 0) {
            break;
        }
        flow += f;
    }
    return flow;
}

static int64_t ff_dfs_iter_edges(const int64_t *cap, size_t n, size_t s, size_t t) {
    FfGraph g;
    ff_graph_init(&g, n);
    for (size_t u = 0u; u < n; u++) {
        for (size_t v = 0u; v < n; v++) {
            if (cap[u * n + v] > 0) {
                ff_graph_add(&g, (uint32_t)u, (uint32_t)v, cap[u * n + v]);
            }
        }
    }
    int64_t flow = 0;
    for (;;) {
        uint32_t parent_edge[20];
        uint32_t stack[20];
        for (size_t i = 0u; i < n; i++) {
            parent_edge[i] = UINT32_MAX;
        }
        size_t top = 0u;
        stack[top++] = (uint32_t)s;
        while (top > 0u && parent_edge[t] == UINT32_MAX) {
            uint32_t u = stack[--top];
            for (uint32_t e = g.head[u]; e != UINT32_MAX; e = g.edges[e].next) {
                uint32_t v = g.edges[e].to;
                if (v != s && parent_edge[v] == UINT32_MAX && g.edges[e].cap > 0) {
                    parent_edge[v] = e;
                    stack[top++] = v;
                }
            }
        }
        if (parent_edge[t] == UINT32_MAX) {
            break;
        }
        int64_t bot = INT64_MAX / 4;
        for (uint32_t v = (uint32_t)t; v != s; v = g.edges[g.edges[parent_edge[v]].rev].to) {
            int64_t c = g.edges[parent_edge[v]].cap;
            if (c < bot) {
                bot = c;
            }
        }
        for (uint32_t v = (uint32_t)t; v != s; v = g.edges[g.edges[parent_edge[v]].rev].to) {
            uint32_t e = parent_edge[v];
            g.edges[e].cap -= bot;
            g.edges[g.edges[e].rev].cap += bot;
        }
        flow += bot;
    }
    return flow;
}

static int64_t ff_capacity_scaling_mat(const int64_t *cap, size_t n, size_t s, size_t t) {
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
    int64_t flow = 0;
    while (delta > 0) {
        for (;;) {
            bool vis[16] = {false};
            int64_t f = ff_dfs_rec_step(res, n, s, t, INT64_MAX / 4, vis, delta);
            if (f == 0) {
                break;
            }
            flow += f;
        }
        delta /= 2;
    }
    return flow;
}

static int64_t ff_capacity_scaling_edges(const int64_t *cap, size_t n, size_t s, size_t t) {
    FfGraph g;
    ff_graph_init(&g, n);
    int64_t max_c = 0;
    for (size_t u = 0u; u < n; u++) {
        for (size_t v = 0u; v < n; v++) {
            if (cap[u * n + v] > 0) {
                ff_graph_add(&g, (uint32_t)u, (uint32_t)v, cap[u * n + v]);
                if (cap[u * n + v] > max_c) {
                    max_c = cap[u * n + v];
                }
            }
        }
    }
    int64_t delta = 1;
    while (delta <= max_c / 2) {
        delta *= 2;
    }
    int64_t flow = 0;
    while (delta > 0) {
        for (;;) {
            bool vis[20] = {false};
            int64_t f = ff_dfs_edges_step(&g, (uint32_t)s, (uint32_t)t, INT64_MAX / 4, vis, delta);
            if (f == 0) {
                break;
            }
            flow += f;
        }
        delta /= 2;
    }
    return flow;
}

static int64_t ff_fattest_path_mat(const int64_t *cap, size_t n, size_t s, size_t t) {
    int64_t res[256];
    ff_load_matrix(cap, n, res);
    int64_t flow = 0;
    for (;;) {
        int64_t best[16] = {0};
        uint32_t parent[16];
        bool used[16] = {false};
        for (size_t i = 0u; i < n; i++) {
            parent[i] = UINT32_MAX;
        }
        best[s] = INT64_MAX / 4;
        for (size_t step = 0u; step < n; step++) {
            size_t u = n;
            for (size_t i = 0u; i < n; i++) {
                if (!used[i] && (u == n || best[i] > best[u])) {
                    u = i;
                }
            }
            if (u == n || best[u] == 0) {
                break;
            }
            used[u] = true;
            for (size_t v = 0u; v < n; v++) {
                int64_t cand = (best[u] < res[u * n + v]) ? best[u] : res[u * n + v];
                if (cand > best[v]) {
                    best[v] = cand;
                    parent[v] = (uint32_t)u;
                }
            }
        }
        if (best[t] == 0) {
            break;
        }
        for (size_t v = t; v != s; v = parent[v]) {
            size_t u = parent[v];
            res[u * n + v] -= best[t];
            res[v * n + u] += best[t];
        }
        flow += best[t];
    }
    return flow;
}

static int64_t ff_fattest_path_edges(const int64_t *cap, size_t n, size_t s, size_t t) {
    FfGraph g;
    ff_graph_init(&g, n);
    for (size_t u = 0u; u < n; u++) {
        for (size_t v = 0u; v < n; v++) {
            if (cap[u * n + v] > 0) {
                ff_graph_add(&g, (uint32_t)u, (uint32_t)v, cap[u * n + v]);
            }
        }
    }
    int64_t flow = 0;
    for (;;) {
        int64_t best[20] = {0};
        uint32_t parent_edge[20];
        bool used[20] = {false};
        for (size_t i = 0u; i < n; i++) {
            parent_edge[i] = UINT32_MAX;
        }
        best[s] = INT64_MAX / 4;
        for (size_t step = 0u; step < n; step++) {
            size_t u = n;
            for (size_t i = 0u; i < n; i++) {
                if (!used[i] && (u == n || best[i] > best[u])) {
                    u = i;
                }
            }
            if (u == n || best[u] == 0) {
                break;
            }
            used[u] = true;
            for (uint32_t e = g.head[u]; e != UINT32_MAX; e = g.edges[e].next) {
                uint32_t v = g.edges[e].to;
                int64_t cand = (best[u] < g.edges[e].cap) ? best[u] : g.edges[e].cap;
                if (cand > best[v]) {
                    best[v] = cand;
                    parent_edge[v] = e;
                }
            }
        }
        if (best[t] == 0) {
            break;
        }
        for (uint32_t v = (uint32_t)t; v != s; v = g.edges[g.edges[parent_edge[v]].rev].to) {
            uint32_t e = parent_edge[v];
            g.edges[e].cap -= best[t];
            g.edges[g.edges[e].rev].cap += best[t];
        }
        flow += best[t];
    }
    return flow;
}

static int64_t ff_unit_cap_mat(const int64_t *cap, size_t n, size_t s, size_t t) {
    uint8_t res[256] = {0};
    for (size_t i = 0u; i < n * n; i++) {
        res[i] = (cap[i] > 0) ? 1u : 0u;
    }
    int64_t flow = 0;
    for (;;) {
        uint32_t parent[16];
        uint32_t stack[16];
        for (size_t i = 0u; i < n; i++) {
            parent[i] = UINT32_MAX;
        }
        size_t top = 0u;
        parent[s] = (uint32_t)s;
        stack[top++] = (uint32_t)s;
        while (top > 0u && parent[t] == UINT32_MAX) {
            size_t u = stack[--top];
            for (size_t v = 0u; v < n; v++) {
                if (parent[v] == UINT32_MAX && res[u * n + v] != 0u) {
                    parent[v] = (uint32_t)u;
                    stack[top++] = (uint32_t)v;
                }
            }
        }
        if (parent[t] == UINT32_MAX) {
            break;
        }
        for (size_t v = t; v != s; v = parent[v]) {
            size_t u = parent[v];
            res[u * n + v] = 0u;
            res[v * n + u] = 1u;
        }
        flow += 1;
    }
    return flow;
}

static int64_t ff_multi_source_sink_mat(const int64_t *cap, size_t n, uint32_t src_mask, uint32_t snk_mask) {
    size_t m = n + 2u;
    int64_t ext[256] = {0};
    for (size_t u = 0u; u < n; u++) {
        if (((src_mask >> u) & 1u) != 0u) {
            ext[n * m + u] = INT64_MAX / 8;
        }
        if (((snk_mask >> u) & 1u) != 0u) {
            ext[u * m + (n + 1u)] = INT64_MAX / 8;
        }
        for (size_t v = 0u; v < n; v++) {
            ext[u * m + v] = cap[u * n + v];
        }
    }
    return ff_dfs_iter_matrix(ext, m, n, n + 1u);
}

static int64_t ff_min_cut_matrix(const int64_t *cap, size_t n, size_t s, size_t t) {
    int64_t res[256];
    ff_load_matrix(cap, n, res);
    for (;;) {
        bool vis[16] = {false};
        if (ff_dfs_rec_step(res, n, s, t, INT64_MAX / 4, vis, 1) == 0) {
            break;
        }
    }
    bool reach[16] = {false};
    uint32_t stack[16];
    size_t top = 0u;
    reach[s] = true;
    stack[top++] = (uint32_t)s;
    while (top > 0u) {
        size_t u = stack[--top];
        for (size_t v = 0u; v < n; v++) {
            if (!reach[v] && res[u * n + v] > 0) {
                reach[v] = true;
                stack[top++] = (uint32_t)v;
            }
        }
    }
    int64_t cut = 0;
    for (size_t u = 0u; u < n; u++) {
        for (size_t v = 0u; v < n; v++) {
            if (reach[u] && !reach[v]) {
                cut += cap[u * n + v];
            }
        }
    }
    return cut;
}

static int64_t ff_csr_dfs_step(FfCsr *g, size_t u, size_t t, int64_t pushed, bool *vis) {
    if (u == t) {
        return pushed;
    }
    vis[u] = true;
    for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; e++) {
        uint32_t v = g->to[e];
        if (!vis[v] && g->cap[e] > 0) {
            int64_t lim = (pushed < g->cap[e]) ? pushed : g->cap[e];
            int64_t tr = ff_csr_dfs_step(g, v, t, lim, vis);
            if (tr > 0) {
                g->cap[e] -= tr;
                g->cap[g->rev[e]] += tr;
                return tr;
            }
        }
    }
    return 0;
}

static int64_t ff_csr_dfs_flow(const int64_t *cap, size_t n, size_t s, size_t t) {
    FfCsr g = {0};
    g.n = n;
    uint32_t rev_map[256];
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
    int64_t flow = 0;
    for (;;) {
        bool vis[20] = {false};
        int64_t f = ff_csr_dfs_step(&g, s, t, INT64_MAX / 4, vis);
        if (f == 0) {
            break;
        }
        flow += f;
    }
    return flow;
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
            uint32_t h = (uint32_t)(u * 11u + v * 7u + seed);
            cap[u * n + v] = (int64_t)(h % 13u) + 1;
        }
    }

    int64_t acc = 0;
    acc = acc * 31 + ff_dfs_rec_matrix(cap, n, 0u, n - 1u);
    acc = acc * 31 + ff_dfs_iter_matrix(cap, n, 0u, n - 1u);
    acc = acc * 31 + ff_dfs_rec_edges(cap, n, 0u, n - 1u);
    acc = acc * 31 + ff_dfs_iter_edges(cap, n, 0u, n - 1u);
    acc = acc * 31 + ff_capacity_scaling_mat(cap, n, 0u, n - 1u);
    acc = acc * 31 + ff_capacity_scaling_edges(cap, n, 0u, n - 1u);
    acc = acc * 31 + ff_fattest_path_mat(cap, n, 0u, n - 1u);
    acc = acc * 31 + ff_fattest_path_edges(cap, n, 0u, n - 1u);
    acc = acc * 31 + ff_unit_cap_mat(cap, n, 0u, n - 1u);
    acc = acc * 31 + ff_multi_source_sink_mat(cap, n, 3u, (1u << (n - 1u)) | (1u << (n - 2u)));
    acc = acc * 31 + ff_min_cut_matrix(cap, n, 0u, n - 1u);
    acc = acc * 31 + ff_csr_dfs_flow(cap, n, 0u, n - 1u);
    uint64_t out = (uint64_t)acc ^ ((argc > 0 && argv != NULL && argv[0] != NULL && argv[0][0] == 0) ? 1u : 0u);
    return (int)(out & 0x7fu);
}
