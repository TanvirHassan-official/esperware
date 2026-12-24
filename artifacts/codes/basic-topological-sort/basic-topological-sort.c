#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t n;
    const uint32_t *offsets;
    const uint32_t *targets;
} TopoCsr;

/* Variants contrast Kahn (queue/stack/heaps/bitset/layers), iterative DFS, depths, verify, and reverse order. */

uint32_t topo_kahn_queue_adj(const uint8_t *adj, uint32_t n, uint32_t *out) {
    uint32_t indeg[64] = {0};
    uint32_t queue[64];
    uint32_t head = 0u, tail = 0u, count = 0u;
    if (n > 64u) { return 0u; }
    for (uint32_t r = 0u; r < n; ++r) {
        for (uint32_t c = 0u; c < n; ++c) {
            if (adj[(size_t)r * n + c] != 0u) { ++indeg[c]; }
        }
    }
    for (uint32_t i = 0u; i < n; ++i) {
        if (indeg[i] == 0u) { queue[tail++] = i; }
    }
    while (head < tail) {
        uint32_t u = queue[head++];
        out[count++] = u;
        for (uint32_t v = 0u; v < n; ++v) {
            if (adj[(size_t)u * n + v] != 0u && --indeg[v] == 0u) {
                queue[tail++] = v;
            }
        }
    }
    return count;
}

uint32_t topo_kahn_stack_adj(const uint8_t *adj, uint32_t n, uint32_t *out) {
    uint32_t indeg[64] = {0};
    uint32_t stack[64];
    uint32_t top = 0u, count = 0u;
    if (n > 64u) { return 0u; }
    for (uint32_t r = 0u; r < n; ++r) {
        for (uint32_t c = 0u; c < n; ++c) {
            if (adj[(size_t)r * n + c] != 0u) { ++indeg[c]; }
        }
    }
    for (uint32_t i = 0u; i < n; ++i) {
        if (indeg[i] == 0u) { stack[top++] = i; }
    }
    while (top > 0u) {
        uint32_t u = stack[--top];
        out[count++] = u;
        for (uint32_t v = 0u; v < n; ++v) {
            if (adj[(size_t)u * n + v] != 0u && --indeg[v] == 0u) {
                stack[top++] = v;
            }
        }
    }
    return count;
}

uint32_t topo_kahn_minheap_adj(const uint8_t *adj, uint32_t n, uint32_t *out) {
    uint32_t indeg[64] = {0};
    uint32_t heap[64];
    uint32_t hsz = 0u, count = 0u;
    if (n > 64u) { return 0u; }
    for (uint32_t r = 0u; r < n; ++r) {
        for (uint32_t c = 0u; c < n; ++c) {
            if (adj[(size_t)r * n + c] != 0u) { ++indeg[c]; }
        }
    }
    for (uint32_t i = 0u; i < n; ++i) {
        if (indeg[i] == 0u) {
            uint32_t cur = hsz++;
            heap[cur] = i;
            while (cur > 0u && heap[cur] < heap[(cur - 1u) / 2u]) {
                uint32_t tmp = heap[cur];
                heap[cur] = heap[(cur - 1u) / 2u];
                heap[(cur - 1u) / 2u] = tmp;
                cur = (cur - 1u) / 2u;
            }
        }
    }
    while (hsz > 0u) {
        uint32_t u = heap[0];
        heap[0] = heap[--hsz];
        uint32_t cur = 0u;
        while (2u * cur + 1u < hsz) {
            uint32_t ch = 2u * cur + 1u;
            if (ch + 1u < hsz && heap[ch + 1u] < heap[ch]) { ++ch; }
            if (heap[cur] <= heap[ch]) { break; }
            uint32_t tmp = heap[cur];
            heap[cur] = heap[ch];
            heap[ch] = tmp;
            cur = ch;
        }
        out[count++] = u;
        for (uint32_t v = 0u; v < n; ++v) {
            if (adj[(size_t)u * n + v] != 0u && --indeg[v] == 0u) {
                uint32_t k = hsz++;
                heap[k] = v;
                while (k > 0u && heap[k] < heap[(k - 1u) / 2u]) {
                    uint32_t tmp = heap[k];
                    heap[k] = heap[(k - 1u) / 2u];
                    heap[(k - 1u) / 2u] = tmp;
                    k = (k - 1u) / 2u;
                }
            }
        }
    }
    return count;
}

