#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t u;
    uint32_t v;
    uint32_t w;
} MstEdge;

/* Variants contrast edge sorting algorithms (insertion/shell/comb/radix/selection/heap/cocktail/oddeven), DSU styles, max-ST, bottleneck, and forest. */

uint32_t kruskal_insertion_rank(const MstEdge *in, uint32_t m, uint32_t n) {
    MstEdge e[128];
    uint32_t p[64];
    uint8_t r[64] = {0};
    if (m > 128u || n > 64u) { return 0u; }
    for (uint32_t i = 0u; i < m; ++i) { e[i] = in[i]; }
    for (uint32_t i = 1u; i < m; ++i) {
        MstEdge key = e[i];
        uint32_t j = i;
        while (j > 0u && e[j - 1u].w > key.w) { e[j] = e[j - 1u]; --j; }
        e[j] = key;
    }
    for (uint32_t i = 0u; i < n; ++i) { p[i] = i; }
    uint32_t total = 0u;
    for (uint32_t i = 0u; i < m; ++i) {
        uint32_t ru = e[i].u, rv = e[i].v;
        while (p[ru] != ru) { p[ru] = p[p[ru]]; ru = p[ru]; }
        while (p[rv] != rv) { p[rv] = p[p[rv]]; rv = p[rv]; }
        if (ru != rv) {
            if (r[ru] < r[rv]) { uint32_t t = ru; ru = rv; rv = t; }
            p[rv] = ru;
            if (r[ru] == r[rv]) { ++r[ru]; }
            total += e[i].w;
        }
    }
    return total;
}

uint32_t kruskal_shell_halving(const MstEdge *in, uint32_t m, uint32_t n) {
    MstEdge e[128];
    uint32_t p[64], sz[64];
    if (m > 128u || n > 64u) { return 0u; }
    for (uint32_t i = 0u; i < m; ++i) { e[i] = in[i]; }
    for (uint32_t gap = m / 2u; gap > 0u; gap /= 2u) {
        for (uint32_t i = gap; i < m; ++i) {
            MstEdge key = e[i];
            uint32_t j = i;
            while (j >= gap && e[j - gap].w > key.w) { e[j] = e[j - gap]; j -= gap; }
            e[j] = key;
        }
    }
    for (uint32_t i = 0u; i < n; ++i) { p[i] = i; sz[i] = 1u; }
    uint32_t total = 0u;
    for (uint32_t i = 0u; i < m; ++i) {
        uint32_t ru = e[i].u, rv = e[i].v;
        while (p[ru] != ru) { p[ru] = p[p[ru]]; ru = p[ru]; }
        while (p[rv] != rv) { p[rv] = p[p[rv]]; rv = p[rv]; }
        if (ru != rv) {
            if (sz[ru] < sz[rv]) { uint32_t t = ru; ru = rv; rv = t; }
            p[rv] = ru; sz[ru] += sz[rv];
            total += e[i].w;
        }
    }
    return total;
}

uint32_t kruskal_comb_splitting(const MstEdge *in, uint32_t m, uint32_t n) {
    MstEdge e[128];
    uint32_t p[64];
    if (m > 128u || n > 64u) { return 0u; }
    for (uint32_t i = 0u; i < m; ++i) { e[i] = in[i]; }
    uint32_t gap = m, swapped = 1u;
    while (gap > 1u || swapped != 0u) {
        gap = (gap * 10u) / 13u;
        if (gap < 1u) { gap = 1u; }
        swapped = 0u;
        for (uint32_t i = 0u; i + gap < m; ++i) {
            if (e[i].w > e[i + gap].w) {
                MstEdge t = e[i]; e[i] = e[i + gap]; e[i + gap] = t; swapped = 1u;
            }
        }
    }
    for (uint32_t i = 0u; i < n; ++i) { p[i] = i; }
    uint32_t total = 0u;
    for (uint32_t i = 0u; i < m; ++i) {
        uint32_t ru = e[i].u, rv = e[i].v;
        while (p[ru] != ru) { uint32_t nxt = p[ru]; p[ru] = p[nxt]; ru = nxt; }
        while (p[rv] != rv) { uint32_t nxt = p[rv]; p[rv] = p[nxt]; rv = nxt; }
        if (ru != rv) { p[rv] = ru; total += e[i].w; }
    }
    return total;
}

