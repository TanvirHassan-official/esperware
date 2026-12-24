#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t to;
    uint32_t rev;
    uint32_t next;
    int64_t cap;
} EkEdge;

typedef struct {
    size_t n;
    uint32_t head[20];
    EkEdge edges[256];
    uint32_t count;
} EkGraph;

typedef struct {
    size_t n;
    uint32_t offsets[21];
    uint32_t to[256];
    uint32_t rev[256];
    int64_t cap[256];
} EkCsr;

/* Contrasts flat vs ring queue, matrix vs edge list vs CSR, parent tracking, unit-cap, and min-cut. */

static void ek_graph_init(EkGraph *g, size_t n) {
    g->n = n;
    g->count = 0u;
    for (size_t i = 0u; i < n; i++) {
        g->head[i] = UINT32_MAX;
    }
}

static void ek_graph_add(EkGraph *g, uint32_t u, uint32_t v, int64_t cap) {
    uint32_t fwd = g->count++;
    uint32_t bwd = g->count++;
    g->edges[fwd] = (EkEdge){v, bwd, g->head[u], cap};
    g->edges[bwd] = (EkEdge){u, fwd, g->head[v], 0};
    g->head[u] = fwd;
    g->head[v] = bwd;
}

static void ek_build_graph(const int64_t *cap, size_t n, EkGraph *g) {
    ek_graph_init(g, n);
    for (size_t u = 0u; u < n; u++) {
        for (size_t v = 0u; v < n; v++) {
            if (cap[u * n + v] > 0) {
                ek_graph_add(g, (uint32_t)u, (uint32_t)v, cap[u * n + v]);
            }
        }
    }
}

