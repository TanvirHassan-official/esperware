#include <stddef.h>
#include <stdint.h>

typedef struct {
    size_t w;
    size_t h;
    const uint8_t *blocked;
} Grid;

typedef struct {
    uint32_t idx;
    uint32_t f;
} NodeItem;

/* Contrasts integer heuristics (Manhattan, zero, weighted, tie-break, Chebyshev, octile, L2^2, isqrt), scan, path, terrain, and bidir. */

static uint32_t astar_manhattan_4way(const Grid *g, uint32_t src, uint32_t dst) {
    static const int32_t dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
    uint32_t gsc[64]; NodeItem heap[256]; size_t hsz = 0, cells = g->w * g->h;
    uint32_t gx = dst % (uint32_t)g->w, gy = dst / (uint32_t)g->w;
    for (size_t i = 0; i < cells; ++i) { gsc[i] = UINT32_MAX; }
    gsc[src] = 0u; heap[hsz++] = (NodeItem){src, 0u};
    while (hsz > 0) {
        NodeItem top = heap[0]; heap[0] = heap[--hsz];
        for (size_t i = 0;;) {
            size_t l = 2 * i + 1, r = 2 * i + 2, s = i;
            if (l < hsz && heap[l].f < heap[s].f) { s = l; }
            if (r < hsz && heap[r].f < heap[s].f) { s = r; }
            if (s == i) { break; }
            NodeItem t = heap[i]; heap[i] = heap[s]; heap[s] = t; i = s;
        }
        if (top.idx == dst) { return gsc[dst]; }
        int32_t cx = (int32_t)(top.idx % (uint32_t)g->w), cy = (int32_t)(top.idx / (uint32_t)g->w);
        for (size_t d = 0; d < 4; ++d) {
            int32_t nx = cx + dx[d], ny = cy + dy[d];
            if (nx < 0 || ny < 0 || (size_t)nx >= g->w || (size_t)ny >= g->h) { continue; }
            uint32_t ni = (uint32_t)ny * (uint32_t)g->w + (uint32_t)nx;
            if (g->blocked[ni] || gsc[top.idx] + 1u >= gsc[ni] || hsz >= 256u) { continue; }
            gsc[ni] = gsc[top.idx] + 1u;
            uint32_t hx = ((uint32_t)nx > gx) ? ((uint32_t)nx - gx) : (gx - (uint32_t)nx);
            uint32_t hy = ((uint32_t)ny > gy) ? ((uint32_t)ny - gy) : (gy - (uint32_t)ny);
            size_t i = hsz++; heap[i] = (NodeItem){ni, gsc[ni] + hx + hy};
            while (i > 0 && heap[i].f < heap[(i - 1) / 2].f) {
                NodeItem t = heap[i]; heap[i] = heap[(i - 1) / 2]; heap[(i - 1) / 2] = t; i = (i - 1) / 2;
            }
        }
    }
    return UINT32_MAX;
}

static uint32_t astar_zero_dijkstra_4way(const Grid *g, uint32_t src, uint32_t dst) {
    static const int32_t dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
    uint32_t gsc[64]; NodeItem heap[256]; size_t hsz = 0, cells = g->w * g->h;
    for (size_t i = 0; i < cells; ++i) { gsc[i] = UINT32_MAX; }
    gsc[src] = 0u; heap[hsz++] = (NodeItem){src, 0u};
    while (hsz > 0) {
        NodeItem top = heap[0]; heap[0] = heap[--hsz];
        for (size_t i = 0;;) {
            size_t l = 2 * i + 1, r = 2 * i + 2, s = i;
            if (l < hsz && heap[l].f < heap[s].f) { s = l; }
            if (r < hsz && heap[r].f < heap[s].f) { s = r; }
            if (s == i) { break; }
            NodeItem t = heap[i]; heap[i] = heap[s]; heap[s] = t; i = s;
        }
        if (top.idx == dst) { return gsc[dst]; }
        int32_t cx = (int32_t)(top.idx % (uint32_t)g->w), cy = (int32_t)(top.idx / (uint32_t)g->w);
        for (size_t d = 0; d < 4; ++d) {
            int32_t nx = cx + dx[d], ny = cy + dy[d];
            if (nx < 0 || ny < 0 || (size_t)nx >= g->w || (size_t)ny >= g->h) { continue; }
            uint32_t ni = (uint32_t)ny * (uint32_t)g->w + (uint32_t)nx;
            if (g->blocked[ni] || gsc[top.idx] + 1u >= gsc[ni] || hsz >= 256u) { continue; }
            gsc[ni] = gsc[top.idx] + 1u;
            size_t i = hsz++; heap[i] = (NodeItem){ni, gsc[ni]};
            while (i > 0 && heap[i].f < heap[(i - 1) / 2].f) {
                NodeItem t = heap[i]; heap[i] = heap[(i - 1) / 2]; heap[(i - 1) / 2] = t; i = (i - 1) / 2;
            }
        }
    }
    return UINT32_MAX;
}

