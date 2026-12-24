#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    size_t n;
    uint32_t offsets[33];
    uint32_t adj[1024];
} ColorCsr;

typedef struct {
    size_t n;
    uint32_t colors[32];
} ColorResult;

/* Contrasts greedy ordering rules, saturation, RLF, 2-coloring, and m-coloring backtracking. */

static uint32_t color_first_free_mask(uint32_t mask) {
    uint32_t c = 0u;
    while (c < 32u && ((mask >> c) & 1u) != 0u) {
        c++;
    }
    return c;
}

static uint32_t color_max_used(const uint32_t *colors, size_t n) {
    uint32_t best = 0u;
    for (size_t i = 0u; i < n; i++) {
        if (colors[i] != UINT32_MAX && colors[i] + 1u > best) {
            best = colors[i] + 1u;
        }
    }
    return best;
}

static uint32_t color_greedy_natural(const uint8_t *adj, size_t n, uint32_t *out_colors) {
    for (size_t i = 0u; i < n; i++) {
        out_colors[i] = UINT32_MAX;
    }
    for (size_t u = 0u; u < n; u++) {
        bool used[32] = {false};
        for (size_t v = 0u; v < n; v++) {
            if (adj[u * n + v] != 0u && out_colors[v] < 32u) {
                used[out_colors[v]] = true;
            }
        }
        uint32_t c = 0u;
        while (c < 32u && used[c]) {
            c++;
        }
        out_colors[u] = c;
    }
    return color_max_used(out_colors, n);
}

static uint32_t color_greedy_bitset(const uint8_t *adj, size_t n, uint32_t *out_colors) {
    for (size_t i = 0u; i < n; i++) {
        out_colors[i] = UINT32_MAX;
    }
    for (size_t u = 0u; u < n; u++) {
        uint32_t forbid = 0u;
        for (size_t v = 0u; v < n; v++) {
            if (adj[u * n + v] != 0u && out_colors[v] < 32u) {
                forbid |= (1u << out_colors[v]);
            }
        }
        out_colors[u] = color_first_free_mask(forbid);
    }
    return color_max_used(out_colors, n);
}

static uint32_t color_greedy_csr(const ColorCsr *g, uint32_t *out_colors) {
    for (size_t i = 0u; i < g->n; i++) {
        out_colors[i] = UINT32_MAX;
    }
    for (size_t u = 0u; u < g->n; u++) {
        uint32_t forbid = 0u;
        for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; e++) {
            uint32_t v = g->adj[e];
            if (out_colors[v] < 32u) {
                forbid |= (1u << out_colors[v]);
            }
        }
        out_colors[u] = color_first_free_mask(forbid);
    }
    return color_max_used(out_colors, g->n);
}

static uint32_t color_welsh_powell(const uint8_t *adj, size_t n, uint32_t *out_colors) {
    size_t order[32];
    uint32_t deg[32] = {0};
    for (size_t u = 0u; u < n; u++) {
        order[u] = u;
        out_colors[u] = UINT32_MAX;
        for (size_t v = 0u; v < n; v++) {
            deg[u] += (uint32_t)(adj[u * n + v] != 0u);
        }
    }
    for (size_t i = 1u; i < n; i++) {
        size_t key = order[i];
        size_t j = i;
        while (j > 0u && deg[order[j - 1u]] < deg[key]) {
            order[j] = order[j - 1u];
            j--;
        }
        order[j] = key;
    }
    for (size_t i = 0u; i < n; i++) {
        size_t u = order[i];
        uint32_t forbid = 0u;
        for (size_t v = 0u; v < n; v++) {
            if (adj[u * n + v] != 0u && out_colors[v] < 32u) {
                forbid |= (1u << out_colors[v]);
            }
        }
        out_colors[u] = color_first_free_mask(forbid);
    }
    return color_max_used(out_colors, n);
}

static uint32_t color_smallest_last(const uint8_t *adj, size_t n, uint32_t *out_colors) {
    bool removed[32] = {false};
    uint32_t deg[32] = {0};
    size_t order[32];
    for (size_t u = 0u; u < n; u++) {
        out_colors[u] = UINT32_MAX;
        for (size_t v = 0u; v < n; v++) {
            deg[u] += (uint32_t)(adj[u * n + v] != 0u);
        }
    }
    for (size_t step = 0u; step < n; step++) {
        size_t pick = n;
        for (size_t u = 0u; u < n; u++) {
            if (!removed[u] && (pick == n || deg[u] < deg[pick])) {
                pick = u;
            }
        }
        removed[pick] = true;
        order[n - 1u - step] = pick;
        for (size_t v = 0u; v < n; v++) {
            if (!removed[v] && adj[pick * n + v] != 0u) {
                deg[v]--;
            }
        }
    }
    for (size_t i = 0u; i < n; i++) {
        size_t u = order[i];
        uint32_t forbid = 0u;
        for (size_t v = 0u; v < n; v++) {
            if (adj[u * n + v] != 0u && out_colors[v] < 32u) {
                forbid |= (1u << out_colors[v]);
            }
        }
        out_colors[u] = color_first_free_mask(forbid);
    }
    return color_max_used(out_colors, n);
}