uint32_t kruskal_radix_lsd_rank(const MstEdge *in, uint32_t m, uint32_t n) {
    MstEdge a[128], b[128];
    uint32_t p[64];
    uint8_t r[64] = {0};
    if (m > 128u || n > 64u) { return 0u; }
    for (uint32_t i = 0u; i < m; ++i) { a[i] = in[i]; }
    for (uint32_t shift = 0u; shift < 32u; shift += 8u) {
        uint32_t cnt[256] = {0};
        for (uint32_t i = 0u; i < m; ++i) { ++cnt[(a[i].w >> shift) & 0xffu]; }
        for (uint32_t k = 1u; k < 256u; ++k) { cnt[k] += cnt[k - 1u]; }
        for (uint32_t i = m; i > 0u; --i) {
            uint32_t d = (a[i - 1u].w >> shift) & 0xffu;
            b[--cnt[d]] = a[i - 1u];
        }
        for (uint32_t i = 0u; i < m; ++i) { a[i] = b[i]; }
    }
    for (uint32_t i = 0u; i < n; ++i) { p[i] = i; }
    uint32_t total = 0u;
    for (uint32_t i = 0u; i < m; ++i) {
        uint32_t ru = a[i].u, rv = a[i].v;
        while (p[ru] != ru) { ru = p[ru]; }
        while (p[rv] != rv) { rv = p[rv]; }
        if (ru != rv) {
            if (r[ru] < r[rv]) { uint32_t t = ru; ru = rv; rv = t; }
            p[rv] = ru; if (r[ru] == r[rv]) { ++r[ru]; }
            total += a[i].w;
        }
    }
    return total;
}

uint32_t kruskal_selection_sort_dsu(const MstEdge *in, uint32_t m, uint32_t n) {
    MstEdge e[128];
    uint32_t p[64];
    if (m > 128u || n > 64u) { return 0u; }
    for (uint32_t i = 0u; i < m; ++i) { e[i] = in[i]; }
    for (uint32_t i = 0u; i < m; ++i) {
        uint32_t best = i;
        for (uint32_t j = i + 1u; j < m; ++j) {
            if (e[j].w < e[best].w) { best = j; }
        }
        MstEdge t = e[i]; e[i] = e[best]; e[best] = t;
    }
    for (uint32_t i = 0u; i < n; ++i) { p[i] = i; }
    uint32_t total = 0u;
    for (uint32_t i = 0u; i < m; ++i) {
        uint32_t ru = e[i].u, rv = e[i].v;
        while (p[ru] != ru) { ru = p[ru]; }
        while (p[rv] != rv) { rv = p[rv]; }
        if (ru != rv) { p[rv] = ru; total += e[i].w; }
    }
    return total;
}

uint32_t kruskal_heapsort_dsu(const MstEdge *in, uint32_t m, uint32_t n) {
    MstEdge e[128];
    uint32_t p[64], sz[64];
    if (m > 128u || n > 64u) { return 0u; }
    for (uint32_t i = 0u; i < m; ++i) { e[i] = in[i]; }
    for (uint32_t start = m / 2u; start > 0u; --start) {
        uint32_t cur = start - 1u;
        while (2u * cur + 1u < m) {
            uint32_t ch = 2u * cur + 1u;
            if (ch + 1u < m && e[ch + 1u].w > e[ch].w) { ++ch; }
            if (e[cur].w >= e[ch].w) { break; }
            MstEdge t = e[cur]; e[cur] = e[ch]; e[ch] = t; cur = ch;
        }
    }
    for (uint32_t end = m; end > 1u; --end) {
        MstEdge t = e[0]; e[0] = e[end - 1u]; e[end - 1u] = t;
        uint32_t cur = 0u, lim = end - 1u;
        while (2u * cur + 1u < lim) {
            uint32_t ch = 2u * cur + 1u;
            if (ch + 1u < lim && e[ch + 1u].w > e[ch].w) { ++ch; }
            if (e[cur].w >= e[ch].w) { break; }
            MstEdge u = e[cur]; e[cur] = e[ch]; e[ch] = u; cur = ch;
        }
    }
    for (uint32_t i = 0u; i < n; ++i) { p[i] = i; sz[i] = 1u; }
    uint32_t total = 0u;
    for (uint32_t i = 0u; i < m; ++i) {
        uint32_t ru = e[i].u, rv = e[i].v;
        while (p[ru] != ru) { ru = p[ru]; }
        while (p[rv] != rv) { rv = p[rv]; }
        if (ru != rv) {
            if (sz[ru] < sz[rv]) { uint32_t tmp = ru; ru = rv; rv = tmp; }
            p[rv] = ru; sz[ru] += sz[rv]; total += e[i].w;
        }
    }
    return total;
}