static uint32_t astar_weighted_4way(const Grid *g, uint32_t src, uint32_t dst, uint32_t weight) {
    static const int32_t dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
    uint32_t gsc[64]; NodeItem heap[256]; size_t hsz = 0, cells = g->w * g->h;
    uint32_t gx = dst % (uint32_t)g->w, gy = dst / (uint32_t)g->w;
    for (size_t i = 0; i < cells; ++i) { gsc[i] = UINT32_MAX; }
    gsc[src] = 0u; heap[hsz++] = (NodeItem){src, 0u};
    while (hsz > 0) {
        NodeItem top = heap[0]; heap[0] = heap[--hsz];
        for (size_t i = 0;;) {
            size_t l = 2 * i + 1, r = 2 * i + 2, s = i;
            if (l < hsz && heap[l].f < heap[s].f) { s = l; }
            if (r < hsz && heap[r].f < heap[s].f) { s = r; }
            if (s == i) { break; }
            NodeItem t = heap[i]; heap[i] = heap[s]; heap[s] = t; i = s;
        }
        if (top.idx == dst) { return gsc[dst]; }
        int32_t cx = (int32_t)(top.idx % (uint32_t)g->w), cy = (int32_t)(top.idx / (uint32_t)g->w);
        for (size_t d = 0; d < 4; ++d) {
            int32_t nx = cx + dx[d], ny = cy + dy[d];
            if (nx < 0 || ny < 0 || (size_t)nx >= g->w || (size_t)ny >= g->h) { continue; }
            uint32_t ni = (uint32_t)ny * (uint32_t)g->w + (uint32_t)nx;
            if (g->blocked[ni] || gsc[top.idx] + 1u >= gsc[ni] || hsz >= 256u) { continue; }
            gsc[ni] = gsc[top.idx] + 1u;
            uint32_t hx = ((uint32_t)nx > gx) ? ((uint32_t)nx - gx) : (gx - (uint32_t)nx);
            uint32_t hy = ((uint32_t)ny > gy) ? ((uint32_t)ny - gy) : (gy - (uint32_t)ny);
            size_t i = hsz++; heap[i] = (NodeItem){ni, gsc[ni] + weight * (hx + hy)};
            while (i > 0 && heap[i].f < heap[(i - 1) / 2].f) {
                NodeItem t = heap[i]; heap[i] = heap[(i - 1) / 2]; heap[(i - 1) / 2] = t; i = (i - 1) / 2;
            }
        }
    }
    return UINT32_MAX;
}

