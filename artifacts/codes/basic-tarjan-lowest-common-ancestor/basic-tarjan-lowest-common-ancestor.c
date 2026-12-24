#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t u;
    uint32_t v;
} LcaQuery;

typedef struct {
    const uint32_t *head;
    const uint32_t *to;
    const uint32_t *next;
} CsrTree;

typedef struct {
    const uint32_t *head;
    const uint32_t *to;
    const uint32_t *qid;
    const uint32_t *next;
} QueryGraph;

/* Variants contrast DSU compression/halving, rank/size union, recursive/iterative Tarjan, query layout, and online LCA. */

static uint32_t dsu_find_compress(uint32_t *parent, uint32_t x) {
    uint32_t root = x;
    while (parent[root] != root) {
        root = parent[root];
    }
    while (parent[x] != root) {
        uint32_t nxt = parent[x];
        parent[x] = root;
        x = nxt;
    }
    return root;
}

static uint32_t dsu_find_halve(uint32_t *parent, uint32_t x) {
    while (parent[x] != x) {
        parent[x] = parent[parent[x]];
        x = parent[x];
    }
    return x;
}

static uint32_t dsu_union_rank(uint32_t *parent, uint32_t *rank, uint32_t a, uint32_t b) {
    uint32_t ra = dsu_find_compress(parent, a);
    uint32_t rb = dsu_find_compress(parent, b);
    if (ra == rb) {
        return ra;
    }
    if (rank[ra] < rank[rb]) {
        parent[ra] = rb;
        return rb;
    }
    if (rank[ra] > rank[rb]) {
        parent[rb] = ra;
        return ra;
    }
    parent[rb] = ra;
    rank[ra] += 1u;
    return ra;
}

static uint32_t dsu_union_size(uint32_t *parent, uint32_t *sz, uint32_t a, uint32_t b) {
    uint32_t ra = dsu_find_halve(parent, a);
    uint32_t rb = dsu_find_halve(parent, b);
    if (ra == rb) {
        return ra;
    }
    if (sz[ra] < sz[rb]) {
        uint32_t tmp = ra;
        ra = rb;
        rb = tmp;
    }
    parent[rb] = ra;
    sz[ra] += sz[rb];
    return ra;
}

static void tarjan_lca_rec_compress(uint32_t u, uint32_t p, const CsrTree *tree, const QueryGraph *qg, uint32_t *dsu, uint32_t *anc, uint8_t *vis, uint32_t *ans) {
    dsu[u] = u;
    anc[u] = u;
    for (uint32_t e = tree->head[u]; e != UINT32_MAX; e = tree->next[e]) {
        uint32_t v = tree->to[e];
        if (v != p) {
            tarjan_lca_rec_compress(v, u, tree, qg, dsu, anc, vis, ans);
            dsu[v] = u;
            anc[dsu_find_compress(dsu, u)] = u;
        }
    }
    vis[u] = 1u;
    for (uint32_t q = qg->head[u]; q != UINT32_MAX; q = qg->next[q]) {
        uint32_t other = qg->to[q];
        if (vis[other]) {
            ans[qg->qid[q]] = anc[dsu_find_compress(dsu, other)];
        }
    }
}

static void tarjan_lca_rec_halve(uint32_t u, uint32_t p, const CsrTree *tree, const QueryGraph *qg, uint32_t *dsu, uint32_t *anc, uint8_t *vis, uint32_t *ans) {
    dsu[u] = u;
    anc[u] = u;
    for (uint32_t e = tree->head[u]; e != UINT32_MAX; e = tree->next[e]) {
        uint32_t v = tree->to[e];
        if (v != p) {
            tarjan_lca_rec_halve(v, u, tree, qg, dsu, anc, vis, ans);
            dsu[v] = u;
            anc[dsu_find_halve(dsu, u)] = u;
        }
    }
    vis[u] = 1u;
    for (uint32_t q = qg->head[u]; q != UINT32_MAX; q = qg->next[q]) {
        uint32_t other = qg->to[q];
        if (vis[other]) {
            ans[qg->qid[q]] = anc[dsu_find_halve(dsu, other)];
        }
    }
}