uint32_t topo_kahn_maxheap_adj(const uint8_t *adj, uint32_t n, uint32_t *out) {
    uint32_t indeg[64] = {0};
    uint32_t heap[64];
    uint32_t hsz = 0u, count = 0u;
    if (n > 64u) { return 0u; }
    for (uint32_t r = 0u; r < n; ++r) {
        for (uint32_t c = 0u; c < n; ++c) {
            if (adj[(size_t)r * n + c] != 0u) { ++indeg[c]; }
        }
    }
    for (uint32_t i = 0u; i < n; ++i) {
        if (indeg[i] == 0u) {
            uint32_t cur = hsz++;
            heap[cur] = i;
            while (cur > 0u && heap[cur] > heap[(cur - 1u) / 2u]) {
                uint32_t tmp = heap[cur];
                heap[cur] = heap[(cur - 1u) / 2u];
                heap[(cur - 1u) / 2u] = tmp;
                cur = (cur - 1u) / 2u;
            }
        }
    }
    while (hsz > 0u) {
        uint32_t u = heap[0];
        heap[0] = heap[--hsz];
        uint32_t cur = 0u;
        while (2u * cur + 1u < hsz) {
            uint32_t ch = 2u * cur + 1u;
            if (ch + 1u < hsz && heap[ch + 1u] > heap[ch]) { ++ch; }
            if (heap[cur] >= heap[ch]) { break; }
            uint32_t tmp = heap[cur];
            heap[cur] = heap[ch];
            heap[ch] = tmp;
            cur = ch;
        }
        out[count++] = u;
        for (uint32_t v = 0u; v < n; ++v) {
            if (adj[(size_t)u * n + v] != 0u && --indeg[v] == 0u) {
                uint32_t k = hsz++;
                heap[k] = v;
                while (k > 0u && heap[k] > heap[(k - 1u) / 2u]) {
                    uint32_t tmp = heap[k];
                    heap[k] = heap[(k - 1u) / 2u];
                    heap[(k - 1u) / 2u] = tmp;
                    k = (k - 1u) / 2u;
                }
            }
        }
    }
    return count;
}

uint32_t topo_kahn_queue_csr(const TopoCsr *g, uint32_t *out) {
    uint32_t indeg[64] = {0};
    uint32_t queue[64];
    uint32_t head = 0u, tail = 0u, count = 0u;
    if (g->n > 64u) { return 0u; }
    for (uint32_t u = 0u; u < g->n; ++u) {
        for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
            ++indeg[g->targets[e]];
        }
    }
    for (uint32_t i = 0u; i < g->n; ++i) {
        if (indeg[i] == 0u) { queue[tail++] = i; }
    }
    while (head < tail) {
        uint32_t u = queue[head++];
        out[count++] = u;
        for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
            uint32_t v = g->targets[e];
            if (--indeg[v] == 0u) { queue[tail++] = v; }
        }
    }
    return count;
}

uint32_t topo_kahn_bitset_adj(const uint64_t *rows, uint32_t n, uint32_t *out) {
    uint64_t remaining = (n >= 64u) ? ~UINT64_C(0) : ((UINT64_C(1) << n) - 1u);
    uint32_t count = 0u;
    if (n > 64u) { return 0u; }
    while (remaining != 0u) {
        uint64_t has_in = 0u;
        uint64_t scan = remaining;
        for (uint32_t u = 0u; u < n; ++u) {
            if (((scan >> u) & 1u) != 0u) { has_in |= rows[u]; }
        }
        uint64_t ready = remaining & ~has_in;
        if (ready == 0u) { return count; }
        for (uint32_t u = 0u; u < n; ++u) {
            if (((ready >> u) & 1u) != 0u) {
                out[count++] = u;
                remaining &= ~(UINT64_C(1) << u);
            }
        }
    }
    return count;
}

uint32_t topo_dfs_postorder_iter_adj(const uint8_t *adj, uint32_t n, uint32_t *out) {
    uint8_t color[64] = {0};
    uint32_t stack[64];
    uint32_t next_v[64] = {0};
    uint32_t rev_pos = n;
    if (n > 64u) { return 0u; }
    for (uint32_t s = 0u; s < n; ++s) {
        if (color[s] != 0u) { continue; }
        uint32_t top = 0u;
        color[s] = 1u;
        next_v[s] = 0u;
        stack[top++] = s;
        while (top > 0u) {
            uint32_t u = stack[top - 1u];
            uint32_t v = next_v[u];
            while (v < n && adj[(size_t)u * n + v] == 0u) { ++v; }
            if (v == n) {
                color[u] = 2u;
                out[--rev_pos] = u;
                --top;
            } else {
                next_v[u] = v + 1u;
                if (color[v] == 1u) { return 0u; }
                if (color[v] == 0u) {
                    color[v] = 1u;
                    next_v[v] = 0u;
                    stack[top++] = v;
                }
            }
        }
    }
    return n;
}

