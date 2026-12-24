#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t n;
    const uint32_t *offsets;
    const uint32_t *targets;
} SccCsr;

/* Variants contrast Kosaraju, iterative Tarjan, iterative Gabow, bitset closure/FB, and condensation queries. */

uint32_t scc_kosaraju_adj(const uint8_t *adj, uint32_t n, uint32_t *comp) {
    uint8_t seen[64] = {0};
    uint32_t stack[64], next_v[64], order[64];
    uint32_t ord_n = 0u, comps = 0u;
    if (n > 64u) { return 0u; }
    for (uint32_t s = 0u; s < n; ++s) {
        if (seen[s] != 0u) { continue; }
        uint32_t top = 0u;
        seen[s] = 1u; next_v[s] = 0u; stack[top++] = s;
        while (top > 0u) {
            uint32_t u = stack[top - 1u];
            uint32_t v = next_v[u];
            while (v < n && (adj[(size_t)u * n + v] == 0u || seen[v] != 0u)) { ++v; }
            if (v == n) { order[ord_n++] = u; --top; }
            else { next_v[u] = v + 1u; seen[v] = 1u; next_v[v] = 0u; stack[top++] = v; }
        }
    }
    for (uint32_t i = 0u; i < n; ++i) { comp[i] = UINT32_MAX; }
    for (uint32_t idx = n; idx > 0u; --idx) {
        uint32_t s = order[idx - 1u];
        if (comp[s] != UINT32_MAX) { continue; }
        uint32_t top = 0u;
        comp[s] = comps; stack[top++] = s;
        while (top > 0u) {
            uint32_t u = stack[--top];
            for (uint32_t v = 0u; v < n; ++v) {
                if (adj[(size_t)v * n + u] != 0u && comp[v] == UINT32_MAX) {
                    comp[v] = comps; stack[top++] = v;
                }
            }
        }
        ++comps;
    }
    return comps;
}

uint32_t scc_kosaraju_csr(const SccCsr *g, uint32_t *comp) {
    uint8_t seen[64] = {0};
    uint32_t stack[64], eidx[64], order[64];
    uint32_t ord_n = 0u, comps = 0u;
    if (g->n > 64u) { return 0u; }
    for (uint32_t s = 0u; s < g->n; ++s) {
        if (seen[s] != 0u) { continue; }
        uint32_t top = 0u;
        seen[s] = 1u; eidx[s] = g->offsets[s]; stack[top++] = s;
        while (top > 0u) {
            uint32_t u = stack[top - 1u];
            if (eidx[u] == g->offsets[u + 1u]) { order[ord_n++] = u; --top; }
            else {
                uint32_t v = g->targets[eidx[u]++];
                if (seen[v] == 0u) { seen[v] = 1u; eidx[v] = g->offsets[v]; stack[top++] = v; }
            }
        }
    }
    for (uint32_t i = 0u; i < g->n; ++i) { comp[i] = UINT32_MAX; }
    for (uint32_t idx = g->n; idx > 0u; --idx) {
        uint32_t s = order[idx - 1u];
        if (comp[s] != UINT32_MAX) { continue; }
        uint32_t top = 0u;
        comp[s] = comps; stack[top++] = s;
        while (top > 0u) {
            uint32_t u = stack[--top];
            for (uint32_t v = 0u; v < g->n; ++v) {
                if (comp[v] != UINT32_MAX) { continue; }
                for (uint32_t e = g->offsets[v]; e < g->offsets[v + 1u]; ++e) {
                    if (g->targets[e] == u) { comp[v] = comps; stack[top++] = v; break; }
                }
            }
        }
        ++comps;
    }
    return comps;
}

