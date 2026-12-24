#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t n;
    const uint32_t *offsets;
    const uint32_t *targets;
    const uint32_t *weights;
} PrimCsr;

/* Variants contrast matrix linear/unrolled/d-ary scans, CSR linear/lazy-heap/indexed-heap, bitset frontier, max-ST, and bottleneck. */

uint32_t prim_matrix_linear_scan(const uint32_t *wmat, uint32_t n) {
    uint32_t key[64];
    uint8_t used[64] = {0};
    if (n == 0u || n > 64u) { return 0u; }
    for (uint32_t i = 0u; i < n; ++i) { key[i] = UINT32_MAX; }
    key[0] = 0u;
    uint32_t total = 0u;
    for (uint32_t it = 0u; it < n; ++it) {
        uint32_t u = UINT32_MAX, best = UINT32_MAX;
        for (uint32_t v = 0u; v < n; ++v) {
            if (used[v] == 0u && key[v] < best) { best = key[v]; u = v; }
        }
        if (u == UINT32_MAX) { break; }
        used[u] = 1u; total += best;
        for (uint32_t v = 0u; v < n; ++v) {
            uint32_t w = wmat[(size_t)u * n + v];
            if (used[v] == 0u && w < key[v]) { key[v] = w; }
        }
    }
    return total;
}

uint32_t prim_matrix_with_parent(const uint32_t *wmat, uint32_t n, uint32_t *parent) {
    uint32_t key[64];
    uint8_t used[64] = {0};
    if (n == 0u || n > 64u) { return 0u; }
    for (uint32_t i = 0u; i < n; ++i) { key[i] = UINT32_MAX; parent[i] = UINT32_MAX; }
    key[0] = 0u;
    uint32_t total = 0u;
    for (uint32_t it = 0u; it < n; ++it) {
        uint32_t u = UINT32_MAX, best = UINT32_MAX;
        for (uint32_t v = 0u; v < n; ++v) {
            if (used[v] == 0u && key[v] < best) { best = key[v]; u = v; }
        }
        if (u == UINT32_MAX) { break; }
        used[u] = 1u; total += best;
        for (uint32_t v = 0u; v < n; ++v) {
            uint32_t w = wmat[(size_t)u * n + v];
            if (used[v] == 0u && w < key[v]) { key[v] = w; parent[v] = u; }
        }
    }
    return total;
}

uint32_t prim_matrix_unrolled_scan(const uint32_t *wmat, uint32_t n) {
    uint32_t key[64];
    uint8_t used[64] = {0};
    if (n == 0u || n > 64u) { return 0u; }
    for (uint32_t i = 0u; i < n; ++i) { key[i] = UINT32_MAX; }
    key[0] = 0u;
    uint32_t total = 0u;
    for (uint32_t it = 0u; it < n; ++it) {
        uint32_t u0 = UINT32_MAX, b0 = UINT32_MAX, u1 = UINT32_MAX, b1 = UINT32_MAX;
        uint32_t v = 0u;
        for (; v + 1u < n; v += 2u) {
            if (used[v] == 0u && key[v] < b0) { b0 = key[v]; u0 = v; }
            if (used[v + 1u] == 0u && key[v + 1u] < b1) { b1 = key[v + 1u]; u1 = v + 1u; }
        }
        if (v < n && used[v] == 0u && key[v] < b0) { b0 = key[v]; u0 = v; }
        uint32_t u = (b1 < b0) ? u1 : u0;
        uint32_t best = (b1 < b0) ? b1 : b0;
        if (u == UINT32_MAX) { break; }
        used[u] = 1u; total += best;
        for (uint32_t x = 0u; x < n; ++x) {
            uint32_t w = wmat[(size_t)u * n + x];
            if (used[x] == 0u && w < key[x]) { key[x] = w; }
        }
    }
    return total;
}

uint32_t prim_csr_linear_scan(const PrimCsr *g) {
    uint32_t key[64];
    uint8_t used[64] = {0};
    if (g->n == 0u || g->n > 64u) { return 0u; }
    for (uint32_t i = 0u; i < g->n; ++i) { key[i] = UINT32_MAX; }
    key[0] = 0u;
    uint32_t total = 0u;
    for (uint32_t it = 0u; it < g->n; ++it) {
        uint32_t u = UINT32_MAX, best = UINT32_MAX;
        for (uint32_t v = 0u; v < g->n; ++v) {
            if (used[v] == 0u && key[v] < best) { best = key[v]; u = v; }
        }
        if (u == UINT32_MAX) { break; }
        used[u] = 1u; total += best;
        for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
            uint32_t v = g->targets[e], w = g->weights[e];
            if (used[v] == 0u && w < key[v]) { key[v] = w; }
        }
    }
    return total;
}

