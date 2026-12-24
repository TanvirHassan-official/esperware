#include <stddef.h>
#include <stdint.h>

typedef struct {
    int32_t row;
    int32_t col;
} GridPoint;

/* Variants contrast connectivity, traversal container, visited tracking, and fill rule. */

static uint32_t flood_fill_4_recursive(uint8_t *grid, int32_t rows, int32_t cols, int32_t r,
                                       int32_t c, uint8_t target, uint8_t color, uint32_t depth) {
    if (depth == 0u || r < 0 || c < 0 || r >= rows || c >= cols) return 0u;
    size_t idx = (size_t)r * (size_t)cols + (size_t)c;
    if (grid[idx] != target || target == color) return 0u;
    grid[idx] = color;
    uint32_t count = 1u;
    count += flood_fill_4_recursive(grid, rows, cols, r - 1, c, target, color, depth - 1u);
    count += flood_fill_4_recursive(grid, rows, cols, r + 1, c, target, color, depth - 1u);
    count += flood_fill_4_recursive(grid, rows, cols, r, c - 1, target, color, depth - 1u);
    count += flood_fill_4_recursive(grid, rows, cols, r, c + 1, target, color, depth - 1u);
    return count;
}

static uint32_t flood_fill_8_recursive(uint8_t *grid, int32_t rows, int32_t cols, int32_t r,
                                       int32_t c, uint8_t target, uint8_t color, uint32_t depth) {
    if (depth == 0u || r < 0 || c < 0 || r >= rows || c >= cols) return 0u;
    size_t idx = (size_t)r * (size_t)cols + (size_t)c;
    if (grid[idx] != target || target == color) return 0u;
    grid[idx] = color;
    uint32_t count = 1u;
    for (int32_t dr = -1; dr <= 1; ++dr) {
        for (int32_t dc = -1; dc <= 1; ++dc) {
            if (dr == 0 && dc == 0) continue;
            count += flood_fill_8_recursive(grid, rows, cols, r + dr, c + dc, target, color, depth - 1u);
        }
    }
    return count;
}

static uint32_t flood_fill_4_stack_aos(uint8_t *grid, int32_t rows, int32_t cols,
                                       GridPoint start, uint8_t color) {
    if (start.row < 0 || start.col < 0 || start.row >= rows || start.col >= cols) return 0u;
    uint8_t target = grid[(size_t)start.row * (size_t)cols + (size_t)start.col];
    if (target == color) return 0u;
    GridPoint stack[128];
    uint32_t top = 1u, filled = 0u;
    stack[0] = start;
    while (top > 0u) {
        GridPoint p = stack[--top];
        if (p.row < 0 || p.col < 0 || p.row >= rows || p.col >= cols) continue;
        size_t idx = (size_t)p.row * (size_t)cols + (size_t)p.col;
        if (grid[idx] != target) continue;
        grid[idx] = color;
        ++filled;
        if (top + 4u <= 128u) {
            stack[top++] = (GridPoint){p.row - 1, p.col};
            stack[top++] = (GridPoint){p.row + 1, p.col};
            stack[top++] = (GridPoint){p.row, p.col - 1};
            stack[top++] = (GridPoint){p.row, p.col + 1};
        }
    }
    return filled;
}

static uint32_t flood_fill_4_stack_packed(uint8_t *grid, uint32_t rows, uint32_t cols,
                                          uint32_t sr, uint32_t sc, uint8_t color) {
    if (sr >= rows || sc >= cols) return 0u;
    uint8_t target = grid[(size_t)sr * cols + sc];
    if (target == color) return 0u;
    uint32_t stack[128], top = 1u, filled = 0u;
    stack[0] = (sr << 16) | sc;
    while (top > 0u) {
        uint32_t code = stack[--top], r = code >> 16, c = code & 0xffffu;
        size_t idx = (size_t)r * cols + c;
        if (grid[idx] != target) continue;
        grid[idx] = color;
        ++filled;
        if (r > 0u && top < 128u) stack[top++] = ((r - 1u) << 16) | c;
        if (r + 1u < rows && top < 128u) stack[top++] = ((r + 1u) << 16) | c;
        if (c > 0u && top < 128u) stack[top++] = (r << 16) | (c - 1u);
        if (c + 1u < cols && top < 128u) stack[top++] = (r << 16) | (c + 1u);
    }
    return filled;
}