uint32_t scc_tarjan_iter_adj(const uint8_t *adj, uint32_t n, uint32_t *comp) {
    uint32_t disc[64] = {0}, low[64] = {0};
    uint32_t call[64], next_v[64], tstack[64];
    uint64_t on_stack = 0u;
    uint32_t timer = 0u, ttop = 0u, comps = 0u;
    if (n > 64u) { return 0u; }
    for (uint32_t s = 0u; s < n; ++s) {
        if (disc[s] != 0u) { continue; }
        uint32_t ctop = 0u;
        disc[s] = low[s] = ++timer; next_v[s] = 0u;
        tstack[ttop++] = s; on_stack |= UINT64_C(1) << s;
        call[ctop++] = s;
        while (ctop > 0u) {
            uint32_t u = call[ctop - 1u];
            uint32_t v = next_v[u];
            while (v < n && adj[(size_t)u * n + v] == 0u) { ++v; }
            if (v < n) {
                next_v[u] = v + 1u;
                if (disc[v] == 0u) {
                    disc[v] = low[v] = ++timer; next_v[v] = 0u;
                    tstack[ttop++] = v; on_stack |= UINT64_C(1) << v;
                    call[ctop++] = v;
                } else if (((on_stack >> v) & 1u) != 0u && disc[v] < low[u]) {
                    low[u] = disc[v];
                }
            } else {
                --ctop;
                if (low[u] == disc[u]) {
                    uint32_t w;
                    do {
                        w = tstack[--ttop];
                        on_stack &= ~(UINT64_C(1) << w);
                        comp[w] = comps;
                    } while (w != u);
                    ++comps;
                }
                if (ctop > 0u && low[u] < low[call[ctop - 1u]]) {
                    low[call[ctop - 1u]] = low[u];
                }
            }
        }
    }
    return comps;
}

uint32_t scc_tarjan_iter_csr(const SccCsr *g, uint32_t *comp) {
    uint32_t disc[64] = {0}, low[64] = {0};
    uint32_t call[64], eidx[64], tstack[64];
    uint64_t on_stack = 0u;
    uint32_t timer = 0u, ttop = 0u, comps = 0u;
    if (g->n > 64u) { return 0u; }
    for (uint32_t s = 0u; s < g->n; ++s) {
        if (disc[s] != 0u) { continue; }
        uint32_t ctop = 0u;
        disc[s] = low[s] = ++timer; eidx[s] = g->offsets[s];
        tstack[ttop++] = s; on_stack |= UINT64_C(1) << s;
        call[ctop++] = s;
        while (ctop > 0u) {
            uint32_t u = call[ctop - 1u];
            if (eidx[u] < g->offsets[u + 1u]) {
                uint32_t v = g->targets[eidx[u]++];
                if (disc[v] == 0u) {
                    disc[v] = low[v] = ++timer; eidx[v] = g->offsets[v];
                    tstack[ttop++] = v; on_stack |= UINT64_C(1) << v;
                    call[ctop++] = v;
                } else if (((on_stack >> v) & 1u) != 0u && disc[v] < low[u]) {
                    low[u] = disc[v];
                }
            } else {
                --ctop;
                if (low[u] == disc[u]) {
                    uint32_t w;
                    do {
                        w = tstack[--ttop];
                        on_stack &= ~(UINT64_C(1) << w);
                        comp[w] = comps;
                    } while (w != u);
                    ++comps;
                }
                if (ctop > 0u && low[u] < low[call[ctop - 1u]]) {
                    low[call[ctop - 1u]] = low[u];
                }
            }
        }
    }
    return comps;
}

uint32_t scc_gabow_iter_adj(const uint8_t *adj, uint32_t n, uint32_t *comp) {
    uint32_t pre[64] = {0};
    uint32_t call[64], next_v[64], s_stk[64], p_stk[64];
    uint32_t timer = 0u, s_top = 0u, p_top = 0u, comps = 0u;
    if (n > 64u) { return 0u; }
    for (uint32_t i = 0u; i < n; ++i) { comp[i] = UINT32_MAX; }
    for (uint32_t r = 0u; r < n; ++r) {
        if (pre[r] != 0u) { continue; }
        uint32_t ctop = 0u;
        pre[r] = ++timer; next_v[r] = 0u;
        s_stk[s_top++] = r; p_stk[p_top++] = r; call[ctop++] = r;
        while (ctop > 0u) {
            uint32_t u = call[ctop - 1u];
            uint32_t v = next_v[u];
            while (v < n && adj[(size_t)u * n + v] == 0u) { ++v; }
            if (v < n) {
                next_v[u] = v + 1u;
                if (pre[v] == 0u) {
                    pre[v] = ++timer; next_v[v] = 0u;
                    s_stk[s_top++] = v; p_stk[p_top++] = v; call[ctop++] = v;
                } else if (comp[v] == UINT32_MAX) {
                    while (p_top > 0u && pre[p_stk[p_top - 1u]] > pre[v]) { --p_top; }
                }
            } else {
                --ctop;
                if (p_top > 0u && p_stk[p_top - 1u] == u) {
                    --p_top;
                    uint32_t w;
                    do { w = s_stk[--s_top]; comp[w] = comps; } while (w != u);
                    ++comps;
                }
            }
        }
    }
    return comps;
}