static uint32_t astar_tiebreak_h_4way(const Grid *g, uint32_t src, uint32_t dst) {
    static const int32_t dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
    uint32_t gsc[64]; NodeItem heap[256]; size_t hsz = 0, cells = g->w * g->h;
    uint32_t gx = dst % (uint32_t)g->w, gy = dst / (uint32_t)g->w;
    for (size_t i = 0; i < cells; ++i) { gsc[i] = UINT32_MAX; }
    gsc[src] = 0u; heap[hsz++] = (NodeItem){src, 0u};
    while (hsz > 0) {
        NodeItem top = heap[0]; heap[0] = heap[--hsz];
        for (size_t i = 0;;) {
            size_t l = 2 * i + 1, r = 2 * i + 2, s = i;
            if (l < hsz && heap[l].f < heap[s].f) { s = l; }
            if (r < hsz && heap[r].f < heap[s].f) { s = r; }
            if (s == i) { break; }
            NodeItem t = heap[i]; heap[i] = heap[s]; heap[s] = t; i = s;
        }
        if (top.idx == dst) { return gsc[dst]; }
        int32_t cx = (int32_t)(top.idx % (uint32_t)g->w), cy = (int32_t)(top.idx / (uint32_t)g->w);
        for (size_t d = 0; d < 4; ++d) {
            int32_t nx = cx + dx[d], ny = cy + dy[d];
            if (nx < 0 || ny < 0 || (size_t)nx >= g->w || (size_t)ny >= g->h) { continue; }
            uint32_t ni = (uint32_t)ny * (uint32_t)g->w + (uint32_t)nx;
            if (g->blocked[ni] || gsc[top.idx] + 1u >= gsc[ni] || hsz >= 256u) { continue; }
            gsc[ni] = gsc[top.idx] + 1u;
            uint32_t h = (((uint32_t)nx > gx) ? ((uint32_t)nx - gx) : (gx - (uint32_t)nx)) +
                         (((uint32_t)ny > gy) ? ((uint32_t)ny - gy) : (gy - (uint32_t)ny));
            size_t i = hsz++; heap[i] = (NodeItem){ni, ((gsc[ni] + h) << 8u) + h};
            while (i > 0 && heap[i].f < heap[(i - 1) / 2].f) {
                NodeItem t = heap[i]; heap[i] = heap[(i - 1) / 2]; heap[(i - 1) / 2] = t; i = (i - 1) / 2;
            }
        }
    }
    return UINT32_MAX;
}

static uint32_t astar_chebyshev_8way(const Grid *g, uint32_t src, uint32_t dst) {
    static const int32_t dx[8] = {1, -1, 0, 0, 1, 1, -1, -1}, dy[8] = {0, 0, 1, -1, 1, -1, 1, -1};
    uint32_t gsc[64]; NodeItem heap[256]; size_t hsz = 0, cells = g->w * g->h;
    uint32_t gx = dst % (uint32_t)g->w, gy = dst / (uint32_t)g->w;
    for (size_t i = 0; i < cells; ++i) { gsc[i] = UINT32_MAX; }
    gsc[src] = 0u; heap[hsz++] = (NodeItem){src, 0u};
    while (hsz > 0) {
        NodeItem top = heap[0]; heap[0] = heap[--hsz];
        for (size_t i = 0;;) {
            size_t l = 2 * i + 1, r = 2 * i + 2, s = i;
            if (l < hsz && heap[l].f < heap[s].f) { s = l; }
            if (r < hsz && heap[r].f < heap[s].f) { s = r; }
            if (s == i) { break; }
            NodeItem t = heap[i]; heap[i] = heap[s]; heap[s] = t; i = s;
        }
        if (top.idx == dst) { return gsc[dst]; }
        int32_t cx = (int32_t)(top.idx % (uint32_t)g->w), cy = (int32_t)(top.idx / (uint32_t)g->w);
        for (size_t d = 0; d < 8; ++d) {
            int32_t nx = cx + dx[d], ny = cy + dy[d];
            if (nx < 0 || ny < 0 || (size_t)nx >= g->w || (size_t)ny >= g->h) { continue; }
            uint32_t ni = (uint32_t)ny * (uint32_t)g->w + (uint32_t)nx;
            if (g->blocked[ni] || gsc[top.idx] + 1u >= gsc[ni] || hsz >= 256u) { continue; }
            gsc[ni] = gsc[top.idx] + 1u;
            uint32_t hx = ((uint32_t)nx > gx) ? ((uint32_t)nx - gx) : (gx - (uint32_t)nx);
            uint32_t hy = ((uint32_t)ny > gy) ? ((uint32_t)ny - gy) : (gy - (uint32_t)ny);
            size_t i = hsz++; heap[i] = (NodeItem){ni, gsc[ni] + ((hx > hy) ? hx : hy)};
            while (i > 0 && heap[i].f < heap[(i - 1) / 2].f) {
                NodeItem t = heap[i]; heap[i] = heap[(i - 1) / 2]; heap[(i - 1) / 2] = t; i = (i - 1) / 2;
            }
        }
    }
    return UINT32_MAX;
}

