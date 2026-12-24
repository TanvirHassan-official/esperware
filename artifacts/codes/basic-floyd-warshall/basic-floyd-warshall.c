#include <stddef.h>
#include <stdint.h>

/* Contrasts loop orders, branchless/double-buffered updates, paths, negative cycles, reachability, and minimax/widest. */

static int64_t fw_inplace_kij(const int64_t *init, size_t n, int64_t *dist) {
    const int64_t inf = INT64_MAX / 4;
    for (size_t i = 0; i < n * n; ++i) { dist[i] = init[i]; }
    for (size_t k = 0; k < n; ++k) {
        for (size_t i = 0; i < n; ++i) {
            for (size_t j = 0; j < n; ++j) {
                int64_t a = dist[i * n + k], b = dist[k * n + j];
                if (a < inf && b < inf && a + b < dist[i * n + j]) { dist[i * n + j] = a + b; }
            }
        }
    }
    int64_t sum = 0;
    for (size_t i = 0; i < n * n; ++i) { sum += (dist[i] < inf) ? dist[i] : 0; }
    return sum;
}

static int64_t fw_inplace_ikj(const int64_t *init, size_t n, int64_t *dist) {
    const int64_t inf = INT64_MAX / 4;
    for (size_t i = 0; i < n * n; ++i) { dist[i] = init[i]; }
    for (size_t i = 0; i < n; ++i) {
        for (size_t k = 0; k < n; ++k) {
            int64_t dik = dist[i * n + k];
            if (dik >= inf) { continue; }
            for (size_t j = 0; j < n; ++j) {
                int64_t dkj = dist[k * n + j];
                if (dkj < inf && dik + dkj < dist[i * n + j]) { dist[i * n + j] = dik + dkj; }
            }
        }
    }
    int64_t sum = 0;
    for (size_t i = 0; i < n * n; ++i) { sum += (dist[i] < inf) ? dist[i] : 0; }
    return sum;
}

static int64_t fw_inplace_kji(const int64_t *init, size_t n, int64_t *dist) {
    const int64_t inf = INT64_MAX / 4;
    for (size_t i = 0; i < n * n; ++i) { dist[i] = init[i]; }
    for (size_t k = 0; k < n; ++k) {
        for (size_t j = 0; j < n; ++j) {
            int64_t dkj = dist[k * n + j];
            if (dkj >= inf) { continue; }
            for (size_t i = 0; i < n; ++i) {
                int64_t dik = dist[i * n + k];
                if (dik < inf && dik + dkj < dist[i * n + j]) { dist[i * n + j] = dik + dkj; }
            }
        }
    }
    int64_t sum = 0;
    for (size_t i = 0; i < n * n; ++i) { sum += (dist[i] < inf) ? dist[i] : 0; }
    return sum;
}

static int64_t fw_branchless_kij(const int64_t *init, size_t n, int64_t *dist) {
    const int64_t inf = INT64_MAX / 4;
    for (size_t i = 0; i < n * n; ++i) { dist[i] = init[i]; }
    for (size_t k = 0; k < n; ++k) {
        for (size_t i = 0; i < n; ++i) {
            int64_t dik = dist[i * n + k];
            for (size_t j = 0; j < n; ++j) {
                int64_t dkj = dist[k * n + j];
                int64_t cand = (dik < inf && dkj < inf) ? (dik + dkj) : inf;
                int64_t cur = dist[i * n + j];
                uint64_t mask = 0u - (uint64_t)(cand < cur);
                dist[i * n + j] = (int64_t)(((uint64_t)cand & mask) | ((uint64_t)cur & ~mask));
            }
        }
    }
    int64_t sum = 0;
    for (size_t i = 0; i < n * n; ++i) { sum += (dist[i] < inf) ? dist[i] : 0; }
    return sum;
}