uint32_t scc_gabow_iter_csr(const SccCsr *g, uint32_t *comp) {
    uint32_t pre[64] = {0};
    uint32_t call[64], eidx[64], s_stk[64], p_stk[64];
    uint32_t timer = 0u, s_top = 0u, p_top = 0u, comps = 0u;
    if (g->n > 64u) { return 0u; }
    for (uint32_t i = 0u; i < g->n; ++i) { comp[i] = UINT32_MAX; }
    for (uint32_t r = 0u; r < g->n; ++r) {
        if (pre[r] != 0u) { continue; }
        uint32_t ctop = 0u;
        pre[r] = ++timer; eidx[r] = g->offsets[r];
        s_stk[s_top++] = r; p_stk[p_top++] = r; call[ctop++] = r;
        while (ctop > 0u) {
            uint32_t u = call[ctop - 1u];
            if (eidx[u] < g->offsets[u + 1u]) {
                uint32_t v = g->targets[eidx[u]++];
                if (pre[v] == 0u) {
                    pre[v] = ++timer; eidx[v] = g->offsets[v];
                    s_stk[s_top++] = v; p_stk[p_top++] = v; call[ctop++] = v;
                } else if (comp[v] == UINT32_MAX) {
                    while (p_top > 0u && pre[p_stk[p_top - 1u]] > pre[v]) { --p_top; }
                }
            } else {
                --ctop;
                if (p_top > 0u && p_stk[p_top - 1u] == u) {
                    --p_top;
                    uint32_t w;
                    do { w = s_stk[--s_top]; comp[w] = comps; } while (w != u);
                    ++comps;
                }
            }
        }
    }
    return comps;
}

uint32_t scc_bitset_closure(const uint64_t *rows, uint32_t n, uint32_t *comp) {
    uint64_t reach[64];
    if (n > 64u) { return 0u; }
    for (uint32_t i = 0u; i < n; ++i) {
        reach[i] = rows[i] | (UINT64_C(1) << i);
        comp[i] = UINT32_MAX;
    }
    for (uint32_t k = 0u; k < n; ++k) {
        for (uint32_t i = 0u; i < n; ++i) {
            if (((reach[i] >> k) & 1u) != 0u) { reach[i] |= reach[k]; }
        }
    }
    uint32_t comps = 0u;
    for (uint32_t i = 0u; i < n; ++i) {
        if (comp[i] != UINT32_MAX) { continue; }
        for (uint32_t j = i; j < n; ++j) {
            if (((reach[i] >> j) & 1u) != 0u && ((reach[j] >> i) & 1u) != 0u) {
                comp[j] = comps;
            }
        }
        ++comps;
    }
    return comps;
}

uint32_t scc_forward_backward_bitset(const uint64_t *rows, uint32_t n, uint32_t *comp) {
    uint64_t rev[64] = {0};
    uint64_t rem = (n >= 64u) ? ~UINT64_C(0) : ((UINT64_C(1) << n) - 1u);
    uint32_t comps = 0u;
    if (n > 64u) { return 0u; }
    for (uint32_t u = 0u; u < n; ++u) {
        for (uint32_t v = 0u; v < n; ++v) {
            if (((rows[u] >> v) & 1u) != 0u) { rev[v] |= UINT64_C(1) << u; }
        }
    }
    while (rem != 0u) {
        uint32_t p = 0u;
        while (((rem >> p) & 1u) == 0u) { ++p; }
        uint64_t fwd = UINT64_C(1) << p, bwd = fwd, frontier = fwd;
        while (frontier != 0u) {
            uint64_t nxt = 0u;
            for (uint32_t u = 0u; u < n; ++u) {
                if (((frontier >> u) & 1u) != 0u) { nxt |= rows[u] & rem; }
            }
            frontier = nxt & ~fwd; fwd |= frontier;
        }
        frontier = UINT64_C(1) << p;
        while (frontier != 0u) {
            uint64_t nxt = 0u;
            for (uint32_t u = 0u; u < n; ++u) {
                if (((frontier >> u) & 1u) != 0u) { nxt |= rev[u] & rem; }
            }
            frontier = nxt & ~bwd; bwd |= frontier;
        }
        uint64_t scc = fwd & bwd;
        for (uint32_t u = 0u; u < n; ++u) {
            if (((scc >> u) & 1u) != 0u) { comp[u] = comps; }
        }
        rem &= ~scc; ++comps;
    }
    return comps;
}