static uint32_t astar_octile_fixed_8way(const Grid *g, uint32_t src, uint32_t dst) {
    static const int32_t dx[8] = {1, -1, 0, 0, 1, 1, -1, -1}, dy[8] = {0, 0, 1, -1, 1, -1, 1, -1};
    uint32_t gsc[64]; NodeItem heap[256]; size_t hsz = 0, cells = g->w * g->h;
    uint32_t gx = dst % (uint32_t)g->w, gy = dst / (uint32_t)g->w;
    for (size_t i = 0; i < cells; ++i) { gsc[i] = UINT32_MAX; }
    gsc[src] = 0u; heap[hsz++] = (NodeItem){src, 0u};
    while (hsz > 0) {
        NodeItem top = heap[0]; heap[0] = heap[--hsz];
        for (size_t i = 0;;) {
            size_t l = 2 * i + 1, r = 2 * i + 2, s = i;
            if (l < hsz && heap[l].f < heap[s].f) { s = l; }
            if (r < hsz && heap[r].f < heap[s].f) { s = r; }
            if (s == i) { break; }
            NodeItem t = heap[i]; heap[i] = heap[s]; heap[s] = t; i = s;
        }
        if (top.idx == dst) { return gsc[dst]; }
        int32_t cx = (int32_t)(top.idx % (uint32_t)g->w), cy = (int32_t)(top.idx / (uint32_t)g->w);
        for (size_t d = 0; d < 8; ++d) {
            int32_t nx = cx + dx[d], ny = cy + dy[d];
            if (nx < 0 || ny < 0 || (size_t)nx >= g->w || (size_t)ny >= g->h) { continue; }
            uint32_t ni = (uint32_t)ny * (uint32_t)g->w + (uint32_t)nx, step = (d < 4) ? 10u : 14u;
            if (g->blocked[ni] || gsc[top.idx] + step >= gsc[ni] || hsz >= 256u) { continue; }
            gsc[ni] = gsc[top.idx] + step;
            uint32_t hx = ((uint32_t)nx > gx) ? ((uint32_t)nx - gx) : (gx - (uint32_t)nx);
            uint32_t hy = ((uint32_t)ny > gy) ? ((uint32_t)ny - gy) : (gy - (uint32_t)ny);
            uint32_t h = 10u * ((hx > hy) ? hx : hy) + 4u * ((hx < hy) ? hx : hy);
            size_t i = hsz++; heap[i] = (NodeItem){ni, gsc[ni] + h};
            while (i > 0 && heap[i].f < heap[(i - 1) / 2].f) {
                NodeItem t = heap[i]; heap[i] = heap[(i - 1) / 2]; heap[(i - 1) / 2] = t; i = (i - 1) / 2;
            }
        }
    }
    return UINT32_MAX;
}