static int64_t ek_matrix_flat_queue(const int64_t *cap, size_t n, size_t s, size_t t) {
    int64_t res[256];
    for (size_t i = 0u; i < n * n; i++) {
        res[i] = cap[i];
    }
    int64_t flow = 0;
    for (;;) {
        uint32_t parent[16];
        uint32_t q[16];
        for (size_t i = 0u; i < n; i++) {
            parent[i] = UINT32_MAX;
        }
        size_t head = 0u;
        size_t tail = 0u;
        parent[s] = (uint32_t)s;
        q[tail++] = (uint32_t)s;
        while (head < tail && parent[t] == UINT32_MAX) {
            size_t u = q[head++];
            for (size_t v = 0u; v < n; v++) {
                if (parent[v] == UINT32_MAX && res[u * n + v] > 0) {
                    parent[v] = (uint32_t)u;
                    q[tail++] = (uint32_t)v;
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

static int64_t ek_matrix_ring_queue(const int64_t *cap, size_t n, size_t s, size_t t) {
    int64_t res[256];
    for (size_t i = 0u; i < n * n; i++) {
        res[i] = cap[i];
    }
    int64_t flow = 0;
    for (;;) {
        uint32_t parent[16];
        uint32_t q[16];
        for (size_t i = 0u; i < n; i++) {
            parent[i] = UINT32_MAX;
        }
        size_t head = 0u;
        size_t tail = 0u;
        parent[s] = (uint32_t)s;
        q[tail] = (uint32_t)s;
        tail = (tail + 1u) & 15u;
        while (head != tail && parent[t] == UINT32_MAX) {
            size_t u = q[head];
            head = (head + 1u) & 15u;
            for (size_t v = 0u; v < n; v++) {
                if (parent[v] == UINT32_MAX && res[u * n + v] > 0) {
                    parent[v] = (uint32_t)u;
                    q[tail] = (uint32_t)v;
                    tail = (tail + 1u) & 15u;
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

static int64_t ek_edges_parent_edge(const int64_t *cap, size_t n, size_t s, size_t t) {
    EkGraph g;
    ek_build_graph(cap, n, &g);
    int64_t flow = 0;
    for (;;) {
        uint32_t p_node[20];
        uint32_t p_edge[20];
        uint32_t q[20];
        for (size_t i = 0u; i < n; i++) {
            p_node[i] = UINT32_MAX;
        }
        size_t head = 0u;
        size_t tail = 0u;
        p_node[s] = (uint32_t)s;
        q[tail++] = (uint32_t)s;
        while (head < tail && p_node[t] == UINT32_MAX) {
            uint32_t u = q[head++];
            for (uint32_t e = g.head[u]; e != UINT32_MAX; e = g.edges[e].next) {
                uint32_t v = g.edges[e].to;
                if (p_node[v] == UINT32_MAX && g.edges[e].cap > 0) {
                    p_node[v] = u;
                    p_edge[v] = e;
                    q[tail++] = v;
                }
            }
        }
        if (p_node[t] == UINT32_MAX) {
            break;
        }
        int64_t bot = INT64_MAX / 4;
        for (uint32_t v = (uint32_t)t; v != s; v = p_node[v]) {
            if (g.edges[p_edge[v]].cap < bot) {
                bot = g.edges[p_edge[v]].cap;
            }
        }
        for (uint32_t v = (uint32_t)t; v != s; v = p_node[v]) {
            uint32_t e = p_edge[v];
            g.edges[e].cap -= bot;
            g.edges[g.edges[e].rev].cap += bot;
        }
        flow += bot;
    }
    return flow;
}

static int64_t ek_edges_parent_only(const int64_t *cap, size_t n, size_t s, size_t t) {
    EkGraph g;
    ek_build_graph(cap, n, &g);
    int64_t flow = 0;
    for (;;) {
        uint32_t p_edge[20];
        uint32_t q[20];
        for (size_t i = 0u; i < n; i++) {
            p_edge[i] = UINT32_MAX;
        }
        size_t head = 0u;
        size_t tail = 0u;
        q[tail++] = (uint32_t)s;
        while (head < tail && p_edge[t] == UINT32_MAX) {
            uint32_t u = q[head++];
            for (uint32_t e = g.head[u]; e != UINT32_MAX; e = g.edges[e].next) {
                uint32_t v = g.edges[e].to;
                if (v != s && p_edge[v] == UINT32_MAX && g.edges[e].cap > 0) {
                    p_edge[v] = e;
                    q[tail++] = v;
                }
            }
        }
        if (p_edge[t] == UINT32_MAX) {
            break;
        }
        int64_t bot = INT64_MAX / 4;
        for (uint32_t v = (uint32_t)t; v != s; v = g.edges[g.edges[p_edge[v]].rev].to) {
            if (g.edges[p_edge[v]].cap < bot) {
                bot = g.edges[p_edge[v]].cap;
            }
        }
        for (uint32_t v = (uint32_t)t; v != s; v = g.edges[g.edges[p_edge[v]].rev].to) {
            uint32_t e = p_edge[v];
            g.edges[e].cap -= bot;
            g.edges[g.edges[e].rev].cap += bot;
        }
        flow += bot;
    }
    return flow;
}

static int64_t ek_csr_bfs_flow(const int64_t *cap, size_t n, size_t s, size_t t) {
    EkCsr g = {0};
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
    int64_t flow = 0;
    for (;;) {
        uint32_t p_edge[20];
        uint32_t q[20];
        for (size_t i = 0u; i < n; i++) {
            p_edge[i] = UINT32_MAX;
        }
        size_t head = 0u;
        size_t tail = 0u;
        q[tail++] = (uint32_t)s;
        while (head < tail && p_edge[t] == UINT32_MAX) {
            uint32_t u = q[head++];
            for (uint32_t e = g.offsets[u]; e < g.offsets[u + 1u]; e++) {
                uint32_t v = g.to[e];
                if (v != s && p_edge[v] == UINT32_MAX && g.cap[e] > 0) {
                    p_edge[v] = e;
                    q[tail++] = v;
                }
            }
        }
        if (p_edge[t] == UINT32_MAX) {
            break;
        }
        int64_t bot = INT64_MAX / 4;
        for (uint32_t v = (uint32_t)t; v != s; v = g.to[g.rev[p_edge[v]]]) {
            if (g.cap[p_edge[v]] < bot) {
                bot = g.cap[p_edge[v]];
            }
        }
        for (uint32_t v = (uint32_t)t; v != s; v = g.to[g.rev[p_edge[v]]]) {
            uint32_t e = p_edge[v];
            g.cap[e] -= bot;
            g.cap[g.rev[e]] += bot;
        }
        flow += bot;
    }
    return flow;
}

static int64_t ek_bottleneck_tracked(const int64_t *cap, size_t n, size_t s, size_t t) {
    int64_t res[256];
    for (size_t i = 0u; i < n * n; i++) {
        res[i] = cap[i];
    }
    int64_t flow = 0;
    for (;;) {
        uint32_t parent[16];
        int64_t pushed[16] = {0};
        uint32_t q[16];
        for (size_t i = 0u; i < n; i++) {
            parent[i] = UINT32_MAX;
        }
        size_t head = 0u;
        size_t tail = 0u;
        parent[s] = (uint32_t)s;
        pushed[s] = INT64_MAX / 4;
        q[tail++] = (uint32_t)s;
        while (head < tail && pushed[t] == 0) {
            size_t u = q[head++];
            for (size_t v = 0u; v < n; v++) {
                if (parent[v] == UINT32_MAX && res[u * n + v] > 0) {
                    parent[v] = (uint32_t)u;
                    pushed[v] = (pushed[u] < res[u * n + v]) ? pushed[u] : res[u * n + v];
                    q[tail++] = (uint32_t)v;
                }
            }
        }
        if (pushed[t] == 0) {
            break;
        }
        for (size_t v = t; v != s; v = parent[v]) {
            size_t u = parent[v];
            res[u * n + v] -= pushed[t];
            res[v * n + u] += pushed[t];
        }
        flow += pushed[t];
    }
    return flow;
}

static int64_t ek_unit_cap_edges(const int64_t *cap, size_t n, size_t s, size_t t) {
    EkGraph g;
    ek_graph_init(&g, n);
    for (size_t u = 0u; u < n; u++) {
        for (size_t v = 0u; v < n; v++) {
            if (cap[u * n + v] > 0) {
                ek_graph_add(&g, (uint32_t)u, (uint32_t)v, 1);
            }
        }
    }
    int64_t flow = 0;
    for (;;) {
        uint32_t p_edge[20];
        uint32_t q[20];
        for (size_t i = 0u; i < n; i++) {
            p_edge[i] = UINT32_MAX;
        }
        size_t head = 0u;
        size_t tail = 0u;
        q[tail++] = (uint32_t)s;
        while (head < tail && p_edge[t] == UINT32_MAX) {
            uint32_t u = q[head++];
            for (uint32_t e = g.head[u]; e != UINT32_MAX; e = g.edges[e].next) {
                uint32_t v = g.edges[e].to;
                if (v != s && p_edge[v] == UINT32_MAX && g.edges[e].cap > 0) {
                    p_edge[v] = e;
                    q[tail++] = v;
                }
            }
        }
        if (p_edge[t] == UINT32_MAX) {
            break;
        }
        for (uint32_t v = (uint32_t)t; v != s; v = g.edges[g.edges[p_edge[v]].rev].to) {
            uint32_t e = p_edge[v];
            g.edges[e].cap -= 1;
            g.edges[g.edges[e].rev].cap += 1;
        }
        flow += 1;
    }
    return flow;
}

static int64_t ek_multi_source_sink(const int64_t *cap, size_t n, uint32_t src_mask, uint32_t snk_mask) {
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
    return ek_matrix_flat_queue(ext, m, n, n + 1u);
}

static int64_t ek_bipartite_match(const uint8_t *bp, size_t left, size_t right) {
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
    return ek_unit_cap_edges(cap, n, s, t);
}

static uint32_t ek_min_cut_mask(const int64_t *cap, size_t n, size_t s, size_t t) {
    int64_t res[256];
    for (size_t i = 0u; i < n * n; i++) {
        res[i] = cap[i];
    }
    for (;;) {
        uint32_t parent[16];
        uint32_t q[16];
        for (size_t i = 0u; i < n; i++) {
            parent[i] = UINT32_MAX;
        }
        size_t head = 0u;
        size_t tail = 0u;
        parent[s] = (uint32_t)s;
        q[tail++] = (uint32_t)s;
        while (head < tail && parent[t] == UINT32_MAX) {
            size_t u = q[head++];
            for (size_t v = 0u; v < n; v++) {
                if (parent[v] == UINT32_MAX && res[u * n + v] > 0) {
                    parent[v] = (uint32_t)u;
                    q[tail++] = (uint32_t)v;
                }
            }
        }
        if (parent[t] == UINT32_MAX) {
            uint32_t mask = 0u;
            for (size_t i = 0u; i < n; i++) {
                if (parent[i] != UINT32_MAX) {
                    mask |= (1u << i);
                }
            }
            return mask;
        }
        int64_t bot = INT64_MAX / 4;
        for (size_t v = t; v != s; v = parent[v]) {
            if (res[(size_t)parent[v] * n + v] < bot) {
                bot = res[(size_t)parent[v] * n + v];
            }
        }
        for (size_t v = t; v != s; v = parent[v]) {
            size_t u = parent[v];
            res[u * n + v] -= bot;
            res[v * n + u] += bot;
        }
    }
}

static int64_t ek_edge_disjoint_paths(const int64_t *cap, size_t n, size_t s, size_t t) {
    int64_t unit[256] = {0};
    for (size_t i = 0u; i < n * n; i++) {
        unit[i] = (cap[i] > 0) ? 1 : 0;
    }
    return ek_matrix_ring_queue(unit, n, s, t);
}

static int64_t ek_feasible_target(const int64_t *cap, size_t n, size_t s, size_t t, int64_t target) {
    int64_t flow = ek_bottleneck_tracked(cap, n, s, t);
    return (flow >= target) ? flow : 0;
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
            uint32_t h = (uint32_t)(u * 13u + v * 5u + seed);
            cap[u * n + v] = (int64_t)(h % 15u) + 1;
        }
    }

    uint8_t bp[25] = {0};
    for (size_t u = 0u; u < 5u; u++) {
        for (size_t v = 0u; v < 5u; v++) {
            bp[u * 5u + v] = (uint8_t)(((u * 7u + v * 3u + seed) % 3u) == 0u);
        }
    }

    int64_t acc = 0;
    acc = acc * 31 + ek_matrix_flat_queue(cap, n, 0u, n - 1u);
    acc = acc * 31 + ek_matrix_ring_queue(cap, n, 0u, n - 1u);
    acc = acc * 31 + ek_edges_parent_edge(cap, n, 0u, n - 1u);
    acc = acc * 31 + ek_edges_parent_only(cap, n, 0u, n - 1u);
    acc = acc * 31 + ek_csr_bfs_flow(cap, n, 0u, n - 1u);
    acc = acc * 31 + ek_bottleneck_tracked(cap, n, 0u, n - 1u);
    acc = acc * 31 + ek_unit_cap_edges(cap, n, 0u, n - 1u);
    acc = acc * 31 + ek_multi_source_sink(cap, n, 3u, (1u << (n - 1u)) | (1u << (n - 2u)));
    acc = acc * 31 + ek_bipartite_match(bp, 5u, 5u);
    acc = acc * 31 + (int64_t)ek_min_cut_mask(cap, n, 0u, n - 1u);
    acc = acc * 31 + ek_edge_disjoint_paths(cap, n, 0u, n - 1u);
    acc = acc * 31 + ek_feasible_target(cap, n, 0u, n - 1u, 1);
    uint64_t out = (uint64_t)acc ^ ((argc > 0 && argv != NULL && argv[0] != NULL && argv[0][0] == 0) ? 1u : 0u);
    return (int)(out & 0x7fu);
}