uint32_t prim_csr_minheap(const PrimCsr *g) {
    uint32_t hv[256], hw[256];
    uint8_t used[64] = {0};
    uint32_t hsz = 0u, total = 0u;
    if (g->n == 0u || g->n > 64u) { return 0u; }
    hv[hsz] = 0u; hw[hsz] = 0u; ++hsz;
    while (hsz > 0u) {
        uint32_t u = hv[0], wu = hw[0];
        hv[0] = hv[--hsz]; hw[0] = hw[hsz];
        uint32_t cur = 0u;
        while (2u * cur + 1u < hsz) {
            uint32_t ch = 2u * cur + 1u;
            if (ch + 1u < hsz && hw[ch + 1u] < hw[ch]) { ++ch; }
            if (hw[cur] <= hw[ch]) { break; }
            uint32_t tv = hv[cur], tw = hw[cur];
            hv[cur] = hv[ch]; hw[cur] = hw[ch]; hv[ch] = tv; hw[ch] = tw; cur = ch;
        }
        if (used[u] != 0u) { continue; }
        used[u] = 1u; total += wu;
        for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
            uint32_t v = g->targets[e], w = g->weights[e];
            if (used[v] == 0u && hsz < 256u) {
                uint32_t k = hsz++; hv[k] = v; hw[k] = w;
                while (k > 0u && hw[k] < hw[(k - 1u) / 2u]) {
                    uint32_t tv = hv[k], tw = hw[k];
                    hv[k] = hv[(k - 1u) / 2u]; hw[k] = hw[(k - 1u) / 2u];
                    hv[(k - 1u) / 2u] = tv; hw[(k - 1u) / 2u] = tw; k = (k - 1u) / 2u;
                }
            }
        }
    }
    return total;
}

uint32_t prim_csr_indexed_heap(const PrimCsr *g) {
    uint32_t key[64], heap[64], pos[64];
    uint8_t used[64] = {0};
    uint32_t hsz = 0u, total = 0u;
    if (g->n == 0u || g->n > 64u) { return 0u; }
    for (uint32_t i = 0u; i < g->n; ++i) { key[i] = UINT32_MAX; pos[i] = UINT32_MAX; }
    key[0] = 0u; heap[hsz] = 0u; pos[0] = hsz++;
    while (hsz > 0u) {
        uint32_t u = heap[0];
        pos[u] = UINT32_MAX; used[u] = 1u; total += key[u];
        heap[0] = heap[--hsz];
        if (hsz > 0u) { pos[heap[0]] = 0u; }
        uint32_t cur = 0u;
        while (2u * cur + 1u < hsz) {
            uint32_t ch = 2u * cur + 1u;
            if (ch + 1u < hsz && key[heap[ch + 1u]] < key[heap[ch]]) { ++ch; }
            if (key[heap[cur]] <= key[heap[ch]]) { break; }
            uint32_t t = heap[cur]; heap[cur] = heap[ch]; heap[ch] = t;
            pos[heap[cur]] = cur; pos[heap[ch]] = ch; cur = ch;
        }
        for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
            uint32_t v = g->targets[e], w = g->weights[e];
            if (used[v] == 0u && w < key[v]) {
                key[v] = w;
                uint32_t k = (pos[v] == UINT32_MAX) ? hsz++ : pos[v];
                heap[k] = v; pos[v] = k;
                while (k > 0u && key[heap[k]] < key[heap[(k - 1u) / 2u]]) {
                    uint32_t t = heap[k]; heap[k] = heap[(k - 1u) / 2u]; heap[(k - 1u) / 2u] = t;
                    pos[heap[k]] = k; pos[heap[(k - 1u) / 2u]] = (k - 1u) / 2u; k = (k - 1u) / 2u;
                }
            }
        }
    }
    return total;
}