static uint32_t astar_l2_sq_heuristic(const Grid *g, uint32_t src, uint32_t dst) {
    static const int32_t dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
    uint32_t gsc[64]; NodeItem heap[256]; size_t hsz = 0, cells = g->w * g->h;
    uint32_t gx = dst % (uint32_t)g->w, gy = dst / (uint32_t)g->w;
    for (size_t i = 0; i < cells; ++i) { gsc[i] = UINT32_MAX; }
    gsc[src] = 0u; heap[hsz++] = (NodeItem){src, 0u};
    while (hsz > 0) {
        NodeItem top = heap[0]; heap[0] = heap[--hsz];
        for (size_t i = 0;;) {
            size_t l = 2 * i + 1, r = 2 * i + 2, s = i;
            if (l < hsz && heap[l].f < heap[s].f) { s = l; }
            if (r < hsz && heap[r].f < heap[s].f) { s = r; }
            if (s == i) { break; }
            NodeItem t = heap[i]; heap[i] = heap[s]; heap[s] = t; i = s;
        }
        if (top.idx == dst) { return gsc[dst]; }
        int32_t cx = (int32_t)(top.idx % (uint32_t)g->w), cy = (int32_t)(top.idx / (uint32_t)g->w);
        for (size_t d = 0; d < 4; ++d) {
            int32_t nx = cx + dx[d], ny = cy + dy[d];
            if (nx < 0 || ny < 0 || (size_t)nx >= g->w || (size_t)ny >= g->h) { continue; }
            uint32_t ni = (uint32_t)ny * (uint32_t)g->w + (uint32_t)nx;
            if (g->blocked[ni] || gsc[top.idx] + 1u >= gsc[ni] || hsz >= 256u) { continue; }
            gsc[ni] = gsc[top.idx] + 1u;
            uint32_t hx = ((uint32_t)nx > gx) ? ((uint32_t)nx - gx) : (gx - (uint32_t)nx);
            uint32_t hy = ((uint32_t)ny > gy) ? ((uint32_t)ny - gy) : (gy - (uint32_t)ny);
            size_t i = hsz++; heap[i] = (NodeItem){ni, gsc[ni] + hx * hx + hy * hy};
            while (i > 0 && heap[i].f < heap[(i - 1) / 2].f) {
                NodeItem t = heap[i]; heap[i] = heap[(i - 1) / 2]; heap[(i - 1) / 2] = t; i = (i - 1) / 2;
            }
        }
    }
    return UINT32_MAX;
}

static uint32_t astar_isqrt_euclidean_8way(const Grid *g, uint32_t src, uint32_t dst) {
    static const int32_t dx[8] = {1, -1, 0, 0, 1, 1, -1, -1}, dy[8] = {0, 0, 1, -1, 1, -1, 1, -1};
    uint32_t gsc[64]; NodeItem heap[256]; size_t hsz = 0, cells = g->w * g->h;
    uint32_t gx = dst % (uint32_t)g->w, gy = dst / (uint32_t)g->w;
    for (size_t i = 0; i < cells; ++i) { gsc[i] = UINT32_MAX; }
    gsc[src] = 0u; heap[hsz++] = (NodeItem){src, 0u};
    while (hsz > 0) {
        NodeItem top = heap[0]; heap[0] = heap[--hsz];
        for (size_t i = 0;;) {
            size_t l = 2 * i + 1, r = 2 * i + 2, s = i;
            if (l < hsz && heap[l].f < heap[s].f) { s = l; }
            if (r < hsz && heap[r].f < heap[s].f) { s = r; }
            if (s == i) { break; }
            NodeItem t = heap[i]; heap[i] = heap[s]; heap[s] = t; i = s;
        }
        if (top.idx == dst) { return gsc[dst]; }
        int32_t cx = (int32_t)(top.idx % (uint32_t)g->w), cy = (int32_t)(top.idx / (uint32_t)g->w);
        for (size_t d = 0; d < 8; ++d) {
            int32_t nx = cx + dx[d], ny = cy + dy[d];
            if (nx < 0 || ny < 0 || (size_t)nx >= g->w || (size_t)ny >= g->h) { continue; }
            uint32_t ni = (uint32_t)ny * (uint32_t)g->w + (uint32_t)nx, step = (d < 4) ? 10u : 14u;
            if (g->blocked[ni] || gsc[top.idx] + step >= gsc[ni] || hsz >= 256u) { continue; }
            gsc[ni] = gsc[top.idx] + step;
            uint32_t hx = ((uint32_t)nx > gx) ? ((uint32_t)nx - gx) : (gx - (uint32_t)nx);
            uint32_t hy = ((uint32_t)ny > gy) ? ((uint32_t)ny - gy) : (gy - (uint32_t)ny);
            uint32_t sq = 100u * (hx * hx + hy * hy), root = 0u;
            while ((root + 1u) * (root + 1u) <= sq) { ++root; }
            size_t i = hsz++; heap[i] = (NodeItem){ni, gsc[ni] + root};
            while (i > 0 && heap[i].f < heap[(i - 1) / 2].f) {
                NodeItem t = heap[i]; heap[i] = heap[(i - 1) / 2]; heap[(i - 1) / 2] = t; i = (i - 1) / 2;
            }
        }
    }
    return UINT32_MAX;
}