static uint32_t color_dsatur(const uint8_t *adj, size_t n, uint32_t *out_colors) {
    uint32_t sat_mask[32] = {0};
    uint32_t sat_deg[32] = {0};
    uint32_t deg[32] = {0};
    for (size_t u = 0u; u < n; u++) {
        out_colors[u] = UINT32_MAX;
        for (size_t v = 0u; v < n; v++) {
            deg[u] += (uint32_t)(adj[u * n + v] != 0u);
        }
    }
    for (size_t step = 0u; step < n; step++) {
        size_t best = n;
        for (size_t u = 0u; u < n; u++) {
            if (out_colors[u] != UINT32_MAX) {
                continue;
            }
            if (best == n || sat_deg[u] > sat_deg[best] ||
                (sat_deg[u] == sat_deg[best] && deg[u] > deg[best])) {
                best = u;
            }
        }
        uint32_t c = color_first_free_mask(sat_mask[best]);
        out_colors[best] = c;
        for (size_t v = 0u; v < n; v++) {
            if (adj[best * n + v] != 0u && out_colors[v] == UINT32_MAX &&
                ((sat_mask[v] >> c) & 1u) == 0u) {
                sat_mask[v] |= (1u << c);
                sat_deg[v]++;
            }
        }
    }
    return color_max_used(out_colors, n);
}

static uint32_t color_rlf_class(const uint8_t *adj, size_t n, uint32_t *out_colors) {
    uint32_t colored = 0u;
    uint32_t cur_color = 0u;
    for (size_t i = 0u; i < n; i++) {
        out_colors[i] = UINT32_MAX;
    }
    while (colored < n) {
        bool avail[32];
        for (size_t i = 0u; i < n; i++) {
            avail[i] = (out_colors[i] == UINT32_MAX);
        }
        for (;;) {
            size_t pick = n;
            uint32_t best_deg = 0u;
            for (size_t u = 0u; u < n; u++) {
                if (!avail[u]) {
                    continue;
                }
                uint32_t d = 0u;
                for (size_t v = 0u; v < n; v++) {
                    d += (uint32_t)(avail[v] && adj[u * n + v] != 0u);
                }
                if (pick == n || d > best_deg) {
                    pick = u;
                    best_deg = d;
                }
            }
            if (pick == n) {
                break;
            }
            out_colors[pick] = cur_color;
            colored++;
            avail[pick] = false;
            for (size_t v = 0u; v < n; v++) {
                if (adj[pick * n + v] != 0u) {
                    avail[v] = false;
                }
            }
        }
        cur_color++;
    }
    return cur_color;
}

static uint32_t color_bipartite_bfs(const uint8_t *adj, size_t n, uint32_t *out_colors) {
    uint32_t queue[32];
    for (size_t i = 0u; i < n; i++) {
        out_colors[i] = UINT32_MAX;
    }
    for (size_t start = 0u; start < n; start++) {
        if (out_colors[start] != UINT32_MAX) {
            continue;
        }
        size_t head = 0u;
        size_t tail = 0u;
        out_colors[start] = 0u;
        queue[tail++] = (uint32_t)start;
        while (head < tail) {
            size_t u = queue[head++];
            for (size_t v = 0u; v < n; v++) {
                if (adj[u * n + v] == 0u) {
                    continue;
                }
                if (out_colors[v] == UINT32_MAX) {
                    out_colors[v] = out_colors[u] ^ 1u;
                    queue[tail++] = (uint32_t)v;
                } else if (out_colors[v] == out_colors[u]) {
                    return 0u;
                }
            }
        }
    }
    return 1u;
}

static uint32_t color_bipartite_dfs(const uint8_t *adj, size_t n, uint32_t *out_colors) {
    uint32_t stack[32];
    for (size_t i = 0u; i < n; i++) {
        out_colors[i] = UINT32_MAX;
    }
    for (size_t start = 0u; start < n; start++) {
        if (out_colors[start] != UINT32_MAX) {
            continue;
        }
        size_t top = 0u;
        out_colors[start] = 0u;
        stack[top++] = (uint32_t)start;
        while (top > 0u) {
            size_t u = stack[--top];
            for (size_t v = 0u; v < n; v++) {
                if (adj[u * n + v] == 0u) {
                    continue;
                }
                if (out_colors[v] == UINT32_MAX) {
                    out_colors[v] = out_colors[u] ^ 1u;
                    stack[top++] = (uint32_t)v;
                } else if (out_colors[v] == out_colors[u]) {
                    return 0u;
                }
            }
        }
    }
    return 1u;
}

