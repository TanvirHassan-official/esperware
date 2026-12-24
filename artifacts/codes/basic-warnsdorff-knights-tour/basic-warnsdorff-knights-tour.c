#include <stddef.h>
#include <stdint.h>

typedef struct {
    int32_t dr;
    int32_t dc;
} KnightStep;

/* Variants contrast offset lookup, degree tie-breakers, visited storage, and tour closure. */

static uint32_t knight_degree_table(const uint8_t *board, int32_t n, int32_t r, int32_t c) {
    static const KnightStep moves[8] = {
        {-2, -1}, {-2, 1}, {-1, -2}, {-1, 2}, {1, -2}, {1, 2}, {2, -1}, {2, 1}
    };
    uint32_t deg = 0u;
    for (uint32_t k = 0u; k < 8u; ++k) {
        int32_t nr = r + moves[k].dr, nc = c + moves[k].dc;
        if (nr >= 0 && nc >= 0 && nr < n && nc < n &&
            board[(size_t)nr * (size_t)n + (size_t)nc] == 0u) {
            ++deg;
        }
    }
    return deg;
}

static uint32_t knight_degree_branchless(const uint8_t *board, int32_t n, int32_t r, int32_t c) {
    static const int32_t dr[8] = {-2, -2, -1, -1, 1, 1, 2, 2};
    static const int32_t dc[8] = {-1, 1, -2, 2, -2, 2, -1, 1};
    uint32_t deg = 0u;
    for (uint32_t k = 0u; k < 8u; ++k) {
        int32_t nr = r + dr[k], nc = c + dc[k];
        uint32_t inside = (uint32_t)((nr >= 0) & (nc >= 0) & (nr < n) & (nc < n));
        int32_t sr = inside ? nr : 0, sc = inside ? nc : 0;
        uint32_t empty = (uint32_t)(board[(size_t)sr * (size_t)n + (size_t)sc] == 0u);
        deg += inside & empty;
    }
    return deg;
}

static uint32_t knight_degree_bitboard(uint64_t visited, int32_t r, int32_t c) {
    static const int32_t dr[8] = {-2, -2, -1, -1, 1, 1, 2, 2};
    static const int32_t dc[8] = {-1, 1, -2, 2, -2, 2, -1, 1};
    uint32_t deg = 0u;
    for (uint32_t k = 0u; k < 8u; ++k) {
        int32_t nr = r + dr[k], nc = c + dc[k];
        if (nr >= 0 && nc >= 0 && nr < 8 && nc < 8) {
            uint32_t sq = (uint32_t)(nr * 8 + nc);
            deg += (uint32_t)(((visited >> sq) & 1u) == 0u);
        }
    }
    return deg;
}

static int32_t knight_center_dist_sq(int32_t n, int32_t r, int32_t c) {
    int32_t mid = n - 1;
    int32_t dr = 2 * r - mid;
    int32_t dc = 2 * c - mid;
    return dr * dr + dc * dc;
}

static int32_t knight_corner_manhattan(int32_t n, int32_t r, int32_t c) {
    int32_t dr = (r < n - 1 - r) ? r : (n - 1 - r);
    int32_t dc = (c < n - 1 - c) ? c : (n - 1 - c);
    return dr + dc;
}

static uint32_t knight_tour_first_tie(uint8_t *board, int32_t n, int32_t sr, int32_t sc) {
    static const int32_t dr[8] = {-2, -2, -1, -1, 1, 1, 2, 2};
    static const int32_t dc[8] = {-1, 1, -2, 2, -2, 2, -1, 1};
    for (int32_t i = 0; i < n * n; ++i) board[i] = 0u;
    int32_t r = sr, c = sc;
    uint32_t step = 1u;
    board[(size_t)r * (size_t)n + (size_t)c] = (uint8_t)step;
    while (step < (uint32_t)(n * n)) {
        uint32_t best_deg = 9u;
        int32_t best_r = -1, best_c = -1;
        for (uint32_t k = 0u; k < 8u; ++k) {
            int32_t nr = r + dr[k], nc = c + dc[k];
            if (nr < 0 || nc < 0 || nr >= n || nc >= n || board[(size_t)nr * (size_t)n + (size_t)nc] != 0u) continue;
            uint32_t d = knight_degree_table(board, n, nr, nc);
            if (d < best_deg) { best_deg = d; best_r = nr; best_c = nc; }
        }
        if (best_r < 0) break;
        r = best_r; c = best_c;
        board[(size_t)r * (size_t)n + (size_t)c] = (uint8_t)(++step);
    }
    return step;
}