static uint32_t astar_linear_scan_open(const Grid *g, uint32_t src, uint32_t dst) {
    static const int32_t dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
    uint32_t gsc[64], fsc[64]; uint8_t open[64] = {0}, closed[64] = {0};
    size_t cells = g->w * g->h;
    uint32_t gx = dst % (uint32_t)g->w, gy = dst / (uint32_t)g->w;
    for (size_t i = 0; i < cells; ++i) { gsc[i] = UINT32_MAX; fsc[i] = UINT32_MAX; }
    gsc[src] = 0u; fsc[src] = 0u; open[src] = 1u;
    for (size_t step = 0; step < cells; ++step) {
        size_t u = cells; uint32_t best = UINT32_MAX;
        for (size_t i = 0; i < cells; ++i) {
            if (open[i] && !closed[i] && fsc[i] < best) { best = fsc[i]; u = i; }
        }
        if (u == cells || (uint32_t)u == dst) { return gsc[dst]; }
        open[u] = 0u; closed[u] = 1u;
        int32_t cx = (int32_t)(u % g->w), cy = (int32_t)(u / g->w);
        for (size_t d = 0; d < 4; ++d) {
            int32_t nx = cx + dx[d], ny = cy + dy[d];
            if (nx < 0 || ny < 0 || (size_t)nx >= g->w || (size_t)ny >= g->h) { continue; }
            uint32_t ni = (uint32_t)ny * (uint32_t)g->w + (uint32_t)nx;
            if (g->blocked[ni] || closed[ni] || gsc[u] + 1u >= gsc[ni]) { continue; }
            uint32_t h = (((uint32_t)nx > gx) ? ((uint32_t)nx - gx) : (gx - (uint32_t)nx)) +
                         (((uint32_t)ny > gy) ? ((uint32_t)ny - gy) : (gy - (uint32_t)ny));
            gsc[ni] = gsc[u] + 1u; fsc[ni] = gsc[ni] + h; open[ni] = 1u;
        }
    }
    return gsc[dst];
}

static uint32_t astar_reconstruct_path_len(const Grid *g, uint32_t src, uint32_t dst) {
    static const int32_t dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
    uint32_t gsc[64], fsc[64], parent[64]; uint8_t closed[64] = {0};
    size_t cells = g->w * g->h;
    uint32_t gx = dst % (uint32_t)g->w, gy = dst / (uint32_t)g->w;
    for (size_t i = 0; i < cells; ++i) { gsc[i] = UINT32_MAX; fsc[i] = UINT32_MAX; parent[i] = (uint32_t)cells; }
    gsc[src] = 0u; fsc[src] = 0u;
    for (size_t step = 0; step < cells; ++step) {
        size_t u = cells; uint32_t best = UINT32_MAX;
        for (size_t i = 0; i < cells; ++i) {
            if (!closed[i] && fsc[i] < best) { best = fsc[i]; u = i; }
        }
        if (u == cells || (uint32_t)u == dst) { break; }
        closed[u] = 1u;
        int32_t cx = (int32_t)(u % g->w), cy = (int32_t)(u / g->w);
        for (size_t d = 0; d < 4; ++d) {
            int32_t nx = cx + dx[d], ny = cy + dy[d];
            if (nx < 0 || ny < 0 || (size_t)nx >= g->w || (size_t)ny >= g->h) { continue; }
            uint32_t ni = (uint32_t)ny * (uint32_t)g->w + (uint32_t)nx;
            if (g->blocked[ni] || closed[ni] || gsc[u] + 1u >= gsc[ni]) { continue; }
            uint32_t h = (((uint32_t)nx > gx) ? ((uint32_t)nx - gx) : (gx - (uint32_t)nx)) +
                         (((uint32_t)ny > gy) ? ((uint32_t)ny - gy) : (gy - (uint32_t)ny));
            gsc[ni] = gsc[u] + 1u; fsc[ni] = gsc[ni] + h; parent[ni] = (uint32_t)u;
        }
    }
    uint32_t hops = 0u;
    for (uint32_t cur = dst; cur != src && parent[cur] < cells && hops < cells; cur = parent[cur]) { ++hops; }
    return hops;
}