uint32_t prim_bitset_frontier(const uint32_t *wmat, uint32_t n) {
    uint32_t key[64];
    uint64_t rem = (n >= 64u) ? ~UINT64_C(0) : ((UINT64_C(1) << n) - 1u);
    if (n == 0u || n > 64u) { return 0u; }
    for (uint32_t i = 0u; i < n; ++i) { key[i] = UINT32_MAX; }
    key[0] = 0u;
    uint32_t total = 0u;
    while (rem != 0u) {
        uint32_t u = UINT32_MAX, best = UINT32_MAX;
        for (uint32_t v = 0u; v < n; ++v) {
            if (((rem >> v) & 1u) != 0u && key[v] < best) { best = key[v]; u = v; }
        }
        if (u == UINT32_MAX) { break; }
        rem &= ~(UINT64_C(1) << u); total += best;
        for (uint32_t v = 0u; v < n; ++v) {
            uint32_t w = wmat[(size_t)u * n + v];
            if (((rem >> v) & 1u) != 0u && w < key[v]) { key[v] = w; }
        }
    }
    return total;
}

uint32_t prim_matrix_dary_heap(const uint32_t *wmat, uint32_t n) {
    uint32_t key[64], heap[64], pos[64];
    uint8_t used[64] = {0};
    uint32_t hsz = 0u, total = 0u;
    if (n == 0u || n > 64u) { return 0u; }
    for (uint32_t i = 0u; i < n; ++i) { key[i] = UINT32_MAX; pos[i] = UINT32_MAX; }
    key[0] = 0u; heap[hsz] = 0u; pos[0] = hsz++;
    while (hsz > 0u) {
        uint32_t u = heap[0];
        pos[u] = UINT32_MAX; used[u] = 1u; total += key[u];
        heap[0] = heap[--hsz]; if (hsz > 0u) { pos[heap[0]] = 0u; }
        uint32_t cur = 0u;
        while (4u * cur + 1u < hsz) {
            uint32_t ch = 4u * cur + 1u;
            for (uint32_t d = 2u; d <= 4u && 4u * cur + d < hsz; ++d) {
                if (key[heap[4u * cur + d]] < key[heap[ch]]) { ch = 4u * cur + d; }
            }
            if (key[heap[cur]] <= key[heap[ch]]) { break; }
            uint32_t t = heap[cur]; heap[cur] = heap[ch]; heap[ch] = t;
            pos[heap[cur]] = cur; pos[heap[ch]] = ch; cur = ch;
        }
        for (uint32_t v = 0u; v < n; ++v) {
            uint32_t w = wmat[(size_t)u * n + v];
            if (used[v] == 0u && w < key[v]) {
                key[v] = w;
                uint32_t k = (pos[v] == UINT32_MAX) ? hsz++ : pos[v];
                heap[k] = v; pos[v] = k;
                while (k > 0u && key[heap[k]] < key[heap[(k - 1u) / 4u]]) {
                    uint32_t t = heap[k]; heap[k] = heap[(k - 1u) / 4u]; heap[(k - 1u) / 4u] = t;
                    pos[heap[k]] = k; pos[heap[(k - 1u) / 4u]] = (k - 1u) / 4u; k = (k - 1u) / 4u;
                }
            }
        }
    }
    return total;
}

uint32_t prim_maximum_st_matrix(const uint32_t *wmat, uint32_t n) {
    uint32_t key[64] = {0};
    uint8_t used[64] = {0};
    if (n == 0u || n > 64u) { return 0u; }
    uint32_t total = 0u;
    for (uint32_t it = 0u; it < n; ++it) {
        uint32_t u = UINT32_MAX, best = 0u;
        for (uint32_t v = 0u; v < n; ++v) {
            if (used[v] == 0u && (u == UINT32_MAX || key[v] > best)) { best = key[v]; u = v; }
        }
        if (u == UINT32_MAX) { break; }
        used[u] = 1u; total += best;
        for (uint32_t v = 0u; v < n; ++v) {
            uint32_t w = wmat[(size_t)u * n + v];
            if (used[v] == 0u && w != UINT32_MAX && w > key[v]) { key[v] = w; }
        }
    }
    return total;
}

