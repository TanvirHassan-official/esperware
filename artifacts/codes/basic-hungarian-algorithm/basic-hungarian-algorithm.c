#include <stddef.h>
#include <stdint.h>

/* Variants contrast potential updates, slack reduction, padding, and cost polarity. */

static int64_t hungarian_row_reduce_lower_bound(int64_t *cost, uint32_t n) {
    int64_t bound = 0;
    for (uint32_t r = 0u; r < n; ++r) {
        int64_t mn = cost[(size_t)r * n];
        for (uint32_t c = 1u; c < n; ++c) {
            int64_t v = cost[(size_t)r * n + c];
            if (v < mn) mn = v;
        }
        for (uint32_t c = 0u; c < n; ++c) cost[(size_t)r * n + c] -= mn;
        bound += mn;
    }
    return bound;
}

static int64_t hungarian_col_reduce_lower_bound(int64_t *cost, uint32_t n) {
    int64_t bound = hungarian_row_reduce_lower_bound(cost, n);
    for (uint32_t c = 0u; c < n; ++c) {
        int64_t mn = cost[c];
        for (uint32_t r = 1u; r < n; ++r) {
            int64_t v = cost[(size_t)r * n + c];
            if (v < mn) mn = v;
        }
        for (uint32_t r = 0u; r < n; ++r) cost[(size_t)r * n + c] -= mn;
        bound += mn;
    }
    return bound;
}

static uint32_t hungarian_slack_step(uint32_t n, const int64_t *minv, const uint8_t *used,
                                     int64_t *out_delta) {
    int64_t delta = INT64_MAX / 8;
    uint32_t next_j = 0u;
    for (uint32_t j = 1u; j <= n; ++j) {
        if (used[j] == 0u && minv[j] < delta) {
            delta = minv[j];
            next_j = j;
        }
    }
    *out_delta = delta;
    return next_j;
}

static void hungarian_potential_update(uint32_t n, int64_t delta, const uint8_t *used,
                                       const uint32_t *match, int64_t *u, int64_t *v,
                                       int64_t *minv) {
    for (uint32_t j = 0u; j <= n; ++j) {
        if (used[j] != 0u) {
            u[match[j]] += delta;
            v[j] -= delta;
        } else {
            minv[j] -= delta;
        }
    }
}

static void hungarian_augment_chain(uint32_t j0, const uint32_t *way, uint32_t *match) {
    do {
        uint32_t j1 = way[j0];
        match[j0] = match[j1];
        j0 = j1;
    } while (j0 != 0u);
}

static int64_t hungarian_min_square_branch(const int64_t *cost, uint32_t n, uint32_t *out_col) {
    int64_t u[33] = {0}, v[33] = {0};
    uint32_t match[33] = {0}, way[33] = {0};
    for (uint32_t i = 1u; i <= n; ++i) {
        int64_t minv[33];
        uint8_t used[33] = {0};
        for (uint32_t j = 0u; j <= n; ++j) minv[j] = INT64_MAX / 8;
        match[0] = i;
        uint32_t j0 = 0u;
        do {
            used[j0] = 1u;
            uint32_t i0 = match[j0];
            int64_t delta = INT64_MAX / 8;
            uint32_t j1 = 0u;
            for (uint32_t j = 1u; j <= n; ++j) {
                if (used[j] != 0u) continue;
                int64_t cur = cost[(size_t)(i0 - 1u) * n + (j - 1u)] - u[i0] - v[j];
                if (cur < minv[j]) { minv[j] = cur; way[j] = j0; }
                if (minv[j] < delta) { delta = minv[j]; j1 = j; }
            }
            hungarian_potential_update(n, delta, used, match, u, v, minv);
            j0 = j1;
        } while (match[j0] != 0u);
        hungarian_augment_chain(j0, way, match);
    }
    for (uint32_t j = 1u; j <= n; ++j) out_col[match[j] - 1u] = j - 1u;
    return -v[0];
}

static int64_t hungarian_min_square_branchless(const int64_t *cost, uint32_t n, uint32_t *out_col) {
    int64_t u[33] = {0}, v[33] = {0};
    uint32_t match[33] = {0}, way[33] = {0};
    for (uint32_t i = 1u; i <= n; ++i) {
        int64_t minv[33];
        uint8_t used[33] = {0};
        for (uint32_t j = 0u; j <= n; ++j) minv[j] = INT64_MAX / 8;
        match[0] = i;
        uint32_t j0 = 0u;
        do {
            used[j0] = 1u;
            uint32_t i0 = match[j0];
            for (uint32_t j = 1u; j <= n; ++j) {
                int64_t cur = cost[(size_t)(i0 - 1u) * n + (j - 1u)] - u[i0] - v[j];
                int64_t take = (used[j] == 0u && cur < minv[j]) ? 1 : 0;
                minv[j] += take * (cur - minv[j]);
                way[j] += (uint32_t)take * (j0 - way[j]);
            }
            int64_t delta = 0;
            uint32_t j1 = hungarian_slack_step(n, minv, used, &delta);
            hungarian_potential_update(n, delta, used, match, u, v, minv);
            j0 = j1;
        } while (match[j0] != 0u);
        hungarian_augment_chain(j0, way, match);
    }
    for (uint32_t j = 1u; j <= n; ++j) out_col[match[j] - 1u] = j - 1u;
    return -v[0];
}