static uint32_t tarjan_lca_iter_dfs(uint32_t root, size_t n, const CsrTree *tree, const QueryGraph *qg, uint32_t *dsu, uint32_t *anc, uint8_t *vis, uint32_t *ans, uint32_t *st_u, uint32_t *st_p, uint32_t *st_e, size_t qn) {
    for (size_t i = 0u; i < n; ++i) {
        dsu[i] = (uint32_t)i; anc[i] = (uint32_t)i; vis[i] = 0u;
    }
    size_t top = 1u;
    st_u[0] = root; st_p[0] = UINT32_MAX; st_e[0] = tree->head[root];
    while (top > 0u) {
        uint32_t u = st_u[top - 1u], p = st_p[top - 1u], e = st_e[top - 1u];
        if (e != UINT32_MAX) {
            st_e[top - 1u] = tree->next[e];
            uint32_t v = tree->to[e];
            if (v != p) {
                st_u[top] = v; st_p[top] = u; st_e[top++] = tree->head[v];
            }
            continue;
        }
        vis[u] = 1u;
        for (uint32_t q = qg->head[u]; q != UINT32_MAX; q = qg->next[q]) {
            if (vis[qg->to[q]]) {
                ans[qg->qid[q]] = anc[dsu_find_compress(dsu, qg->to[q])];
            }
        }
        if (p != UINT32_MAX) {
            dsu[u] = p;
            anc[dsu_find_compress(dsu, p)] = p;
        }
        top -= 1u;
    }
    uint32_t sum = 0u;
    for (size_t i = 0u; i < qn; ++i) { sum += ans[i]; }
    return sum;
}

static void tarjan_lca_flat_queries(uint32_t u, uint32_t p, const CsrTree *tree, const LcaQuery *qs, size_t qn, uint32_t *dsu, uint32_t *anc, uint8_t *vis, uint32_t *ans) {
    dsu[u] = u;
    anc[u] = u;
    for (uint32_t e = tree->head[u]; e != UINT32_MAX; e = tree->next[e]) {
        uint32_t v = tree->to[e];
        if (v != p) {
            tarjan_lca_flat_queries(v, u, tree, qs, qn, dsu, anc, vis, ans);
            dsu[v] = u;
            anc[dsu_find_compress(dsu, u)] = u;
        }
    }
    vis[u] = 1u;
    for (size_t i = 0u; i < qn; ++i) {
        if (qs[i].u == u && vis[qs[i].v]) {
            ans[i] = anc[dsu_find_compress(dsu, qs[i].v)];
        } else if (qs[i].v == u && vis[qs[i].u]) {
            ans[i] = anc[dsu_find_compress(dsu, qs[i].u)];
        }
    }
}

static uint32_t tarjan_lca_rank_union(uint32_t u, uint32_t p, const CsrTree *tree, const QueryGraph *qg, uint32_t *dsu, uint32_t *rank, uint32_t *anc, uint8_t *vis, uint32_t *ans) {
    dsu[u] = u;
    rank[u] = 0u;
    anc[u] = u;
    uint32_t resolved = 0u;
    for (uint32_t e = tree->head[u]; e != UINT32_MAX; e = tree->next[e]) {
        uint32_t v = tree->to[e];
        if (v != p) {
            resolved += tarjan_lca_rank_union(v, u, tree, qg, dsu, rank, anc, vis, ans);
            uint32_t r = dsu_union_rank(dsu, rank, u, v);
            anc[r] = u;
        }
    }
    vis[u] = 1u;
    for (uint32_t q = qg->head[u]; q != UINT32_MAX; q = qg->next[q]) {
        uint32_t other = qg->to[q];
        if (vis[other]) {
            ans[qg->qid[q]] = anc[dsu_find_compress(dsu, other)];
            resolved += 1u;
        }
    }
    return resolved;
}

static uint32_t lca_parent_walk(const uint32_t *parent, const uint32_t *depth, uint32_t a, uint32_t b) {
    while (depth[a] > depth[b]) {
        a = parent[a];
    }
    while (depth[b] > depth[a]) {
        b = parent[b];
    }
    while (a != b) {
        a = parent[a];
        b = parent[b];
    }
    return a;
}

static uint32_t lca_binary_lift_build(const uint32_t *parent, size_t n, uint32_t *up, size_t max_log) {
    for (size_t i = 0u; i < n; ++i) {
        up[i] = parent[i];
    }
    uint32_t checksum = 0u;
    for (size_t k = 1u; k < max_log; ++k) {
        for (size_t i = 0u; i < n; ++i) {
            uint32_t mid = up[(k - 1u) * n + i];
            up[k * n + i] = up[(k - 1u) * n + mid];
            checksum += up[k * n + i];
        }
    }
    return checksum;
}