static uint32_t flood_fill_8_stack_packed(uint8_t *grid, uint32_t rows, uint32_t cols,
                                          uint32_t sr, uint32_t sc, uint8_t color) {
    static const int32_t dr[8] = {-1, -1, -1, 0, 0, 1, 1, 1};
    static const int32_t dc[8] = {-1, 0, 1, -1, 1, -1, 0, 1};
    uint8_t target = grid[(size_t)sr * cols + sc];
    if (target == color) return 0u;
    uint32_t stack[256], top = 1u, filled = 0u;
    stack[0] = (sr << 16) | sc;
    while (top > 0u) {
        uint32_t code = stack[--top];
        int32_t r = (int32_t)(code >> 16), c = (int32_t)(code & 0xffffu);
        size_t idx = (size_t)r * cols + (size_t)c;
        if (grid[idx] != target) continue;
        grid[idx] = color;
        ++filled;
        for (uint32_t k = 0u; k < 8u && top < 256u; ++k) {
            int32_t nr = r + dr[k], nc = c + dc[k];
            if (nr >= 0 && nc >= 0 && nr < (int32_t)rows && nc < (int32_t)cols) {
                stack[top++] = ((uint32_t)nr << 16) | (uint32_t)nc;
            }
        }
    }
    return filled;
}

static uint32_t flood_fill_4_queue_bfs(uint8_t *grid, uint32_t rows, uint32_t cols,
                                       uint32_t sr, uint32_t sc, uint8_t color) {
    uint8_t target = grid[(size_t)sr * cols + sc];
    if (target == color) return 0u;
    uint32_t queue[128], head = 0u, tail = 0u, filled = 0u;
    grid[(size_t)sr * cols + sc] = color;
    queue[tail++] = (sr << 16) | sc;
    while (head < tail) {
        uint32_t code = queue[head++ & 127u], r = code >> 16, c = code & 0xffffu;
        ++filled;
        static const int32_t dr[4] = {-1, 1, 0, 0};
        static const int32_t dc[4] = {0, 0, -1, 1};
        for (uint32_t k = 0u; k < 4u; ++k) {
            int32_t nr = (int32_t)r + dr[k], nc = (int32_t)c + dc[k];
            if (nr < 0 || nc < 0 || nr >= (int32_t)rows || nc >= (int32_t)cols) continue;
            size_t idx = (size_t)nr * cols + (size_t)nc;
            if (grid[idx] != target) continue;
            grid[idx] = color;
            queue[tail++ & 127u] = ((uint32_t)nr << 16) | (uint32_t)nc;
        }
    }
    return filled;
}

static uint32_t flood_fill_8_queue_bfs(uint8_t *grid, uint32_t rows, uint32_t cols,
                                       uint32_t sr, uint32_t sc, uint8_t color) {
    static const int32_t dr[8] = {-1, -1, -1, 0, 0, 1, 1, 1};
    static const int32_t dc[8] = {-1, 0, 1, -1, 1, -1, 0, 1};
    uint8_t target = grid[(size_t)sr * cols + sc];
    if (target == color) return 0u;
    uint32_t queue[128], head = 0u, tail = 0u, filled = 0u;
    grid[(size_t)sr * cols + sc] = color;
    queue[tail++] = (sr << 16) | sc;
    while (head < tail) {
        uint32_t code = queue[head++ & 127u], r = code >> 16, c = code & 0xffffu;
        ++filled;
        for (uint32_t k = 0u; k < 8u; ++k) {
            int32_t nr = (int32_t)r + dr[k], nc = (int32_t)c + dc[k];
            if (nr < 0 || nc < 0 || nr >= (int32_t)rows || nc >= (int32_t)cols) continue;
            size_t idx = (size_t)nr * cols + (size_t)nc;
            if (grid[idx] != target) continue;
            grid[idx] = color;
            queue[tail++ & 127u] = ((uint32_t)nr << 16) | (uint32_t)nc;
        }
    }
    return filled;
}