static uint32_t knight_tour_last_tie(uint8_t *board, int32_t n, int32_t sr, int32_t sc) {
    static const int32_t dr[8] = {-2, -2, -1, -1, 1, 1, 2, 2};
    static const int32_t dc[8] = {-1, 1, -2, 2, -2, 2, -1, 1};
    for (int32_t i = 0; i < n * n; ++i) board[i] = 0u;
    int32_t r = sr, c = sc;
    uint32_t step = 1u;
    board[(size_t)r * (size_t)n + (size_t)c] = (uint8_t)step;
    while (step < (uint32_t)(n * n)) {
        uint32_t best_deg = 9u;
        int32_t best_r = -1, best_c = -1;
        for (uint32_t k = 0u; k < 8u; ++k) {
            int32_t nr = r + dr[k], nc = c + dc[k];
            if (nr < 0 || nc < 0 || nr >= n || nc >= n || board[(size_t)nr * (size_t)n + (size_t)nc] != 0u) continue;
            uint32_t d = knight_degree_branchless(board, n, nr, nc);
            if (d <= best_deg) { best_deg = d; best_r = nr; best_c = nc; }
        }
        if (best_r < 0) break;
        r = best_r; c = best_c;
        board[(size_t)r * (size_t)n + (size_t)c] = (uint8_t)(++step);
    }
    return step;
}

static uint32_t knight_tour_center_tie(uint8_t *board, int32_t n, int32_t sr, int32_t sc) {
    static const int32_t dr[8] = {-2, -2, -1, -1, 1, 1, 2, 2};
    static const int32_t dc[8] = {-1, 1, -2, 2, -2, 2, -1, 1};
    for (int32_t i = 0; i < n * n; ++i) board[i] = 0u;
    int32_t r = sr, c = sc;
    uint32_t step = 1u;
    board[(size_t)r * (size_t)n + (size_t)c] = (uint8_t)step;
    while (step < (uint32_t)(n * n)) {
        uint32_t best_deg = 9u;
        int32_t best_dist = -1, best_r = -1, best_c = -1;
        for (uint32_t k = 0u; k < 8u; ++k) {
            int32_t nr = r + dr[k], nc = c + dc[k];
            if (nr < 0 || nc < 0 || nr >= n || nc >= n || board[(size_t)nr * (size_t)n + (size_t)nc] != 0u) continue;
            uint32_t d = knight_degree_table(board, n, nr, nc);
            int32_t dist = knight_center_dist_sq(n, nr, nc);
            if (d < best_deg || (d == best_deg && dist > best_dist)) {
                best_deg = d; best_dist = dist; best_r = nr; best_c = nc;
            }
        }
        if (best_r < 0) break;
        r = best_r; c = best_c;
        board[(size_t)r * (size_t)n + (size_t)c] = (uint8_t)(++step);
    }
    return step;
}

static uint32_t knight_tour_manhattan_tie(uint8_t *board, int32_t n, int32_t sr, int32_t sc) {
    static const int32_t dr[8] = {-2, -2, -1, -1, 1, 1, 2, 2};
    static const int32_t dc[8] = {-1, 1, -2, 2, -2, 2, -1, 1};
    for (int32_t i = 0; i < n * n; ++i) board[i] = 0u;
    int32_t r = sr, c = sc;
    uint32_t step = 1u;
    board[(size_t)r * (size_t)n + (size_t)c] = (uint8_t)step;
    while (step < (uint32_t)(n * n)) {
        uint32_t best_deg = 9u;
        int32_t best_m = n * 2, best_r = -1, best_c = -1;
        for (uint32_t k = 0u; k < 8u; ++k) {
            int32_t nr = r + dr[k], nc = c + dc[k];
            if (nr < 0 || nc < 0 || nr >= n || nc >= n || board[(size_t)nr * (size_t)n + (size_t)nc] != 0u) continue;
            uint32_t d = knight_degree_table(board, n, nr, nc);
            int32_t m = knight_corner_manhattan(n, nr, nc);
            if (d < best_deg || (d == best_deg && m < best_m)) {
                best_deg = d; best_m = m; best_r = nr; best_c = nc;
            }
        }
        if (best_r < 0) break;
        r = best_r; c = best_c;
        board[(size_t)r * (size_t)n + (size_t)c] = (uint8_t)(++step);
    }
    return step;
}

static uint32_t knight_tour_secondary_degree(uint8_t *board, int32_t n, int32_t sr, int32_t sc) {
    static const int32_t dr[8] = {-2, -2, -1, -1, 1, 1, 2, 2};
    static const int32_t dc[8] = {-1, 1, -2, 2, -2, 2, -1, 1};
    for (int32_t i = 0; i < n * n; ++i) board[i] = 0u;
    int32_t r = sr, c = sc;
    uint32_t step = 1u;
    board[(size_t)r * (size_t)n + (size_t)c] = (uint8_t)step;
    while (step < (uint32_t)(n * n)) {
        uint32_t best_deg = 9u, best_sec = 99u;
        int32_t best_r = -1, best_c = -1;
        for (uint32_t k = 0u; k < 8u; ++k) {
            int32_t nr = r + dr[k], nc = c + dc[k];
            if (nr < 0 || nc < 0 || nr >= n || nc >= n || board[(size_t)nr * (size_t)n + (size_t)nc] != 0u) continue;
            uint32_t d = knight_degree_table(board, n, nr, nc), sec = 0u;
            for (uint32_t m = 0u; m < 8u; ++m) {
                int32_t rr = nr + dr[m], cc = nc + dc[m];
                if (rr >= 0 && cc >= 0 && rr < n && cc < n && board[(size_t)rr * (size_t)n + (size_t)cc] == 0u)
                    sec += knight_degree_table(board, n, rr, cc);
            }
            if (d < best_deg || (d == best_deg && sec < best_sec)) {
                best_deg = d; best_sec = sec; best_r = nr; best_c = nc;
            }
        }
        if (best_r < 0) break;
        r = best_r; c = best_c;
        board[(size_t)r * (size_t)n + (size_t)c] = (uint8_t)(++step);
    }
    return step;
}