static int64_t fw_double_buffered(const int64_t *init, size_t n) {
    const int64_t inf = INT64_MAX / 4;
    int64_t buf_a[256], buf_b[256];
    int64_t *prev = buf_a, *curr = buf_b;
    for (size_t i = 0; i < n * n; ++i) { prev[i] = init[i]; }
    for (size_t k = 0; k < n; ++k) {
        for (size_t i = 0; i < n; ++i) {
            int64_t dik = prev[i * n + k];
            for (size_t j = 0; j < n; ++j) {
                int64_t cur = prev[i * n + j], dkj = prev[k * n + j];
                curr[i * n + j] = (dik < inf && dkj < inf && dik + dkj < cur) ? (dik + dkj) : cur;
            }
        }
        int64_t *tmp = prev; prev = curr; curr = tmp;
    }
    int64_t sum = 0;
    for (size_t i = 0; i < n * n; ++i) { sum += (prev[i] < inf) ? prev[i] : 0; }
    return sum;
}

static int64_t fw_sparse_skip_inf(const int64_t *init, size_t n, int64_t *dist) {
    const int64_t inf = INT64_MAX / 4;
    for (size_t i = 0; i < n * n; ++i) { dist[i] = init[i]; }
    for (size_t k = 0; k < n; ++k) {
        for (size_t i = 0; i < n; ++i) {
            int64_t dik = dist[i * n + k];
            if (dik >= inf) { continue; }
            for (size_t j = 0; j < n; ++j) {
                int64_t dkj = dist[k * n + j];
                if (dkj >= inf) { continue; }
                int64_t cand = dik + dkj;
                if (cand < dist[i * n + j]) { dist[i * n + j] = cand; }
            }
        }
    }
    int64_t sum = 0;
    for (size_t i = 0; i < n * n; ++i) { sum += (dist[i] < inf) ? dist[i] : 0; }
    return sum;
}

static uint32_t fw_parent_next_hop(const int64_t *init, size_t n, size_t src, size_t dst) {
    const int64_t inf = INT64_MAX / 4;
    int64_t dist[256];
    uint32_t next[256];
    for (size_t i = 0; i < n; ++i) {
        for (size_t j = 0; j < n; ++j) {
            dist[i * n + j] = init[i * n + j];
            next[i * n + j] = (init[i * n + j] < inf) ? (uint32_t)j : (uint32_t)n;
        }
    }
    for (size_t k = 0; k < n; ++k) {
        for (size_t i = 0; i < n; ++i) {
            for (size_t j = 0; j < n; ++j) {
                int64_t a = dist[i * n + k], b = dist[k * n + j];
                if (a < inf && b < inf && a + b < dist[i * n + j]) {
                    dist[i * n + j] = a + b; next[i * n + j] = next[i * n + k];
                }
            }
        }
    }
    uint32_t hops = 0u;
    for (size_t cur = src; cur != dst && next[cur * n + dst] < n && hops < n; cur = next[cur * n + dst]) { ++hops; }
    return hops;
}

static uint32_t fw_detect_neg_cycle(const int64_t *init, size_t n) {
    const int64_t inf = INT64_MAX / 4;
    int64_t dist[256];
    for (size_t i = 0; i < n * n; ++i) { dist[i] = init[i]; }
    for (size_t k = 0; k < n; ++k) {
        for (size_t i = 0; i < n; ++i) {
            for (size_t j = 0; j < n; ++j) {
                int64_t a = dist[i * n + k], b = dist[k * n + j];
                if (a < inf && b < inf && a + b < dist[i * n + j]) { dist[i * n + j] = a + b; }
            }
        }
    }
    for (size_t i = 0; i < n; ++i) {
        if (dist[i * n + i] < 0) { return 1u; }
    }
    return 0u;
}

static uint32_t fw_transitive_reach_bool(const int64_t *init, size_t n) {
    const int64_t inf = INT64_MAX / 4;
    uint8_t reach[256];
    for (size_t i = 0; i < n * n; ++i) { reach[i] = (uint8_t)(init[i] < inf); }
    for (size_t k = 0; k < n; ++k) {
        for (size_t i = 0; i < n; ++i) {
            if (!reach[i * n + k]) { continue; }
            for (size_t j = 0; j < n; ++j) {
                reach[i * n + j] |= reach[k * n + j];
            }
        }
    }
    uint32_t count = 0u;
    for (size_t i = 0; i < n * n; ++i) { count += reach[i]; }
    return count;
}

