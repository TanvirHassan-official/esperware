#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    size_t n;
    uint32_t offsets[33];
    uint32_t adj[1024];
} BkCsr;

typedef struct {
    uint32_t r;
    uint32_t p;
    uint32_t x;
} BkFrame;

/* Contrasts basic, pivoted, degeneracy-ordered, iterative, 64-bit, CSR, and weighted Bron-Kerbosch. */

static uint32_t bk_lsb32(uint32_t m) {
    uint32_t i = 0u;
    while (i < 32u && ((m >> i) & 1u) == 0u) {
        i++;
    }
    return i;
}

static uint32_t bk_count32(uint32_t m) {
    uint32_t c = 0u;
    while (m != 0u) {
        m &= (m - 1u);
        c++;
    }
    return c;
}

static uint32_t bk_lsb64(uint64_t m) {
    uint32_t i = 0u;
    while (i < 64u && ((m >> i) & UINT64_C(1)) == 0u) {
        i++;
    }
    return i;
}

static uint32_t bk_count64(uint64_t m) {
    uint32_t c = 0u;
    while (m != 0u) {
        m &= (m - UINT64_C(1));
        c++;
    }
    return c;
}

static uint32_t bk_basic_rec(const uint32_t *adj, uint32_t r, uint32_t p, uint32_t x) {
    if (p == 0u && x == 0u) {
        return (r != 0u) ? 1u : 0u;
    }
    uint32_t total = 0u;
    uint32_t cand = p;
    while (cand != 0u) {
        uint32_t v = bk_lsb32(cand);
        uint32_t bit = 1u << v;
        total += bk_basic_rec(adj, r | bit, p & adj[v], x & adj[v]);
        p &= ~bit;
        x |= bit;
        cand &= ~bit;
    }
    return total;
}

static uint32_t bk_pivot_maxdeg_rec(const uint32_t *adj, uint32_t r, uint32_t p, uint32_t x) {
    if (p == 0u && x == 0u) {
        return (r != 0u) ? 1u : 0u;
    }
    uint32_t px = p | x;
    uint32_t pivot = 0u;
    uint32_t best = 0u;
    uint32_t scan = px;
    while (scan != 0u) {
        uint32_t u = bk_lsb32(scan);
        uint32_t deg = bk_count32(p & adj[u]);
        if (deg >= best) {
            best = deg;
            pivot = u;
        }
        scan &= ~(1u << u);
    }
    uint32_t total = 0u;
    uint32_t cand = p & ~adj[pivot];
    while (cand != 0u) {
        uint32_t v = bk_lsb32(cand);
        uint32_t bit = 1u << v;
        total += bk_pivot_maxdeg_rec(adj, r | bit, p & adj[v], x & adj[v]);
        p &= ~bit;
        x |= bit;
        cand &= ~bit;
    }
    return total;
}

static uint32_t bk_pivot_first_rec(const uint32_t *adj, uint32_t r, uint32_t p, uint32_t x) {
    if (p == 0u && x == 0u) {
        return (r != 0u) ? 1u : 0u;
    }
    uint32_t pivot = bk_lsb32(p | x);
    uint32_t total = 0u;
    uint32_t cand = p & ~adj[pivot];
    while (cand != 0u) {
        uint32_t v = bk_lsb32(cand);
        uint32_t bit = 1u << v;
        total += bk_pivot_first_rec(adj, r | bit, p & adj[v], x & adj[v]);
        p &= ~bit;
        x |= bit;
        cand &= ~bit;
    }
    return total;
}

static uint32_t bk_degeneracy_order(const uint32_t *adj, size_t n, uint32_t *order) {
    uint32_t alive = (n >= 32u) ? UINT32_MAX : ((1u << n) - 1u);
    uint32_t degen = 0u;
    for (size_t step = 0u; step < n; step++) {
        uint32_t scan = alive;
        uint32_t pick = 0u;
        uint32_t best_deg = UINT32_MAX;
        while (scan != 0u) {
            uint32_t u = bk_lsb32(scan);
            uint32_t d = bk_count32(adj[u] & alive);
            if (d < best_deg) {
                best_deg = d;
                pick = u;
            }
            scan &= ~(1u << u);
        }
        if (best_deg > degen) {
            degen = best_deg;
        }
        order[step] = pick;
        alive &= ~(1u << pick);
    }
    return degen;
}