static bool color_can_assign(const uint8_t *adj, size_t n, const uint32_t *colors, size_t u, uint32_t c) {
    for (size_t v = 0u; v < n; v++) {
        if (adj[u * n + v] != 0u && colors[v] == c) {
            return false;
        }
    }
    return true;
}

static bool color_m_backtrack_rec(const uint8_t *adj, size_t n, uint32_t m, size_t u, uint32_t *colors) {
    if (u == n) {
        return true;
    }
    for (uint32_t c = 0u; c < m; c++) {
        if (color_can_assign(adj, n, colors, u, c)) {
            colors[u] = c;
            if (color_m_backtrack_rec(adj, n, m, u + 1u, colors)) {
                return true;
            }
            colors[u] = UINT32_MAX;
        }
    }
    return false;
}

static bool color_m_backtrack_iter(const uint8_t *adj, size_t n, uint32_t m, uint32_t *colors) {
    for (size_t i = 0u; i < n; i++) {
        colors[i] = UINT32_MAX;
    }
    size_t u = 0u;
    for (;;) {
        uint32_t start = (colors[u] == UINT32_MAX) ? 0u : (colors[u] + 1u);
        bool placed = false;
        for (uint32_t c = start; c < m; c++) {
            if (color_can_assign(adj, n, colors, u, c)) {
                colors[u] = c;
                placed = true;
                break;
            }
        }
        if (placed) {
            u++;
            if (u == n) {
                return true;
            }
        } else {
            colors[u] = UINT32_MAX;
            if (u == 0u) {
                return false;
            }
            u--;
        }
    }
}

static uint32_t color_validate_count(const uint8_t *adj, size_t n, const uint32_t *colors) {
    for (size_t u = 0u; u < n; u++) {
        if (colors[u] == UINT32_MAX) {
            return 0u;
        }
        for (size_t v = u + 1u; v < n; v++) {
            if (adj[u * n + v] != 0u && colors[u] == colors[v]) {
                return 0u;
            }
        }
    }
    return color_max_used(colors, n);
}

int main(int argc, char **argv) {
    const size_t n = 12u;
    uint32_t seed = (uint32_t)argc;
    if (argc > 0 && argv != NULL && argv[0] != NULL) {
        seed ^= (uint32_t)(unsigned char)argv[0][0];
    }

    uint8_t adj[144] = {0};
    for (size_t u = 0u; u < n; u++) {
        for (size_t v = u + 1u; v < n; v++) {
            uint32_t h = (uint32_t)(u * 13u + v * 7u + seed);
            if ((h % 3u) == 0u || (v == u + 1u)) {
                adj[u * n + v] = 1u;
                adj[v * n + u] = 1u;
            }
        }
    }

    ColorCsr csr = {0};
    csr.n = n;
    uint32_t pos = 0u;
    for (size_t u = 0u; u < n; u++) {
        csr.offsets[u] = pos;
        for (size_t v = 0u; v < n; v++) {
            if (adj[u * n + v] != 0u) {
                csr.adj[pos++] = (uint32_t)v;
            }
        }
    }
    csr.offsets[n] = pos;

    ColorResult res = {0};
    res.n = n;
    uint32_t acc = 0u;
    acc = acc * 31u + color_greedy_natural(adj, n, res.colors);
    acc = acc * 31u + color_validate_count(adj, n, res.colors);
    acc = acc * 31u + color_greedy_bitset(adj, n, res.colors);
    acc = acc * 31u + color_greedy_csr(&csr, res.colors);
    acc = acc * 31u + color_welsh_powell(adj, n, res.colors);
    acc = acc * 31u + color_smallest_last(adj, n, res.colors);
    acc = acc * 31u + color_dsatur(adj, n, res.colors);
    acc = acc * 31u + color_rlf_class(adj, n, res.colors);
    acc = acc * 31u + color_bipartite_bfs(adj, n, res.colors);
    acc = acc * 31u + color_bipartite_dfs(adj, n, res.colors);

    for (size_t i = 0u; i < n; i++) {
        res.colors[i] = UINT32_MAX;
    }
    acc = acc * 31u + (uint32_t)color_m_backtrack_rec(adj, n, 4u, 0u, res.colors);
    acc = acc * 31u + (uint32_t)color_m_backtrack_iter(adj, n, 4u, res.colors);
    acc ^= (argc > 0 && argv != NULL && argv[0] != NULL && argv[0][0] == 0) ? 1u : 0u;
    return (int)(acc & 0x7fu);
}