static uint32_t fw_transitive_reach_bitset(const int64_t *init, size_t n) {
    const int64_t inf = INT64_MAX / 4;
    uint64_t rows[64] = {0};
    for (size_t i = 0; i < n; ++i) {
        for (size_t j = 0; j < n; ++j) {
            if (init[i * n + j] < inf) { rows[i] |= (UINT64_C(1) << j); }
        }
    }
    for (size_t k = 0; k < n; ++k) {
        for (size_t i = 0; i < n; ++i) {
            if (((rows[i] >> k) & 1u) != 0u) { rows[i] |= rows[k]; }
        }
    }
    uint32_t count = 0u;
    for (size_t i = 0; i < n; ++i) {
        for (uint64_t w = rows[i]; w != 0u; w &= (w - 1u)) { ++count; }
    }
    return count;
}

static int64_t fw_minimax_bottleneck(const int64_t *init, size_t n) {
    const int64_t inf = INT64_MAX / 4;
    int64_t dist[256];
    for (size_t i = 0; i < n * n; ++i) { dist[i] = init[i]; }
    for (size_t k = 0; k < n; ++k) {
        for (size_t i = 0; i < n; ++i) {
            for (size_t j = 0; j < n; ++j) {
                int64_t a = dist[i * n + k], b = dist[k * n + j];
                int64_t bottle = (a > b) ? a : b;
                if (bottle < dist[i * n + j]) { dist[i * n + j] = bottle; }
            }
        }
    }
    int64_t sum = 0;
    for (size_t i = 0; i < n * n; ++i) { sum += (dist[i] < inf) ? dist[i] : 0; }
    return sum;
}

static int64_t fw_max_capacity_widest(const int64_t *init, size_t n) {
    const int64_t inf = INT64_MAX / 4;
    int64_t cap[256];
    for (size_t i = 0; i < n * n; ++i) { cap[i] = (init[i] < inf) ? init[i] : 0; }
    for (size_t k = 0; k < n; ++k) {
        for (size_t i = 0; i < n; ++i) {
            for (size_t j = 0; j < n; ++j) {
                int64_t a = cap[i * n + k], b = cap[k * n + j];
                int64_t narrow = (a < b) ? a : b;
                if (narrow > cap[i * n + j]) { cap[i * n + j] = narrow; }
            }
        }
    }
    int64_t sum = 0;
    for (size_t i = 0; i < n * n; ++i) { sum += cap[i]; }
    return sum;
}

int main(int argc, char **argv) {
    const size_t n = 12;
    const int64_t inf = INT64_MAX / 4;
    uint32_t seed = (uint32_t)argc + ((argc > 0 && argv[0] != NULL) ? (uint32_t)(unsigned char)argv[0][0] : 0u);
    int64_t mat[256], out[256];
    for (size_t i = 0; i < n; ++i) {
        for (size_t j = 0; j < n; ++j) {
            if (i == j) { mat[i * n + j] = 0; }
            else if ((j + n - i) % n <= 2) {
                mat[i * n + j] = (int64_t)(1u + ((seed + (uint32_t)(i * 7u + j * 3u)) % 9u));
            } else { mat[i * n + j] = inf; }
        }
    }
    uint64_t acc = 0u;
    acc ^= (uint64_t)fw_inplace_kij(mat, n, out);
    acc ^= (uint64_t)fw_inplace_ikj(mat, n, out);
    acc ^= (uint64_t)fw_inplace_kji(mat, n, out);
    acc ^= (uint64_t)fw_branchless_kij(mat, n, out);
    acc ^= (uint64_t)fw_double_buffered(mat, n);
    acc ^= (uint64_t)fw_sparse_skip_inf(mat, n, out);
    acc ^= (uint64_t)fw_parent_next_hop(mat, n, 0, 9);
    acc ^= (uint64_t)fw_detect_neg_cycle(mat, n);
    acc ^= (uint64_t)fw_transitive_reach_bool(mat, n);
    acc ^= (uint64_t)fw_transitive_reach_bitset(mat, n);
    acc ^= (uint64_t)fw_minimax_bottleneck(mat, n);
    acc ^= (uint64_t)fw_max_capacity_widest(mat, n);
    acc ^= (uint64_t)((argc > 0 && argv[0] != NULL && argv[0][0] == 0) ? 1 : 0);
    return (int)(acc & 0x7fu);
}