uint32_t prim_bottleneck_matrix(const uint32_t *wmat, uint32_t n) {
    uint32_t key[64];
    uint8_t used[64] = {0};
    if (n == 0u || n > 64u) { return 0u; }
    for (uint32_t i = 0u; i < n; ++i) { key[i] = UINT32_MAX; }
    key[0] = 0u;
    uint32_t max_w = 0u;
    for (uint32_t it = 0u; it < n; ++it) {
        uint32_t u = UINT32_MAX, best = UINT32_MAX;
        for (uint32_t v = 0u; v < n; ++v) {
            if (used[v] == 0u && key[v] < best) { best = key[v]; u = v; }
        }
        if (u == UINT32_MAX) { break; }
        used[u] = 1u; if (best > max_w) { max_w = best; }
        for (uint32_t v = 0u; v < n; ++v) {
            uint32_t w = wmat[(size_t)u * n + v];
            if (used[v] == 0u && w < key[v]) { key[v] = w; }
        }
    }
    return max_w;
}

uint32_t prim_from_root_csr(const PrimCsr *g, uint32_t root) {
    uint32_t key[64];
    uint8_t used[64] = {0};
    if (g->n == 0u || g->n > 64u || root >= g->n) { return 0u; }
    for (uint32_t i = 0u; i < g->n; ++i) { key[i] = UINT32_MAX; }
    key[root] = 0u;
    uint32_t total = 0u;
    for (uint32_t it = 0u; it < g->n; ++it) {
        uint32_t u = UINT32_MAX, best = UINT32_MAX;
        for (uint32_t v = 0u; v < g->n; ++v) {
            if (used[v] == 0u && key[v] < best) { best = key[v]; u = v; }
        }
        if (u == UINT32_MAX) { break; }
        used[u] = 1u; total += best;
        for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
            uint32_t v = g->targets[e], w = g->weights[e];
            if (used[v] == 0u && w < key[v]) { key[v] = w; }
        }
    }
    return total;
}

uint32_t prim_sum_parent_edges(const uint32_t *wmat, uint32_t n, const uint32_t *parent) {
    uint32_t total = 0u;
    for (uint32_t v = 0u; v < n; ++v) {
        uint32_t p = parent[v];
        if (p < n) { total += wmat[(size_t)p * n + v]; }
    }
    return total;
}

int main(int argc, char **argv) {
    const uint32_t n = 16u;
    uint32_t seed = (argc > 0 && argv[0] != NULL) ? (uint32_t)(unsigned char)argv[0][0] : 0u;
    seed ^= (uint32_t)argc * 31u;
    uint32_t wmat[16 * 16];
    for (uint32_t i = 0u; i < n * n; ++i) { wmat[i] = UINT32_MAX; }
    for (uint32_t u = 0u; u < n; ++u) {
        for (uint32_t v = u + 1u; v < n; ++v) {
            if (v == u + 1u || ((u * 7u + v * 11u + seed) % 3u == 0u)) {
                uint32_t w = 1u + ((u * 17u + v * 5u + seed) % 89u);
                wmat[(size_t)u * n + v] = w;
                wmat[(size_t)v * n + u] = w;
            }
        }
    }
    uint32_t offsets[17] = {0}, targets[16 * 16], weights[16 * 16], ecnt = 0u;
    for (uint32_t u = 0u; u < n; ++u) {
        offsets[u] = ecnt;
        for (uint32_t v = 0u; v < n; ++v) {
            if (wmat[(size_t)u * n + v] != UINT32_MAX) {
                targets[ecnt] = v; weights[ecnt] = wmat[(size_t)u * n + v]; ++ecnt;
            }
        }
    }
    offsets[n] = ecnt;
    PrimCsr csr = {n, offsets, targets, weights};

    uint32_t parent[16] = {0};
    uint32_t acc = 0u;
    acc += prim_matrix_linear_scan(wmat, n);
    acc += prim_matrix_with_parent(wmat, n, parent) * 2u;
    acc += prim_sum_parent_edges(wmat, n, parent) * 3u;
    acc += prim_matrix_unrolled_scan(wmat, n) * 5u;
    acc += prim_csr_linear_scan(&csr) * 7u;
    acc += prim_csr_minheap(&csr) * 11u;
    acc += prim_csr_indexed_heap(&csr) * 13u;
    acc += prim_bitset_frontier(wmat, n) * 17u;
    acc += prim_matrix_dary_heap(wmat, n) * 19u;
    acc += prim_maximum_st_matrix(wmat, n) * 23u;
    acc += prim_bottleneck_matrix(wmat, n) * 29u;
    acc += prim_from_root_csr(&csr, 3u) * 31u;
    acc += (uint32_t)(argv[0][0] == 0);
    return (int)(acc & 0x7fu);
}