static uint32_t knight_tour_bitboard_8x8(int32_t sr, int32_t sc) {
    static const int32_t dr[8] = {-2, -2, -1, -1, 1, 1, 2, 2};
    static const int32_t dc[8] = {-1, 1, -2, 2, -2, 2, -1, 1};
    int32_t r = sr, c = sc;
    uint64_t visited = (uint64_t)1u << (uint32_t)(r * 8 + c);
    uint32_t step = 1u;
    while (step < 64u) {
        uint32_t best_deg = 9u;
        int32_t best_r = -1, best_c = -1;
        for (uint32_t k = 0u; k < 8u; ++k) {
            int32_t nr = r + dr[k], nc = c + dc[k];
            if (nr < 0 || nc < 0 || nr >= 8 || nc >= 8) continue;
            uint32_t sq = (uint32_t)(nr * 8 + nc);
            if (((visited >> sq) & 1u) != 0u) continue;
            uint32_t d = knight_degree_bitboard(visited, nr, nc);
            if (d < best_deg) { best_deg = d; best_r = nr; best_c = nc; }
        }
        if (best_r < 0) break;
        r = best_r; c = best_c;
        visited |= (uint64_t)1u << (uint32_t)(r * 8 + c);
        ++step;
    }
    return step;
}

static uint32_t knight_tour_is_closed(const uint8_t *board, int32_t n) {
    int32_t r1 = -1, c1 = -1, r_end = -1, c_end = -1;
    uint8_t target = (uint8_t)(n * n);
    for (int32_t r = 0; r < n; ++r) {
        for (int32_t c = 0; c < n; ++c) {
            uint8_t v = board[(size_t)r * (size_t)n + (size_t)c];
            if (v == 1u) { r1 = r; c1 = c; }
            if (v == target) { r_end = r; c_end = c; }
        }
    }
    if (r1 < 0 || r_end < 0) return 0u;
    int32_t dr = r1 > r_end ? (r1 - r_end) : (r_end - r1);
    int32_t dc = c1 > c_end ? (c1 - c_end) : (c_end - c1);
    return (uint32_t)((dr == 1 && dc == 2) || (dr == 2 && dc == 1));
}

static uint32_t knight_tour_backtrack_small(uint8_t *board, int32_t n, int32_t r, int32_t c,
                                            uint32_t step, uint32_t *budget) {
    static const int32_t dr[8] = {-2, -2, -1, -1, 1, 1, 2, 2};
    static const int32_t dc[8] = {-1, 1, -2, 2, -2, 2, -1, 1};
    if (step == (uint32_t)(n * n)) return 1u;
    if (*budget == 0u) return 0u;
    --(*budget);
    for (uint32_t k = 0u; k < 8u; ++k) {
        int32_t nr = r + dr[k], nc = c + dc[k];
        if (nr < 0 || nc < 0 || nr >= n || nc >= n) continue;
        size_t idx = (size_t)nr * (size_t)n + (size_t)nc;
        if (board[idx] != 0u) continue;
        board[idx] = (uint8_t)(step + 1u);
        if (knight_tour_backtrack_small(board, n, nr, nc, step + 1u, budget)) return 1u;
        board[idx] = 0u;
    }
    return 0u;
}

int main(int argc, char **argv) {
    uint32_t seed = (argc > 0 && argv[0] != NULL) ? (uint32_t)(unsigned char)argv[0][0] : 4u;
    seed ^= (uint32_t)argc * 7u;
    int32_t sr = (int32_t)(seed % 8u);
    int32_t sc = (int32_t)((seed / 3u) % 8u);
    uint8_t board[64] = {0}, small[25] = {0};
    uint32_t acc = 0u;
    acc += knight_tour_first_tie(board, 8, sr, sc);
    acc += knight_tour_is_closed(board, 8) * 19u;
    acc += knight_tour_last_tie(board, 8, sr, sc);
    acc += knight_tour_center_tie(board, 8, sr, sc);
    acc += knight_tour_manhattan_tie(board, 8, sr, sc);
    acc += knight_tour_secondary_degree(board, 6, sr % 6, sc % 6);
    acc += knight_tour_bitboard_8x8(sr, sc);
    small[0] = 1u;
    uint32_t budget = 2000u;
    acc += knight_tour_backtrack_small(small, 5, 0, 0, 1u, &budget) * 7u;
    uint32_t arg_bit = (argc > 0 && argv[0] != NULL && argv[0][0] == 0) ? 1u : 0u;
    return (int)((acc ^ arg_bit) & 0x7fu);
}