static int64_t hungarian_max_square_negated(const int64_t *cost, uint32_t n, uint32_t *out_col) {
    int64_t neg[1024];
    for (uint32_t k = 0u; k < n * n; ++k) neg[k] = -cost[k];
    return -hungarian_min_square_branch(neg, n, out_col);
}

static int64_t hungarian_max_square_shifted(const int64_t *cost, uint32_t n, uint32_t *out_col) {
    int64_t mx = cost[0];
    for (uint32_t k = 1u; k < n * n; ++k) {
        if (cost[k] > mx) mx = cost[k];
    }
    int64_t shifted[1024];
    for (uint32_t k = 0u; k < n * n; ++k) shifted[k] = mx - cost[k];
    int64_t deficit = hungarian_min_square_branch(shifted, n, out_col);
    return mx * (int64_t)n - deficit;
}

static int64_t hungarian_min_rect_pad_zero(const int64_t *cost, uint32_t rows, uint32_t cols,
                                           uint32_t *out_col) {
    uint32_t n = rows > cols ? rows : cols;
    int64_t padded[1024] = {0};
    uint32_t col_map[32] = {0};
    for (uint32_t r = 0u; r < rows; ++r) {
        for (uint32_t c = 0u; c < cols; ++c) {
            padded[(size_t)r * n + c] = cost[(size_t)r * cols + c];
        }
    }
    int64_t total = hungarian_min_square_branch(padded, n, col_map);
    for (uint32_t r = 0u; r < rows; ++r) out_col[r] = col_map[r];
    return total;
}

static int64_t hungarian_min_rect_pad_sentinel(const int64_t *cost, uint32_t rows, uint32_t cols,
                                               uint32_t *out_col) {
    uint32_t n = rows > cols ? rows : cols;
    int64_t mx = 0;
    for (uint32_t k = 0u; k < rows * cols; ++k) {
        if (cost[k] > mx) mx = cost[k];
    }
    int64_t sentinel = mx + 100;
    int64_t padded[1024];
    uint32_t col_map[32] = {0};
    for (uint32_t r = 0u; r < n; ++r) {
        for (uint32_t c = 0u; c < n; ++c) {
            padded[(size_t)r * n + c] = (r < rows && c < cols) ? cost[(size_t)r * cols + c] : sentinel;
        }
    }
    (void)hungarian_min_square_branch(padded, n, col_map);
    int64_t total = 0;
    for (uint32_t r = 0u; r < rows; ++r) {
        out_col[r] = col_map[r];
        if (col_map[r] < cols) total += cost[(size_t)r * cols + col_map[r]];
    }
    return total;
}

static int64_t hungarian_assignment_cost(const int64_t *cost, uint32_t n, const uint32_t *assign) {
    uint8_t seen[32] = {0};
    int64_t sum = 0;
    for (uint32_t r = 0u; r < n; ++r) {
        uint32_t c = assign[r];
        if (c >= n || seen[c] != 0u) return INT64_MIN;
        seen[c] = 1u;
        sum += cost[(size_t)r * n + c];
    }
    return sum;
}

int main(int argc, char **argv) {
    uint32_t seed = (argc > 0 && argv[0] != NULL) ? (uint32_t)(unsigned char)argv[0][0] : 3u;
    seed ^= (uint32_t)argc * 13u;
    enum { N = 8u, R = 5u };
    int64_t mat[N * N], scratch[N * N], rect[R * N];
    uint32_t assign[N];
    for (uint32_t r = 0u; r < N; ++r) {
        for (uint32_t c = 0u; c < N; ++c) {
            int64_t w = (int64_t)((r * 23u + c * 41u + seed * 7u) % 97u);
            mat[(size_t)r * N + c] = w;
            scratch[(size_t)r * N + c] = w;
            if (r < R) rect[(size_t)r * N + c] = w;
        }
    }
    int64_t acc = hungarian_col_reduce_lower_bound(scratch, N);
    acc += hungarian_min_square_branch(mat, N, assign);
    acc += hungarian_assignment_cost(mat, N, assign);
    acc += hungarian_min_square_branchless(mat, N, assign);
    acc += hungarian_max_square_negated(mat, N, assign);
    acc += hungarian_max_square_shifted(mat, N, assign);
    acc += hungarian_min_rect_pad_zero(rect, R, N, assign);
    acc += hungarian_min_rect_pad_sentinel(rect, R, N, assign);
    uint64_t out = (uint64_t)acc ^ ((argc > 0 && argv[0] != NULL && argv[0][0] == 0) ? 1u : 0u);
    return (int)(out & 0x7fu);
}