static uint32_t bk_max_size_u32(const uint32_t *adj, uint32_t r, uint32_t p, uint32_t x) {
    if (p == 0u && x == 0u) {
        return bk_count32(r);
    }
    uint32_t pivot = bk_lsb32(p | x);
    uint32_t best = 0u;
    uint32_t cand = p & ~adj[pivot];
    while (cand != 0u) {
        uint32_t v = bk_lsb32(cand);
        uint32_t bit = 1u << v;
        uint32_t sz = bk_max_size_u32(adj, r | bit, p & adj[v], x & adj[v]);
        if (sz > best) {
            best = sz;
        }
        p &= ~bit;
        x |= bit;
        cand &= ~bit;
    }
    return best;
}

static uint32_t bk_degeneracy_max_clique(const uint32_t *adj, size_t n) {
    uint32_t order[32];
    (void)bk_degeneracy_order(adj, n, order);
    uint32_t seen = 0u;
    uint32_t all = (n >= 32u) ? UINT32_MAX : ((1u << n) - 1u);
    uint32_t best = 0u;
    for (size_t i = 0u; i < n; i++) {
        uint32_t v = order[i];
        uint32_t p = adj[v] & (all & ~seen & ~(1u << v));
        uint32_t x = adj[v] & seen;
        uint32_t sz = bk_max_size_u32(adj, 1u << v, p, x);
        if (sz > best) {
            best = sz;
        }
        seen |= (1u << v);
    }
    return best;
}

static uint32_t bk_iter_stack_u32(const uint32_t *adj, size_t n) {
    BkFrame stack[256];
    size_t top = 0u;
    uint32_t all = (n >= 32u) ? UINT32_MAX : ((1u << n) - 1u);
    stack[top++] = (BkFrame){0u, all, 0u};
    uint32_t total = 0u;
    while (top > 0u) {
        BkFrame f = stack[--top];
        if (f.p == 0u && f.x == 0u) {
            total += (f.r != 0u) ? 1u : 0u;
            continue;
        }
        uint32_t pivot = bk_lsb32(f.p | f.x);
        uint32_t cand = f.p & ~adj[pivot];
        while (cand != 0u) {
            uint32_t v = bk_lsb32(cand);
            uint32_t bit = 1u << v;
            if (top < 256u) {
                stack[top++] = (BkFrame){f.r | bit, f.p & adj[v], f.x & adj[v]};
            }
            f.p &= ~bit;
            f.x |= bit;
            cand &= ~bit;
        }
    }
    return total;
}

static uint32_t bk_max_size_u64(const uint64_t *adj, uint64_t r, uint64_t p, uint64_t x) {
    if (p == 0u && x == 0u) {
        return bk_count64(r);
    }
    uint32_t pivot = bk_lsb64(p | x);
    uint32_t best = 0u;
    uint64_t cand = p & ~adj[pivot];
    while (cand != 0u) {
        uint32_t v = bk_lsb64(cand);
        uint64_t bit = UINT64_C(1) << v;
        uint32_t sz = bk_max_size_u64(adj, r | bit, p & adj[v], x & adj[v]);
        if (sz > best) {
            best = sz;
        }
        p &= ~bit;
        x |= bit;
        cand &= ~bit;
    }
    return best;
}

static bool bk_k_clique_exists(const uint32_t *adj, uint32_t r_sz, uint32_t p, uint32_t k) {
    if (r_sz == k) {
        return true;
    }
    if (r_sz + bk_count32(p) < k) {
        return false;
    }
    uint32_t cand = p;
    while (cand != 0u) {
        uint32_t v = bk_lsb32(cand);
        uint32_t bit = 1u << v;
        if (bk_k_clique_exists(adj, r_sz + 1u, p & adj[v], k)) {
            return true;
        }
        p &= ~bit;
        cand &= ~bit;
    }
    return false;
}