static uint32_t astar_terrain_cost_4way(const Grid *g, const uint8_t *cost, uint32_t src, uint32_t dst) {
    static const int32_t dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
    uint32_t gsc[64], fsc[64]; uint8_t closed[64] = {0};
    size_t cells = g->w * g->h;
    uint32_t gx = dst % (uint32_t)g->w, gy = dst / (uint32_t)g->w;
    for (size_t i = 0; i < cells; ++i) { gsc[i] = UINT32_MAX; fsc[i] = UINT32_MAX; }
    gsc[src] = 0u; fsc[src] = 0u;
    for (size_t step = 0; step < cells; ++step) {
        size_t u = cells; uint32_t best = UINT32_MAX;
        for (size_t i = 0; i < cells; ++i) {
            if (!closed[i] && fsc[i] < best) { best = fsc[i]; u = i; }
        }
        if (u == cells || (uint32_t)u == dst) { return gsc[dst]; }
        closed[u] = 1u;
        int32_t cx = (int32_t)(u % g->w), cy = (int32_t)(u / g->w);
        for (size_t d = 0; d < 4; ++d) {
            int32_t nx = cx + dx[d], ny = cy + dy[d];
            if (nx < 0 || ny < 0 || (size_t)nx >= g->w || (size_t)ny >= g->h) { continue; }
            uint32_t ni = (uint32_t)ny * (uint32_t)g->w + (uint32_t)nx;
            uint32_t step_c = 1u + (uint32_t)cost[ni];
            if (g->blocked[ni] || closed[ni] || gsc[u] + step_c >= gsc[ni]) { continue; }
            uint32_t h = (((uint32_t)nx > gx) ? ((uint32_t)nx - gx) : (gx - (uint32_t)nx)) +
                         (((uint32_t)ny > gy) ? ((uint32_t)ny - gy) : (gy - (uint32_t)ny));
            gsc[ni] = gsc[u] + step_c; fsc[ni] = gsc[ni] + h;
        }
    }
    return gsc[dst];
}

