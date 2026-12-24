#include <stddef.h>
#include <stdint.h>

/* Variants contrast Warshall loop orders, branch vs branchless, reflexive/irreflexive, bitsets, BFS/DFS, and squaring. */

static uint32_t tc_warshall_kij_branch(const uint8_t *adj, uint8_t *out, size_t n) {
    for (size_t i = 0u; i < n * n; ++i) {
        out[i] = adj[i] ? 1u : 0u;
    }
    for (size_t k = 0u; k < n; ++k) {
        for (size_t i = 0u; i < n; ++i) {
            if (out[i * n + k]) {
                for (size_t j = 0u; j < n; ++j) {
                    if (out[k * n + j]) {
                        out[i * n + j] = 1u;
                    }
                }
            }
        }
    }
    uint32_t count = 0u;
    for (size_t i = 0u; i < n * n; ++i) {
        count += out[i];
    }
    return count;
}

static uint32_t tc_warshall_kij_branchless(const uint8_t *adj, uint8_t *out, size_t n) {
    for (size_t i = 0u; i < n * n; ++i) {
        out[i] = adj[i] ? 1u : 0u;
    }
    for (size_t k = 0u; k < n; ++k) {
        for (size_t i = 0u; i < n; ++i) {
            uint8_t ik = out[i * n + k];
            for (size_t j = 0u; j < n; ++j) {
                out[i * n + j] |= (uint8_t)(ik & out[k * n + j]);
            }
        }
    }
    uint32_t count = 0u;
    for (size_t i = 0u; i < n * n; ++i) {
        count += out[i];
    }
    return count;
}

static uint32_t tc_fixedpoint_ikj(const uint8_t *adj, uint8_t *out, size_t n) {
    for (size_t i = 0u; i < n * n; ++i) {
        out[i] = adj[i] ? 1u : 0u;
    }
    uint32_t changed = 1u;
    while (changed) {
        changed = 0u;
        for (size_t i = 0u; i < n; ++i) {
            for (size_t k = 0u; k < n; ++k) {
                if (out[i * n + k]) {
                    for (size_t j = 0u; j < n; ++j) {
                        uint8_t next = (uint8_t)(out[i * n + j] | out[k * n + j]);
                        changed |= (uint32_t)(next ^ out[i * n + j]);
                        out[i * n + j] = next;
                    }
                }
            }
        }
    }
    uint32_t count = 0u;
    for (size_t i = 0u; i < n * n; ++i) {
        count += out[i];
    }
    return count;
}

static uint32_t tc_warshall_reflexive(const uint8_t *adj, uint8_t *out, size_t n) {
    for (size_t i = 0u; i < n * n; ++i) {
        out[i] = adj[i] ? 1u : 0u;
    }
    for (size_t i = 0u; i < n; ++i) {
        out[i * n + i] = 1u;
    }
    for (size_t k = 0u; k < n; ++k) {
        for (size_t i = 0u; i < n; ++i) {
            if (out[i * n + k]) {
                for (size_t j = 0u; j < n; ++j) {
                    out[i * n + j] |= out[k * n + j];
                }
            }
        }
    }
    uint32_t count = 0u;
    for (size_t i = 0u; i < n * n; ++i) {
        count += out[i];
    }
    return count;
}

static uint32_t tc_warshall_irreflexive_strict(const uint8_t *adj, uint8_t *out, size_t n) {
    for (size_t i = 0u; i < n * n; ++i) {
        out[i] = adj[i] ? 1u : 0u;
    }
    for (size_t i = 0u; i < n; ++i) {
        out[i * n + i] = 0u;
    }
    for (size_t k = 0u; k < n; ++k) {
        for (size_t i = 0u; i < n; ++i) {
            uint8_t ik = out[i * n + k];
            for (size_t j = 0u; j < n; ++j) {
                out[i * n + j] |= (uint8_t)(ik & out[k * n + j]);
            }
        }
    }
    uint32_t count = 0u;
    for (size_t i = 0u; i < n * n; ++i) {
        count += out[i];
    }
    return count;
}

static uint32_t tc_bitset32_row_or(const uint32_t *rows, uint32_t *out, size_t n) {
    for (size_t i = 0u; i < n; ++i) {
        out[i] = rows[i];
    }
    for (size_t k = 0u; k < n; ++k) {
        uint32_t bit = 1u << (uint32_t)k;
        for (size_t i = 0u; i < n; ++i) {
            if (out[i] & bit) {
                out[i] |= out[k];
            }
        }
    }
    uint32_t count = 0u;
    for (size_t i = 0u; i < n; ++i) {
        uint32_t v = out[i];
        while (v != 0u) {
            v &= v - 1u;
            count += 1u;
        }
    }
    return count;
}

static uint32_t tc_bitset64_row_or(const uint64_t *rows, uint64_t *out, size_t n) {
    for (size_t i = 0u; i < n; ++i) {
        out[i] = rows[i];
    }
    for (size_t k = 0u; k < n; ++k) {
        uint64_t bit = 1ull << (uint32_t)k;
        for (size_t i = 0u; i < n; ++i) {
            if (out[i] & bit) {
                out[i] |= out[k];
            }
        }
    }
    uint32_t count = 0u;
    for (size_t i = 0u; i < n; ++i) {
        uint64_t v = out[i];
        while (v != 0ull) {
            v &= v - 1ull;
            count += 1u;
        }
    }
    return count;
}