uint32_t kruskal_cocktailsort_dsu(const MstEdge *in, uint32_t m, uint32_t n) {
    MstEdge e[128];
    uint32_t p[64];
    if (m > 128u || n > 64u) { return 0u; }
    for (uint32_t i = 0u; i < m; ++i) { e[i] = in[i]; }
    uint32_t lo = 0u, hi = (m > 0u) ? (m - 1u) : 0u, swapped = (m > 1u) ? 1u : 0u;
    while (swapped != 0u) {
        swapped = 0u;
        for (uint32_t i = lo; i < hi; ++i) {
            if (e[i].w > e[i + 1u].w) { MstEdge t = e[i]; e[i] = e[i + 1u]; e[i + 1u] = t; swapped = 1u; }
        }
        if (swapped == 0u || hi == 0u) { break; }
        --hi; swapped = 0u;
        for (uint32_t i = hi; i > lo; --i) {
            if (e[i - 1u].w > e[i].w) { MstEdge t = e[i - 1u]; e[i - 1u] = e[i]; e[i] = t; swapped = 1u; }
        }
        ++lo;
    }
    for (uint32_t i = 0u; i < n; ++i) { p[i] = i; }
    uint32_t total = 0u;
    for (uint32_t i = 0u; i < m; ++i) {
        uint32_t ru = e[i].u, rv = e[i].v;
        while (p[ru] != ru) { ru = p[ru]; }
        while (p[rv] != rv) { rv = p[rv]; }
        if (ru != rv) { p[rv] = ru; total += e[i].w; }
    }
    return total;
}

uint32_t kruskal_oddeven_sort_dsu(const MstEdge *in, uint32_t m, uint32_t n) {
    MstEdge e[128];
    uint32_t p[64];
    if (m > 128u || n > 64u) { return 0u; }
    for (uint32_t i = 0u; i < m; ++i) { e[i] = in[i]; }
    uint32_t sorted = 0u;
    while (sorted == 0u) {
        sorted = 1u;
        for (uint32_t i = 1u; i + 1u < m; i += 2u) {
            if (e[i].w > e[i + 1u].w) { MstEdge t = e[i]; e[i] = e[i + 1u]; e[i + 1u] = t; sorted = 0u; }
        }
        for (uint32_t i = 0u; i + 1u < m; i += 2u) {
            if (e[i].w > e[i + 1u].w) { MstEdge t = e[i]; e[i] = e[i + 1u]; e[i + 1u] = t; sorted = 0u; }
        }
    }
    for (uint32_t i = 0u; i < n; ++i) { p[i] = i; }
    uint32_t total = 0u;
    for (uint32_t i = 0u; i < m; ++i) {
        uint32_t ru = e[i].u, rv = e[i].v;
        while (p[ru] != ru) { p[ru] = p[p[ru]]; ru = p[ru]; }
        while (p[rv] != rv) { p[rv] = p[p[rv]]; rv = p[rv]; }
        if (ru != rv) { p[rv] = ru; total += e[i].w; }
    }
    return total;
}

uint32_t kruskal_maximum_st(const MstEdge *in, uint32_t m, uint32_t n) {
    MstEdge e[128];
    uint32_t p[64];
    if (m > 128u || n > 64u) { return 0u; }
    for (uint32_t i = 0u; i < m; ++i) { e[i] = in[i]; }
    for (uint32_t i = 1u; i < m; ++i) {
        MstEdge key = e[i];
        uint32_t j = i;
        while (j > 0u && e[j - 1u].w < key.w) { e[j] = e[j - 1u]; --j; }
        e[j] = key;
    }
    for (uint32_t i = 0u; i < n; ++i) { p[i] = i; }
    uint32_t total = 0u;
    for (uint32_t i = 0u; i < m; ++i) {
        uint32_t ru = e[i].u, rv = e[i].v;
        while (p[ru] != ru) { ru = p[ru]; }
        while (p[rv] != rv) { rv = p[rv]; }
        if (ru != rv) { p[rv] = ru; total += e[i].w; }
    }
    return total;
}

uint32_t kruskal_bottleneck_weight(const MstEdge *in, uint32_t m, uint32_t n) {
    MstEdge e[128];
    uint32_t p[64];
    if (m > 128u || n > 64u) { return 0u; }
    for (uint32_t i = 0u; i < m; ++i) { e[i] = in[i]; }
    for (uint32_t i = 1u; i < m; ++i) {
        MstEdge key = e[i];
        uint32_t j = i;
        while (j > 0u && e[j - 1u].w > key.w) { e[j] = e[j - 1u]; --j; }
        e[j] = key;
    }
    for (uint32_t i = 0u; i < n; ++i) { p[i] = i; }
    uint32_t max_w = 0u;
    for (uint32_t i = 0u; i < m; ++i) {
        uint32_t ru = e[i].u, rv = e[i].v;
        while (p[ru] != ru) { ru = p[ru]; }
        while (p[rv] != rv) { rv = p[rv]; }
        if (ru != rv) { p[rv] = ru; max_w = e[i].w; }
    }
    return max_w;
}