static uint32_t astar_bidirectional_greedy(const Grid *g, uint32_t src, uint32_t dst) {
    static const int32_t dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
    uint32_t gf[64], gb[64]; uint8_t sf[64] = {0}, sb[64] = {0};
    size_t cells = g->w * g->h;
    uint32_t sx = src % (uint32_t)g->w, sy = src / (uint32_t)g->w;
    uint32_t gx = dst % (uint32_t)g->w, gy = dst / (uint32_t)g->w;
    for (size_t i = 0; i < cells; ++i) { gf[i] = UINT32_MAX; gb[i] = UINT32_MAX; }
    gf[src] = 0u; gb[dst] = 0u;
    uint32_t mu = UINT32_MAX;
    for (size_t step = 0; step < cells; ++step) {
        size_t uf = cells, ub = cells; uint32_t bf = UINT32_MAX, bb = UINT32_MAX;
        for (size_t i = 0; i < cells; ++i) {
            uint32_t x = (uint32_t)(i % g->w), y = (uint32_t)(i / g->w);
            uint32_t hf = ((x > gx) ? x - gx : gx - x) + ((y > gy) ? y - gy : gy - y);
            uint32_t hb = ((x > sx) ? x - sx : sx - x) + ((y > sy) ? y - sy : sy - y);
            if (!sf[i] && gf[i] != UINT32_MAX && gf[i] + hf < bf) { bf = gf[i] + hf; uf = i; }
            if (!sb[i] && gb[i] != UINT32_MAX && gb[i] + hb < bb) { bb = gb[i] + hb; ub = i; }
        }
        if (uf == cells || ub == cells) { break; }
        sf[uf] = 1u; sb[ub] = 1u;
        if (sb[uf] && gf[uf] + gb[uf] < mu) { mu = gf[uf] + gb[uf]; }
        if (sf[ub] && gf[ub] + gb[ub] < mu) { mu = gf[ub] + gb[ub]; }
        for (size_t d = 0; d < 4; ++d) {
            int32_t nxf = (int32_t)(uf % g->w) + dx[d], nyf = (int32_t)(uf / g->w) + dy[d];
            if (nxf >= 0 && nyf >= 0 && (size_t)nxf < g->w && (size_t)nyf < g->h) {
                uint32_t ni = (uint32_t)nyf * (uint32_t)g->w + (uint32_t)nxf;
                if (!g->blocked[ni] && gf[uf] + 1u < gf[ni]) { gf[ni] = gf[uf] + 1u; }
            }
            int32_t nxb = (int32_t)(ub % g->w) + dx[d], nyb = (int32_t)(ub / g->w) + dy[d];
            if (nxb >= 0 && nyb >= 0 && (size_t)nxb < g->w && (size_t)nyb < g->h) {
                uint32_t ni = (uint32_t)nyb * (uint32_t)g->w + (uint32_t)nxb;
                if (!g->blocked[ni] && gb[ub] + 1u < gb[ni]) { gb[ni] = gb[ub] + 1u; }
            }
        }
    }
    return mu;
}

int main(int argc, char **argv) {
    const size_t w = 8, h = 8;
    uint32_t seed = (uint32_t)argc + ((argc > 0 && argv[0] != NULL) ? (uint32_t)(unsigned char)argv[0][0] : 0u);
    uint8_t blocked[64] = {0}, cost[64] = {0};
    for (size_t i = 0; i < w * h; ++i) {
        cost[i] = (uint8_t)((seed + (uint32_t)i * 3u) % 4u);
        if (i != 0 && i != 63 && (i % 9 == 4) && ((seed + (uint32_t)i) % 2u == 0u)) { blocked[i] = 1u; }
    }
    blocked[10] = 1u; blocked[18] = 1u; blocked[26] = 1u;
    Grid g = {w, h, blocked};
    uint32_t acc = 0u;
    acc ^= astar_manhattan_4way(&g, 0u, 63u);
    acc ^= astar_zero_dijkstra_4way(&g, 0u, 63u);
    acc ^= astar_weighted_4way(&g, 0u, 63u, 2u);
    acc ^= astar_tiebreak_h_4way(&g, 0u, 63u);
    acc ^= astar_chebyshev_8way(&g, 0u, 63u);
    acc ^= astar_octile_fixed_8way(&g, 0u, 63u);
    acc ^= astar_l2_sq_heuristic(&g, 0u, 63u);
    acc ^= astar_isqrt_euclidean_8way(&g, 0u, 63u);
    acc ^= astar_linear_scan_open(&g, 0u, 63u);
    acc ^= astar_reconstruct_path_len(&g, 0u, 63u);
    acc ^= astar_terrain_cost_4way(&g, cost, 0u, 63u);
    acc ^= astar_bidirectional_greedy(&g, 0u, 63u);
    acc ^= (uint32_t)((argc > 0 && argv[0] != NULL && argv[0][0] == 0) ? 1 : 0);
    return (int)(acc & 0x7fu);
}