static uint32_t tc_bitset64_branchless(const uint64_t *rows, uint64_t *out, size_t n) {
    for (size_t i = 0u; i < n; ++i) {
        out[i] = rows[i];
    }
    for (size_t k = 0u; k < n; ++k) {
        uint64_t rk = out[k];
        for (size_t i = 0u; i < n; ++i) {
            uint64_t mask = 0ull - ((out[i] >> (uint32_t)k) & 1ull);
            out[i] |= rk & mask;
        }
    }
    uint32_t count = 0u;
    for (size_t i = 0u; i < n; ++i) {
        uint64_t v = out[i];
        while (v != 0ull) {
            v &= v - 1ull;
            count += 1u;
        }
    }
    return count;
}

static uint32_t tc_bfs_closure(const uint8_t *adj, uint8_t *out, size_t n, uint32_t *queue) {
    for (size_t i = 0u; i < n * n; ++i) {
        out[i] = 0u;
    }
    uint32_t count = 0u;
    for (size_t s = 0u; s < n; ++s) {
        size_t head = 0u;
        size_t tail = 0u;
        queue[tail++] = (uint32_t)s;
        while (head < tail) {
            uint32_t u = queue[head++];
            for (size_t v = 0u; v < n; ++v) {
                if (adj[(size_t)u * n + v] && !out[s * n + v]) {
                    out[s * n + v] = 1u;
                    queue[tail++] = (uint32_t)v;
                    count += 1u;
                }
            }
        }
    }
    return count;
}

static uint32_t tc_dfs_iter_closure(const uint8_t *adj, uint8_t *out, size_t n, uint32_t *stack) {
    for (size_t i = 0u; i < n * n; ++i) {
        out[i] = 0u;
    }
    uint32_t count = 0u;
    for (size_t s = 0u; s < n; ++s) {
        size_t top = 0u;
        stack[top++] = (uint32_t)s;
        while (top > 0u) {
            uint32_t u = stack[--top];
            for (size_t v = 0u; v < n; ++v) {
                if (adj[(size_t)u * n + v] && !out[s * n + v]) {
                    out[s * n + v] = 1u;
                    stack[top++] = (uint32_t)v;
                    count += 1u;
                }
            }
        }
    }
    return count;
}

static uint32_t tc_boolean_matmul_step(const uint8_t *a, const uint8_t *b, uint8_t *out, size_t n) {
    uint32_t count = 0u;
    for (size_t i = 0u; i < n; ++i) {
        for (size_t j = 0u; j < n; ++j) {
            uint8_t val = 0u;
            for (size_t k = 0u; k < n; ++k) {
                val |= (uint8_t)(a[i * n + k] & b[k * n + j]);
            }
            out[i * n + j] = val ? 1u : 0u;
            count += out[i * n + j];
        }
    }
    return count;
}

static uint32_t tc_repeated_squaring(const uint8_t *adj, uint8_t *out, uint8_t *tmp, size_t n) {
    for (size_t i = 0u; i < n * n; ++i) {
        out[i] = adj[i] ? 1u : 0u;
    }
    for (size_t i = 0u; i < n; ++i) {
        out[i * n + i] = 1u;
    }
    uint32_t count = 0u;
    for (size_t power = 1u; power < n; power <<= 1u) {
        count = tc_boolean_matmul_step(out, out, tmp, n);
        for (size_t i = 0u; i < n * n; ++i) {
            out[i] = tmp[i];
        }
    }
    return count;
}

int main(int argc, char **argv) {
    enum { N = 16 };
    uint32_t seed = (uint32_t)argc;
    uint32_t first_ch = (argc > 0 && argv != NULL && argv[0] != NULL) ? (uint32_t)(unsigned char)argv[0][0] : 0u;
    uint8_t adj[N * N];
    uint8_t out[N * N];
    uint8_t tmp[N * N];
    uint32_t rows32[N];
    uint32_t out32[N];
    uint64_t rows64[N];
    uint64_t out64[N];
    uint32_t work[N];

    for (size_t i = 0u; i < N; ++i) {
        rows32[i] = 0u;
        rows64[i] = 0ull;
        for (size_t j = 0u; j < N; ++j) {
            uint8_t edge = (uint8_t)(((i + 1u == j) || (((i * 5u + j * 3u + seed + first_ch) % 13u) == 0u)) ? 1u : 0u);
            adj[i * N + j] = edge;
            if (edge) {
                rows32[i] |= 1u << (uint32_t)j;
                rows64[i] |= 1ull << (uint32_t)j;
            }
        }
    }

    uint32_t acc = 0u;
    acc += tc_warshall_kij_branch(adj, out, N);
    acc += tc_warshall_kij_branchless(adj, out, N);
    acc += tc_fixedpoint_ikj(adj, out, N);
    acc += tc_warshall_reflexive(adj, out, N);
    acc += tc_warshall_irreflexive_strict(adj, out, N);
    acc += tc_bitset32_row_or(rows32, out32, N);
    acc += tc_bitset64_row_or(rows64, out64, N);
    acc += tc_bitset64_branchless(rows64, out64, N);
    acc += tc_bfs_closure(adj, out, N, work);
    acc += tc_dfs_iter_closure(adj, out, N, work);
    acc += tc_boolean_matmul_step(adj, adj, tmp, N);
    acc += tc_repeated_squaring(adj, out, tmp, N);
    acc += (first_ch == 0u) ? 1u : 0u;

    return (int)(acc & 0x7fu);
}