static uint32_t bk_csr_pivot_count(const BkCsr *g) {
    uint32_t adj[32] = {0};
    for (size_t u = 0u; u < g->n; u++) {
        for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; e++) {
            adj[u] |= (1u << g->adj[e]);
        }
    }
    uint32_t all = (g->n >= 32u) ? UINT32_MAX : ((1u << g->n) - 1u);
    return bk_pivot_maxdeg_rec(adj, 0u, all, 0u);
}

static uint32_t bk_weighted_max_clique(const uint32_t *adj, const uint32_t *w, uint32_t r_w, uint32_t p, uint32_t x) {
    if (p == 0u && x == 0u) {
        return r_w;
    }
    uint32_t pivot = bk_lsb32(p | x);
    uint32_t best = 0u;
    uint32_t cand = p & ~adj[pivot];
    while (cand != 0u) {
        uint32_t v = bk_lsb32(cand);
        uint32_t bit = 1u << v;
        uint32_t val = bk_weighted_max_clique(adj, w, r_w + w[v], p & adj[v], x & adj[v]);
        if (val > best) {
            best = val;
        }
        p &= ~bit;
        x |= bit;
        cand &= ~bit;
    }
    return best;
}

static uint32_t bk_verify_clique_mask(const uint32_t *adj, uint32_t mask) {
    uint32_t scan = mask;
    while (scan != 0u) {
        uint32_t u = bk_lsb32(scan);
        uint32_t others = mask & ~(1u << u);
        if ((adj[u] & others) != others) {
            return 0u;
        }
        scan &= ~(1u << u);
    }
    return bk_count32(mask);
}

int main(int argc, char **argv) {
    const size_t n = 12u;
    uint32_t seed = (uint32_t)argc;
    if (argc > 0 && argv != NULL && argv[0] != NULL) {
        seed ^= (uint32_t)(unsigned char)argv[0][0];
    }

    uint32_t adj32[32] = {0};
    uint64_t adj64[32] = {0};
    uint32_t w[32] = {0};
    for (size_t u = 0u; u < n; u++) {
        w[u] = (uint32_t)((u * 3u + seed) % 11u) + 1u;
        for (size_t v = u + 1u; v < n; v++) {
            uint32_t h = (uint32_t)(u * 17u + v * 5u + seed);
            if ((h % 3u) != 0u) {
                adj32[u] |= (1u << v);
                adj32[v] |= (1u << u);
                adj64[u] |= (UINT64_C(1) << v);
                adj64[v] |= (UINT64_C(1) << u);
            }
        }
    }

    BkCsr csr = {0};
    csr.n = n;
    uint32_t pos = 0u;
    for (size_t u = 0u; u < n; u++) {
        csr.offsets[u] = pos;
        for (size_t v = 0u; v < n; v++) {
            if (((adj32[u] >> v) & 1u) != 0u) {
                csr.adj[pos++] = (uint32_t)v;
            }
        }
    }
    csr.offsets[n] = pos;

    uint32_t all32 = (1u << n) - 1u;
    uint64_t all64 = (UINT64_C(1) << n) - UINT64_C(1);
    uint32_t order[32];
    uint32_t acc = 0u;
    acc = acc * 31u + bk_basic_rec(adj32, 0u, all32, 0u);
    acc = acc * 31u + bk_pivot_maxdeg_rec(adj32, 0u, all32, 0u);
    acc = acc * 31u + bk_pivot_first_rec(adj32, 0u, all32, 0u);
    acc = acc * 31u + bk_degeneracy_order(adj32, n, order);
    acc = acc * 31u + bk_degeneracy_max_clique(adj32, n);
    acc = acc * 31u + bk_iter_stack_u32(adj32, n);
    acc = acc * 31u + bk_max_size_u32(adj32, 0u, all32, 0u);
    acc = acc * 31u + bk_max_size_u64(adj64, 0u, all64, 0u);
    acc = acc * 31u + (uint32_t)bk_k_clique_exists(adj32, 0u, all32, 4u);
    acc = acc * 31u + bk_csr_pivot_count(&csr);
    acc = acc * 31u + bk_weighted_max_clique(adj32, w, 0u, all32, 0u);
    acc = acc * 31u + bk_verify_clique_mask(adj32, 3u);
    acc ^= (argc > 0 && argv != NULL && argv[0] != NULL && argv[0][0] == 0) ? 1u : 0u;
    return (int)(acc & 0x7fu);
}