uint32_t topo_dfs_postorder_iter_csr(const TopoCsr *g, uint32_t *out) {
    uint8_t color[64] = {0};
    uint32_t stack[64];
    uint32_t edge_idx[64];
    uint32_t rev_pos = g->n;
    if (g->n > 64u) { return 0u; }
    for (uint32_t s = 0u; s < g->n; ++s) {
        if (color[s] != 0u) { continue; }
        uint32_t top = 0u;
        color[s] = 1u;
        edge_idx[s] = g->offsets[s];
        stack[top++] = s;
        while (top > 0u) {
            uint32_t u = stack[top - 1u];
            if (edge_idx[u] == g->offsets[u + 1u]) {
                color[u] = 2u;
                out[--rev_pos] = u;
                --top;
            } else {
                uint32_t v = g->targets[edge_idx[u]++];
                if (color[v] == 1u) { return 0u; }
                if (color[v] == 0u) {
                    color[v] = 1u;
                    edge_idx[v] = g->offsets[v];
                    stack[top++] = v;
                }
            }
        }
    }
    return g->n;
}

uint32_t topo_dfs_postorder_bitset(const uint64_t *rows, uint32_t n, uint32_t *out) {
    uint64_t visiting = 0u, visited = 0u;
    uint32_t stack[64];
    uint64_t rem_edges[64];
    uint32_t rev_pos = n;
    if (n > 64u) { return 0u; }
    for (uint32_t s = 0u; s < n; ++s) {
        if (((visited >> s) & 1u) != 0u) { continue; }
        uint32_t top = 0u;
        visiting |= UINT64_C(1) << s;
        rem_edges[s] = rows[s];
        stack[top++] = s;
        while (top > 0u) {
            uint32_t u = stack[top - 1u];
            uint64_t mask = rem_edges[u];
            if (mask == 0u) {
                visiting &= ~(UINT64_C(1) << u);
                visited |= UINT64_C(1) << u;
                out[--rev_pos] = u;
                --top;
            } else {
                uint32_t v = 0u;
                while (((mask >> v) & 1u) == 0u) { ++v; }
                rem_edges[u] &= ~(UINT64_C(1) << v);
                if (((visiting >> v) & 1u) != 0u) { return 0u; }
                if (((visited >> v) & 1u) == 0u) {
                    visiting |= UINT64_C(1) << v;
                    rem_edges[v] = rows[v];
                    stack[top++] = v;
                }
            }
        }
    }
    return n;
}

uint32_t topo_kahn_level_depths(const TopoCsr *g, uint32_t *depth) {
    uint32_t indeg[64] = {0};
    uint32_t queue[64];
    uint32_t head = 0u, tail = 0u, count = 0u, max_d = 0u;
    if (g->n > 64u) { return 0u; }
    for (uint32_t u = 0u; u < g->n; ++u) {
        depth[u] = 0u;
        for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
            ++indeg[g->targets[e]];
        }
    }
    for (uint32_t i = 0u; i < g->n; ++i) {
        if (indeg[i] == 0u) { queue[tail++] = i; }
    }
    while (head < tail) {
        uint32_t u = queue[head++];
        ++count;
        if (depth[u] > max_d) { max_d = depth[u]; }
        for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
            uint32_t v = g->targets[e];
            if (depth[u] + 1u > depth[v]) { depth[v] = depth[u] + 1u; }
            if (--indeg[v] == 0u) { queue[tail++] = v; }
        }
    }
    return (count == g->n) ? (max_d + 1u) : 0u;
}

uint32_t topo_verify_order_adj(const uint8_t *adj, uint32_t n, const uint32_t *order) {
    uint32_t pos[64];
    uint64_t seen = 0u;
    if (n > 64u) { return 0u; }
    for (uint32_t i = 0u; i < n; ++i) {
        uint32_t u = order[i];
        if (u >= n || ((seen >> u) & 1u) != 0u) { return 0u; }
        seen |= UINT64_C(1) << u;
        pos[u] = i;
    }
    for (uint32_t u = 0u; u < n; ++u) {
        for (uint32_t v = 0u; v < n; ++v) {
            if (adj[(size_t)u * n + v] != 0u && pos[u] >= pos[v]) {
                return 0u;
            }
        }
    }
    return 1u;
}