static uint32_t flood_fill_scanline_4(uint8_t *grid, uint32_t rows, uint32_t cols,
                                      uint32_t sr, uint32_t sc, uint8_t color) {
    uint8_t target = grid[(size_t)sr * cols + sc];
    if (target == color) return 0u;
    uint32_t stack[128], top = 1u, filled = 0u;
    stack[0] = (sr << 16) | sc;
    while (top > 0u) {
        uint32_t code = stack[--top], r = code >> 16, c = code & 0xffffu;
        uint32_t left = c;
        while (left > 0u && grid[(size_t)r * cols + (left - 1u)] == target) --left;
        uint8_t span_up = 0u, span_dn = 0u;
        for (uint32_t x = left; x < cols && grid[(size_t)r * cols + x] == target; ++x) {
            grid[(size_t)r * cols + x] = color;
            ++filled;
            uint8_t up = (r > 0u && grid[(size_t)(r - 1u) * cols + x] == target) ? 1u : 0u;
            uint8_t dn = (r + 1u < rows && grid[(size_t)(r + 1u) * cols + x] == target) ? 1u : 0u;
            if (up != 0u && span_up == 0u && top < 128u) stack[top++] = ((r - 1u) << 16) | x;
            if (dn != 0u && span_dn == 0u && top < 128u) stack[top++] = ((r + 1u) << 16) | x;
            span_up = up;
            span_dn = dn;
        }
    }
    return filled;
}

static uint32_t flood_fill_bitset_visited(const uint8_t *grid, uint32_t rows, uint32_t cols,
                                          uint32_t sr, uint32_t sc, uint64_t *visited) {
    uint8_t target = grid[(size_t)sr * cols + sc];
    uint32_t queue[128], head = 0u, tail = 0u, filled = 0u;
    size_t start_bit = (size_t)sr * cols + sc;
    visited[start_bit >> 6] |= (uint64_t)1u << (start_bit & 63u);
    queue[tail++] = (sr << 16) | sc;
    while (head < tail) {
        uint32_t code = queue[head++ & 127u], r = code >> 16, c = code & 0xffffu;
        ++filled;
        if (r > 0u) { size_t b = (size_t)(r - 1u) * cols + c;
            if (grid[b] == target && ((visited[b >> 6] >> (b & 63u)) & 1u) == 0u) {
                visited[b >> 6] |= (uint64_t)1u << (b & 63u); queue[tail++ & 127u] = ((r - 1u) << 16) | c; } }
        if (r + 1u < rows) { size_t b = (size_t)(r + 1u) * cols + c;
            if (grid[b] == target && ((visited[b >> 6] >> (b & 63u)) & 1u) == 0u) {
                visited[b >> 6] |= (uint64_t)1u << (b & 63u); queue[tail++ & 127u] = ((r + 1u) << 16) | c; } }
        if (c > 0u) { size_t b = (size_t)r * cols + (c - 1u);
            if (grid[b] == target && ((visited[b >> 6] >> (b & 63u)) & 1u) == 0u) {
                visited[b >> 6] |= (uint64_t)1u << (b & 63u); queue[tail++ & 127u] = (r << 16) | (c - 1u); } }
        if (c + 1u < cols) { size_t b = (size_t)r * cols + (c + 1u);
            if (grid[b] == target && ((visited[b >> 6] >> (b & 63u)) & 1u) == 0u) {
                visited[b >> 6] |= (uint64_t)1u << (b & 63u); queue[tail++ & 127u] = (r << 16) | (c + 1u); } }
    }
    return filled;
}

static uint32_t flood_fill_boundary_4(uint8_t *grid, uint32_t rows, uint32_t cols,
                                      uint32_t sr, uint32_t sc, uint8_t border, uint8_t color) {
    uint32_t stack[128], top = 1u, filled = 0u;
    stack[0] = (sr << 16) | sc;
    while (top > 0u) {
        uint32_t code = stack[--top], r = code >> 16, c = code & 0xffffu;
        size_t idx = (size_t)r * cols + c;
        if (grid[idx] == border || grid[idx] == color) continue;
        grid[idx] = color;
        ++filled;
        if (r > 0u && top < 128u) stack[top++] = ((r - 1u) << 16) | c;
        if (r + 1u < rows && top < 128u) stack[top++] = ((r + 1u) << 16) | c;
        if (c > 0u && top < 128u) stack[top++] = (r << 16) | (c - 1u);
        if (c + 1u < cols && top < 128u) stack[top++] = (r << 16) | (c + 1u);
    }
    return filled;
}