static uint32_t lca_binary_lift_query(const uint32_t *up, const uint32_t *depth, size_t n, size_t max_log, uint32_t a, uint32_t b) {
    if (depth[a] < depth[b]) {
        uint32_t tmp = a;
        a = b;
        b = tmp;
    }
    uint32_t diff = depth[a] - depth[b];
    for (size_t k = 0u; k < max_log; ++k) {
        if ((diff >> (uint32_t)k) & 1u) {
            a = up[k * n + a];
        }
    }
    if (a == b) {
        return a;
    }
    for (size_t k = max_log; k > 0u; --k) {
        size_t idx = k - 1u;
        if (up[idx * n + a] != up[idx * n + b]) {
            a = up[idx * n + a];
            b = up[idx * n + b];
        }
    }
    return up[a];
}

int main(int argc, char **argv) {
    enum { N = 16, QN = 12, LOGN = 5 };
    uint32_t seed = (uint32_t)argc;
    uint32_t first_ch = (argc > 0 && argv != NULL && argv[0] != NULL) ? (uint32_t)(unsigned char)argv[0][0] : 0u;
    uint32_t parent[N], depth[N], up[LOGN * N];
    uint32_t thead[N], tto[2 * (N - 1)], tnext[2 * (N - 1)];
    uint32_t qhead[N], qto[2 * QN], qid[2 * QN], qnext[2 * QN];
    uint32_t dsu[N], rank[N], sz[N], anc[N], ans[QN];
    uint32_t st_u[N], st_p[N], st_e[N];
    uint8_t vis[N];
    LcaQuery qs[QN];

    for (size_t i = 0u; i < N; ++i) {
        thead[i] = UINT32_MAX;
        qhead[i] = UINT32_MAX;
        dsu[i] = (uint32_t)i;
        rank[i] = 0u;
        sz[i] = 1u;
    }
    parent[0] = 0u;
    depth[0] = 0u;
    uint32_t te = 0u;
    for (uint32_t i = 1u; i < N; ++i) {
        uint32_t p = (i - 1u + (seed + first_ch) % 2u) % i;
        parent[i] = p;
        depth[i] = depth[p] + 1u;
        tto[te] = i;
        tnext[te] = thead[p];
        thead[p] = te++;
        tto[te] = p;
        tnext[te] = thead[i];
        thead[i] = te++;
    }
    uint32_t qe = 0u;
    for (uint32_t i = 0u; i < QN; ++i) {
        qs[i].u = (i * 3u + seed) % N;
        qs[i].v = (i * 5u + first_ch) % N;
        qto[qe] = qs[i].v;
        qid[qe] = i;
        qnext[qe] = qhead[qs[i].u];
        qhead[qs[i].u] = qe++;
        qto[qe] = qs[i].u;
        qid[qe] = i;
        qnext[qe] = qhead[qs[i].v];
        qhead[qs[i].v] = qe++;
    }

    CsrTree tree = { thead, tto, tnext };
    QueryGraph qg = { qhead, qto, qid, qnext };
    uint32_t acc = 0u;

    for (size_t i = 0u; i < N; ++i) {
        vis[i] = 0u;
    }
    tarjan_lca_rec_compress(0u, UINT32_MAX, &tree, &qg, dsu, anc, vis, ans);
    for (size_t i = 0u; i < QN; ++i) {
        acc += ans[i];
        vis[i] = 0u;
    }
    for (size_t i = QN; i < N; ++i) {
        vis[i] = 0u;
    }
    tarjan_lca_rec_halve(0u, UINT32_MAX, &tree, &qg, dsu, anc, vis, ans);
    acc += ans[0];
    acc += tarjan_lca_iter_dfs(0u, N, &tree, &qg, dsu, anc, vis, ans, st_u, st_p, st_e, QN);
    for (size_t i = 0u; i < N; ++i) {
        vis[i] = 0u;
    }
    tarjan_lca_flat_queries(0u, UINT32_MAX, &tree, qs, QN, dsu, anc, vis, ans);
    acc += ans[QN - 1u];
    for (size_t i = 0u; i < N; ++i) {
        vis[i] = 0u;
    }
    acc += tarjan_lca_rank_union(0u, UINT32_MAX, &tree, &qg, dsu, rank, anc, vis, ans);
    acc += dsu_union_size(dsu, sz, 0u, 1u);
    acc += lca_parent_walk(parent, depth, qs[0].u, qs[0].v);
    acc += lca_binary_lift_build(parent, N, up, LOGN);
    acc += lca_binary_lift_query(up, depth, N, LOGN, qs[0].u, qs[0].v);
    acc += (first_ch == 0u) ? 1u : 0u;

    return (int)(acc & 0x7fu);
}