uint32_t kruskal_forest_weight_k(const MstEdge *in, uint32_t m, uint32_t n, uint32_t k) {
    MstEdge e[128];
    uint32_t p[64];
    if (m > 128u || n > 64u || k == 0u) { return 0u; }
    for (uint32_t i = 0u; i < m; ++i) { e[i] = in[i]; }
    for (uint32_t i = 1u; i < m; ++i) {
        MstEdge key = e[i];
        uint32_t j = i;
        while (j > 0u && e[j - 1u].w > key.w) { e[j] = e[j - 1u]; --j; }
        e[j] = key;
    }
    for (uint32_t i = 0u; i < n; ++i) { p[i] = i; }
    uint32_t comps = n, total = 0u;
    for (uint32_t i = 0u; i < m && comps > k; ++i) {
        uint32_t ru = e[i].u, rv = e[i].v;
        while (p[ru] != ru) { ru = p[ru]; }
        while (p[rv] != rv) { rv = p[rv]; }
        if (ru != rv) { p[rv] = ru; total += e[i].w; --comps; }
    }
    return total;
}

uint32_t kruskal_from_matrix(const uint32_t *wmat, uint32_t n, uint32_t *picked) {
    MstEdge e[128];
    uint32_t m = 0u;
    for (uint32_t u = 0u; u < n; ++u) {
        for (uint32_t v = u + 1u; v < n; ++v) {
            uint32_t w = wmat[(size_t)u * n + v];
            if (w != UINT32_MAX && m < 128u) { e[m].u = u; e[m].v = v; e[m].w = w; ++m; }
        }
    }
    for (uint32_t i = 1u; i < m; ++i) {
        MstEdge key = e[i];
        uint32_t j = i;
        while (j > 0u && e[j - 1u].w > key.w) { e[j] = e[j - 1u]; --j; }
        e[j] = key;
    }
    uint32_t p[64];
    for (uint32_t i = 0u; i < n; ++i) { p[i] = i; }
    uint32_t total = 0u, cnt = 0u;
    for (uint32_t i = 0u; i < m; ++i) {
        uint32_t ru = e[i].u, rv = e[i].v;
        while (p[ru] != ru) { ru = p[ru]; }
        while (p[rv] != rv) { rv = p[rv]; }
        if (ru != rv) { p[rv] = ru; total += e[i].w; ++cnt; }
    }
    *picked = cnt;
    return total;
}

int main(int argc, char **argv) {
    const uint32_t n = 14u;
    uint32_t seed = (argc > 0 && argv[0] != NULL) ? (uint32_t)(unsigned char)argv[0][0] : 0u;
    seed ^= (uint32_t)argc * 29u;
    uint32_t wmat[14 * 14];
    MstEdge edges[128];
    uint32_t m = 0u;
    for (uint32_t i = 0u; i < n * n; ++i) { wmat[i] = UINT32_MAX; }
    for (uint32_t u = 0u; u < n; ++u) {
        for (uint32_t v = u + 1u; v < n; ++v) {
            if (v == u + 1u || ((u * 5u + v * 9u + seed) % 4u == 0u && m < 90u)) {
                uint32_t w = 1u + ((u * 13u + v * 7u + seed) % 97u);
                wmat[(size_t)u * n + v] = w;
                wmat[(size_t)v * n + u] = w;
                edges[m].u = u; edges[m].v = v; edges[m].w = w; ++m;
            }
        }
    }
    uint32_t picked = 0u;
    uint32_t acc = 0u;
    acc += kruskal_insertion_rank(edges, m, n);
    acc += kruskal_shell_halving(edges, m, n) * 2u;
    acc += kruskal_comb_splitting(edges, m, n) * 3u;
    acc += kruskal_radix_lsd_rank(edges, m, n) * 5u;
    acc += kruskal_selection_sort_dsu(edges, m, n) * 7u;
    acc += kruskal_heapsort_dsu(edges, m, n) * 11u;
    acc += kruskal_cocktailsort_dsu(edges, m, n) * 13u;
    acc += kruskal_oddeven_sort_dsu(edges, m, n) * 17u;
    acc += kruskal_maximum_st(edges, m, n) * 19u;
    acc += kruskal_bottleneck_weight(edges, m, n) * 23u;
    acc += kruskal_forest_weight_k(edges, m, n, 3u) * 29u;
    acc += kruskal_from_matrix(wmat, n, &picked) * 31u + picked;
    acc += (uint32_t)(argv[0][0] == 0);
    return (int)(acc & 0x7fu);
}