static uint32_t flood_fill_tolerance_4(uint8_t *grid, uint32_t rows, uint32_t cols,
                                       uint32_t sr, uint32_t sc, uint8_t tol, uint8_t color) {
    uint8_t seed_val = grid[(size_t)sr * cols + sc];
    uint8_t seen[64] = {0};
    uint32_t stack[128], top = 1u, filled = 0u;
    stack[0] = (sr << 16) | sc;
    while (top > 0u) {
        uint32_t code = stack[--top], r = code >> 16, c = code & 0xffffu;
        size_t idx = (size_t)r * cols + c;
        if (seen[idx] != 0u) continue;
        uint8_t v = grid[idx];
        uint8_t diff = v > seed_val ? (uint8_t)(v - seed_val) : (uint8_t)(seed_val - v);
        if (diff > tol) continue;
        seen[idx] = 1u;
        grid[idx] = color;
        ++filled;
        if (r > 0u && top < 128u) stack[top++] = ((r - 1u) << 16) | c;
        if (r + 1u < rows && top < 128u) stack[top++] = ((r + 1u) << 16) | c;
        if (c > 0u && top < 128u) stack[top++] = (r << 16) | (c - 1u);
        if (c + 1u < cols && top < 128u) stack[top++] = (r << 16) | (c + 1u);
    }
    return filled;
}

static uint32_t flood_count_components_4(const uint8_t *grid, uint32_t rows, uint32_t cols,
                                         uint8_t match_val) {
    uint8_t copy[64];
    for (uint32_t i = 0u; i < rows * cols; ++i) copy[i] = grid[i];
    uint32_t comps = 0u;
    for (uint32_t r = 0u; r < rows; ++r) {
        for (uint32_t c = 0u; c < cols; ++c) {
            if (copy[(size_t)r * cols + c] == match_val) {
                (void)flood_fill_scanline_4(copy, rows, cols, r, c, (uint8_t)(match_val ^ 0xffu));
                ++comps;
            }
        }
    }
    return comps;
}

int main(int argc, char **argv) {
    uint32_t seed = (argc > 0 && argv[0] != NULL) ? (uint32_t)(unsigned char)argv[0][0] : 2u;
    seed ^= (uint32_t)argc * 11u;
    enum { N = 8u };
    uint8_t base[N * N], g[N * N];
    for (uint32_t r = 0u; r < N; ++r) {
        for (uint32_t c = 0u; c < N; ++c) {
            base[(size_t)r * N + c] = (uint8_t)(((r * 7u + c * 13u + seed) % 3u) == 0u ? 1u : 0u);
        }
    }
    uint32_t acc = 0u;
    uint64_t visited[1] = {0};
    for (uint32_t i = 0u; i < N * N; ++i) g[i] = base[i];
    acc += flood_fill_4_recursive(g, (int32_t)N, (int32_t)N, 0, 0, base[0], 9u, 64u);
    for (uint32_t i = 0u; i < N * N; ++i) g[i] = base[i];
    acc += flood_fill_8_recursive(g, (int32_t)N, (int32_t)N, 0, 0, base[0], 9u, 64u);
    for (uint32_t i = 0u; i < N * N; ++i) g[i] = base[i];
    acc += flood_fill_4_stack_aos(g, (int32_t)N, (int32_t)N, (GridPoint){0, 0}, 9u);
    for (uint32_t i = 0u; i < N * N; ++i) g[i] = base[i];
    acc += flood_fill_4_stack_packed(g, N, N, 0u, 0u, 9u);
    for (uint32_t i = 0u; i < N * N; ++i) g[i] = base[i];
    acc += flood_fill_8_stack_packed(g, N, N, 0u, 0u, 9u);
    for (uint32_t i = 0u; i < N * N; ++i) g[i] = base[i];
    acc += flood_fill_4_queue_bfs(g, N, N, 0u, 0u, 9u);
    for (uint32_t i = 0u; i < N * N; ++i) g[i] = base[i];
    acc += flood_fill_8_queue_bfs(g, N, N, 0u, 0u, 9u);
    for (uint32_t i = 0u; i < N * N; ++i) g[i] = base[i];
    acc += flood_fill_scanline_4(g, N, N, 0u, 0u, 9u);
    acc += flood_fill_bitset_visited(base, N, N, 0u, 0u, visited);
    for (uint32_t i = 0u; i < N * N; ++i) g[i] = base[i];
    acc += flood_fill_boundary_4(g, N, N, 0u, 0u, 1u, 7u);
    for (uint32_t i = 0u; i < N * N; ++i) g[i] = (uint8_t)(base[i] * 2u + ((i + seed) % 3u));
    acc += flood_fill_tolerance_4(g, N, N, 0u, 0u, 2u, 11u);
    acc += flood_count_components_4(base, N, N, 0u);
    uint32_t arg_bit = (argc > 0 && argv[0] != NULL && argv[0][0] == 0) ? 1u : 0u;
    return (int)((acc ^ arg_bit) & 0x7fu);
}