uint32_t scc_condensation_edges_adj(const uint8_t *adj, uint32_t n, const uint32_t *comp, uint32_t comps) {
    uint64_t seen[64] = {0};
    uint32_t edges = 0u;
    if (comps > 64u) { return 0u; }
    for (uint32_t u = 0u; u < n; ++u) {
        uint32_t cu = comp[u];
        for (uint32_t v = 0u; v < n; ++v) {
            uint32_t cv = comp[v];
            if (adj[(size_t)u * n + v] != 0u && cu != cv && ((seen[cu] >> cv) & 1u) == 0u) {
                seen[cu] |= UINT64_C(1) << cv;
                ++edges;
            }
        }
    }
    return edges;
}

uint32_t scc_largest_size_csr(const SccCsr *g) {
    uint32_t comp[64] = {0};
    uint32_t freq[64] = {0};
    uint32_t comps = scc_tarjan_iter_csr(g, comp);
    uint32_t best = 0u;
    for (uint32_t i = 0u; i < g->n; ++i) {
        if (comp[i] < comps && ++freq[comp[i]] > best) { best = freq[comp[i]]; }
    }
    return best;
}

uint32_t scc_sink_components_adj(const uint8_t *adj, uint32_t n, const uint32_t *comp, uint32_t comps) {
    uint64_t has_out = 0u;
    uint32_t sinks = 0u;
    if (comps > 64u) { return 0u; }
    for (uint32_t u = 0u; u < n; ++u) {
        for (uint32_t v = 0u; v < n; ++v) {
            if (adj[(size_t)u * n + v] != 0u && comp[u] != comp[v]) {
                has_out |= UINT64_C(1) << comp[u];
            }
        }
    }
    for (uint32_t c = 0u; c < comps; ++c) {
        if (((has_out >> c) & 1u) == 0u) { ++sinks; }
    }
    return sinks;
}

uint32_t scc_source_components_adj(const uint8_t *adj, uint32_t n, const uint32_t *comp, uint32_t comps) {
    uint64_t has_in = 0u;
    uint32_t sources = 0u;
    if (comps > 64u) { return 0u; }
    for (uint32_t u = 0u; u < n; ++u) {
        for (uint32_t v = 0u; v < n; ++v) {
            if (adj[(size_t)u * n + v] != 0u && comp[u] != comp[v]) {
                has_in |= UINT64_C(1) << comp[v];
            }
        }
    }
    for (uint32_t c = 0u; c < comps; ++c) {
        if (((has_in >> c) & 1u) == 0u) { ++sources; }
    }
    return sources;
}

int main(int argc, char **argv) {
    const uint32_t n = 16u;
    uint32_t seed = (argc > 0 && argv[0] != NULL) ? (uint32_t)(unsigned char)argv[0][0] : 0u;
    seed ^= (uint32_t)argc * 23u;
    uint8_t adj[16 * 16] = {0};
    uint64_t rows[16] = {0};
    uint32_t offsets[17] = {0};
    uint32_t targets[16 * 16];
    uint32_t ecnt = 0u;
    for (uint32_t u = 0u; u < n; ++u) {
        offsets[u] = ecnt;
        for (uint32_t v = 0u; v < n; ++v) {
            if (u != v && ((u * 7u + v * 11u + seed) % 6u == 0u || (v == (u + 1u) % n && (u % 4u) != 3u))) {
                adj[(size_t)u * n + v] = 1u;
                rows[u] |= UINT64_C(1) << v;
                targets[ecnt++] = v;
            }
        }
    }
    offsets[n] = ecnt;
    SccCsr csr = {n, offsets, targets};

    uint32_t comp[16] = {0};
    uint32_t acc = 0u;
    uint32_t c0 = scc_kosaraju_adj(adj, n, comp);
    acc += c0 * 3u;
    acc += scc_condensation_edges_adj(adj, n, comp, c0) * 5u;
    acc += scc_sink_components_adj(adj, n, comp, c0) * 7u;
    acc += scc_source_components_adj(adj, n, comp, c0) * 11u;
    acc += scc_kosaraju_csr(&csr, comp) * 13u;
    acc += scc_tarjan_iter_adj(adj, n, comp) * 17u;
    acc += scc_tarjan_iter_csr(&csr, comp) * 19u;
    acc += scc_gabow_iter_adj(adj, n, comp) * 23u;
    acc += scc_gabow_iter_csr(&csr, comp) * 29u;
    acc += scc_bitset_closure(rows, n, comp) * 31u;
    acc += scc_forward_backward_bitset(rows, n, comp) * 37u;
    acc += scc_largest_size_csr(&csr) * 41u;
    acc += (uint32_t)(argv[0][0] == 0);
    return (int)(acc & 0x7fu);
}