uint32_t topo_count_layers_csr(const TopoCsr *g) {
    uint32_t indeg[64] = {0};
    uint32_t cur[64], nxt[64];
    uint32_t cur_n = 0u, layers = 0u, done = 0u;
    if (g->n > 64u) { return 0u; }
    for (uint32_t u = 0u; u < g->n; ++u) {
        for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
            ++indeg[g->targets[e]];
        }
    }
    for (uint32_t i = 0u; i < g->n; ++i) {
        if (indeg[i] == 0u) { cur[cur_n++] = i; }
    }
    while (cur_n > 0u) {
        uint32_t nxt_n = 0u;
        ++layers;
        for (uint32_t i = 0u; i < cur_n; ++i) {
            uint32_t u = cur[i];
            ++done;
            for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
                uint32_t v = g->targets[e];
                if (--indeg[v] == 0u) { nxt[nxt_n++] = v; }
            }
        }
        for (uint32_t i = 0u; i < nxt_n; ++i) { cur[i] = nxt[i]; }
        cur_n = nxt_n;
    }
    return (done == g->n) ? layers : 0u;
}

uint32_t topo_reverse_order_csr(const TopoCsr *g, uint32_t *out) {
    uint32_t indeg[64] = {0};
    uint32_t queue[64];
    uint32_t head = 0u, tail = 0u, count = 0u;
    if (g->n > 64u) { return 0u; }
    for (uint32_t u = 0u; u < g->n; ++u) {
        for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
            ++indeg[g->targets[e]];
        }
    }
    for (uint32_t i = 0u; i < g->n; ++i) {
        if (indeg[i] == 0u) { queue[tail++] = i; }
    }
    while (head < tail) {
        uint32_t u = queue[head++];
        out[g->n - 1u - count++] = u;
        for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
            uint32_t v = g->targets[e];
            if (--indeg[v] == 0u) { queue[tail++] = v; }
        }
    }
    return count;
}

int main(int argc, char **argv) {
    const uint32_t n = 16u;
    uint32_t seed = (argc > 0 && argv[0] != NULL) ? (uint32_t)(unsigned char)argv[0][0] : 0u;
    seed ^= (uint32_t)argc * 13u;
    uint8_t adj[16 * 16] = {0};
    uint64_t rows[16] = {0};
    uint32_t offsets[17] = {0};
    uint32_t targets[16 * 16];
    uint32_t ecnt = 0u;
    for (uint32_t u = 0u; u < n; ++u) {
        offsets[u] = ecnt;
        for (uint32_t v = u + 1u; v < n; ++v) {
            uint32_t h = (u * 31u + v * 17u + seed) % 7u;
            if (h == 0u || h == 3u) {
                adj[(size_t)u * n + v] = 1u;
                rows[u] |= UINT64_C(1) << v;
                targets[ecnt++] = v;
            }
        }
    }
    offsets[n] = ecnt;
    TopoCsr csr = {n, offsets, targets};

    uint32_t buf[16] = {0};
    uint32_t depth[16] = {0};
    uint32_t acc = 0u;

    acc += topo_kahn_queue_adj(adj, n, buf) * 3u + buf[0] + buf[n - 1u];
    acc += topo_verify_order_adj(adj, n, buf) * 5u;
    acc += topo_kahn_stack_adj(adj, n, buf) * 7u + buf[1];
    acc += topo_kahn_minheap_adj(adj, n, buf) * 11u + buf[2];
    acc += topo_kahn_maxheap_adj(adj, n, buf) * 13u + buf[3];
    acc += topo_kahn_queue_csr(&csr, buf) * 17u + buf[4];
    acc += topo_kahn_bitset_adj(rows, n, buf) * 19u + buf[5];
    acc += topo_dfs_postorder_iter_adj(adj, n, buf) * 23u + buf[6];
    acc += topo_dfs_postorder_iter_csr(&csr, buf) * 29u + buf[7];
    acc += topo_dfs_postorder_bitset(rows, n, buf) * 31u + buf[8];
    acc += topo_kahn_level_depths(&csr, depth) * 37u + depth[n - 1u];
    acc += topo_count_layers_csr(&csr) * 41u;
    acc += topo_reverse_order_csr(&csr, buf) * 43u + buf[0];
    acc += (uint32_t)(argv[0][0] == 0);
    return (int)(acc & 0x7fu);
}
