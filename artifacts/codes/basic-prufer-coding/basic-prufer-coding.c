#include <stddef.h>
#include <stdint.h>

/* Variants contrast linear scan, min-heap, pointer-chasing O(n), degree array, validation, and parent-based Prufer coding. */

static uint32_t prufer_build_degrees(const uint32_t *u, const uint32_t *v, size_t n, uint32_t *deg) {
    for (size_t i = 0u; i < n; ++i) {
        deg[i] = 0u;
    }
    for (size_t i = 0u; i + 1u < n; ++i) {
        deg[u[i]] += 1u;
        deg[v[i]] += 1u;
    }
    uint32_t leaves = 0u;
    for (size_t i = 0u; i < n; ++i) {
        leaves += (deg[i] == 1u) ? 1u : 0u;
    }
    return leaves;
}

static void min_heap_push(uint32_t *heap, size_t *sz, uint32_t val) {
    size_t i = (*sz)++;
    heap[i] = val;
    while (i > 0u) {
        size_t p = (i - 1u) >> 1u;
        if (heap[p] <= heap[i]) {
            break;
        }
        uint32_t tmp = heap[p];
        heap[p] = heap[i];
        heap[i] = tmp;
        i = p;
    }
}

static uint32_t min_heap_pop(uint32_t *heap, size_t *sz) {
    uint32_t res = heap[0];
    heap[0] = heap[--(*sz)];
    size_t i = 0u;
    while ((i << 1u) + 1u < *sz) {
        size_t l = (i << 1u) + 1u;
        size_t r = l + 1u;
        size_t m = (r < *sz && heap[r] < heap[l]) ? r : l;
        if (heap[i] <= heap[m]) {
            break;
        }
        uint32_t tmp = heap[i];
        heap[i] = heap[m];
        heap[m] = tmp;
        i = m;
    }
    return res;
}

static uint32_t prufer_encode_linear_scan(const uint32_t *u, const uint32_t *v, size_t n, uint32_t *code, uint32_t *deg) {
    prufer_build_degrees(u, v, n, deg);
    uint32_t sum = 0u;
    for (size_t step = 0u; step + 2u < n; ++step) {
        uint32_t leaf = 0u;
        while (leaf < n && deg[leaf] != 1u) {
            leaf += 1u;
        }
        uint32_t nbr = 0u;
        for (size_t e = 0u; e + 1u < n; ++e) {
            if (u[e] == leaf && deg[v[e]] > 0u) {
                nbr = v[e];
                break;
            }
            if (v[e] == leaf && deg[u[e]] > 0u) {
                nbr = u[e];
                break;
            }
        }
        deg[leaf] = 0u;
        deg[nbr] -= 1u;
        code[step] = nbr;
        sum += nbr;
    }
    return sum;
}

static uint32_t prufer_encode_min_heap(const uint32_t *adj, const uint32_t *off, size_t n, uint32_t *code, uint32_t *deg, uint32_t *heap) {
    size_t hsz = 0u;
    for (size_t i = 0u; i < n; ++i) {
        deg[i] = off[i + 1u] - off[i];
        if (deg[i] == 1u) {
            min_heap_push(heap, &hsz, (uint32_t)i);
        }
    }
    uint32_t sum = 0u;
    for (size_t step = 0u; step + 2u < n; ++step) {
        uint32_t leaf = min_heap_pop(heap, &hsz);
        deg[leaf] = 0u;
        for (uint32_t k = off[leaf]; k < off[leaf + 1u]; ++k) {
            uint32_t nbr = adj[k];
            if (deg[nbr] > 0u) {
                deg[nbr] -= 1u;
                code[step] = nbr;
                sum += nbr;
                if (deg[nbr] == 1u) {
                    min_heap_push(heap, &hsz, nbr);
                }
                break;
            }
        }
    }
    return sum;
}

static uint32_t prufer_encode_pointer_linear(const uint32_t *parent, size_t n, uint32_t *code, uint32_t *deg) {
    for (size_t i = 0u; i < n; ++i) {
        deg[i] = 1u;
    }
    for (size_t i = 0u; i + 1u < n; ++i) {
        deg[parent[i]] += 1u;
    }
    uint32_t ptr = 0u;
    while (ptr < n && deg[ptr] != 1u) {
        ptr += 1u;
    }
    uint32_t leaf = ptr;
    uint32_t sum = 0u;
    for (size_t step = 0u; step + 2u < n; ++step) {
        uint32_t next = parent[leaf];
        code[step] = next;
        sum += next;
        deg[next] -= 1u;
        if (deg[next] == 1u && next < ptr) {
            leaf = next;
        } else {
            ptr += 1u;
            while (ptr < n && deg[ptr] != 1u) {
                ptr += 1u;
            }
            leaf = ptr;
        }
    }
    return sum;
}

static uint32_t prufer_encode_parent_only(const uint32_t *parent, size_t n, uint32_t *code, uint32_t *deg) {
    for (size_t i = 0u; i < n; ++i) {
        deg[i] = 1u;
    }
    for (size_t i = 0u; i + 1u < n; ++i) {
        deg[parent[i]] += 1u;
    }
    uint32_t sum = 0u;
    for (size_t step = 0u; step + 2u < n; ++step) {
        uint32_t leaf = 0u;
        while (leaf < n && deg[leaf] != 1u) {
            leaf += 1u;
        }
        uint32_t p = parent[leaf];
        deg[leaf] = 0u;
        deg[p] -= 1u;
        code[step] = p;
        sum += p;
    }
    return sum;
}

static uint32_t prufer_decode_degree_counts(const uint32_t *code, size_t n, uint32_t *deg) {
    for (size_t i = 0u; i < n; ++i) {
        deg[i] = 1u;
    }
    for (size_t i = 0u; i + 2u < n; ++i) {
        deg[code[i]] += 1u;
    }
    uint32_t max_d = 0u;
    for (size_t i = 0u; i < n; ++i) {
        if (deg[i] > max_d) {
            max_d = deg[i];
        }
    }
    return max_d;
}

static uint32_t prufer_decode_linear_scan(const uint32_t *code, size_t n, uint32_t *out_u, uint32_t *out_v, uint32_t *deg) {
    prufer_decode_degree_counts(code, n, deg);
    size_t e = 0u;
    for (size_t i = 0u; i + 2u < n; ++i) {
        uint32_t leaf = 0u;
        while (leaf < n && deg[leaf] != 1u) {
            leaf += 1u;
        }
        out_u[e] = leaf;
        out_v[e] = code[i];
        e += 1u;
        deg[leaf] -= 1u;
        deg[code[i]] -= 1u;
    }
    uint32_t first = (uint32_t)n;
    uint32_t second = (uint32_t)n;
    for (uint32_t i = 0u; i < n; ++i) {
        if (deg[i] == 1u) {
            if (first == n) {
                first = i;
            } else {
                second = i;
            }
        }
    }
    out_u[e] = first;
    out_v[e] = second;
    return first + second;
}

static uint32_t prufer_decode_min_heap(const uint32_t *code, size_t n, uint32_t *out_u, uint32_t *out_v, uint32_t *deg, uint32_t *heap) {
    prufer_decode_degree_counts(code, n, deg);
    size_t hsz = 0u;
    for (uint32_t i = 0u; i < n; ++i) {
        if (deg[i] == 1u) {
            min_heap_push(heap, &hsz, i);
        }
    }
    size_t e = 0u;
    for (size_t i = 0u; i + 2u < n; ++i) {
        uint32_t leaf = min_heap_pop(heap, &hsz);
        out_u[e] = leaf;
        out_v[e] = code[i];
        e += 1u;
        deg[leaf] -= 1u;
        deg[code[i]] -= 1u;
        if (deg[code[i]] == 1u) {
            min_heap_push(heap, &hsz, code[i]);
        }
    }
    uint32_t a = min_heap_pop(heap, &hsz);
    uint32_t b = min_heap_pop(heap, &hsz);
    out_u[e] = a;
    out_v[e] = b;
    return a + b;
}

static uint32_t prufer_decode_pointer_linear(const uint32_t *code, size_t n, uint32_t *out_u, uint32_t *out_v, uint32_t *deg) {
    prufer_decode_degree_counts(code, n, deg);
    uint32_t ptr = 0u;
    while (ptr < n && deg[ptr] != 1u) {
        ptr += 1u;
    }
    uint32_t leaf = ptr;
    size_t e = 0u;
    for (size_t i = 0u; i + 2u < n; ++i) {
        uint32_t v = code[i];
        out_u[e] = leaf;
        out_v[e] = v;
        e += 1u;
        deg[v] -= 1u;
        if (deg[v] == 1u && v < ptr) {
            leaf = v;
        } else {
            ptr += 1u;
            while (ptr < n && deg[ptr] != 1u) {
                ptr += 1u;
            }
            leaf = ptr;
        }
    }
    out_u[e] = leaf;
    out_v[e] = (uint32_t)(n - 1u);
    return leaf + (uint32_t)(n - 1u);
}

static uint32_t prufer_validate_code(const uint32_t *code, size_t n) {
    if (n < 2u) {
        return 0u;
    }
    for (size_t i = 0u; i + 2u < n; ++i) {
        if (code[i] >= n) {
            return 0u;
        }
    }
    return 1u;
}

static uint32_t prufer_parent_from_csr(const uint32_t *adj, const uint32_t *off, size_t n, uint32_t root, uint32_t *parent, uint32_t *stack) {
    for (size_t i = 0u; i < n; ++i) {
        parent[i] = (uint32_t)n;
    }
    size_t top = 0u;
    parent[root] = root;
    stack[top++] = root;
    uint32_t sum = 0u;
    while (top > 0u) {
        uint32_t u = stack[--top];
        for (uint32_t k = off[u]; k < off[u + 1u]; ++k) {
            uint32_t v = adj[k];
            if (parent[v] == n) {
                parent[v] = u;
                sum += u;
                stack[top++] = v;
            }
        }
    }
    return sum;
}

static uint32_t prufer_edge_hash_check(const uint32_t *u, const uint32_t *v, size_t n) {
    uint32_t h = 0u;
    for (size_t i = 0u; i + 1u < n; ++i) {
        uint32_t a = (u[i] < v[i]) ? u[i] : v[i];
        uint32_t b = (u[i] < v[i]) ? v[i] : u[i];
        h ^= (a * 31u + b * 17u + 7u);
    }
    return h;
}

int main(int argc, char **argv) {
    enum { N = 16 };
    uint32_t seed = (uint32_t)argc;
    uint32_t first_ch = (argc > 0 && argv != NULL && argv[0] != NULL) ? (uint32_t)(unsigned char)argv[0][0] : 0u;
    uint32_t u[N - 1], v[N - 1], out_u[N - 1], out_v[N - 1];
    uint32_t code[N - 2], deg[N], heap[N], parent[N], stack[N];
    uint32_t off[N + 1], adj[2 * (N - 1)], cursor[N];

    for (uint32_t i = 0u; i < N - 1u; ++i) {
        u[i] = i;
        v[i] = (i + 1u < N) ? (i + 1u + ((i + seed + first_ch) % (N - 1u - i))) : (N - 1u);
        if (v[i] >= N) {
            v[i] = N - 1u;
        }
    }
    prufer_build_degrees(u, v, N, deg);
    off[0] = 0u;
    for (size_t i = 0u; i < N; ++i) {
        cursor[i] = off[i];
        off[i + 1u] = off[i] + deg[i];
    }
    for (size_t i = 0u; i + 1u < N; ++i) {
        adj[cursor[u[i]]++] = v[i];
        adj[cursor[v[i]]++] = u[i];
    }

    uint32_t acc = 0u;
    acc += prufer_parent_from_csr(adj, off, N, N - 1u, parent, stack);
    acc += prufer_encode_linear_scan(u, v, N, code, deg);
    acc += prufer_encode_min_heap(adj, off, N, code, deg, heap);
    acc += prufer_encode_pointer_linear(parent, N, code, deg);
    acc += prufer_encode_parent_only(parent, N, code, deg);
    acc += prufer_validate_code(code, N);
    acc += prufer_decode_degree_counts(code, N, deg);
    acc += prufer_decode_linear_scan(code, N, out_u, out_v, deg);
    acc += prufer_decode_min_heap(code, N, out_u, out_v, deg, heap);
    acc += prufer_decode_pointer_linear(code, N, out_u, out_v, deg);
    acc += prufer_edge_hash_check(u, v, N);
    acc += prufer_edge_hash_check(out_u, out_v, N);
    acc += (first_ch == 0u) ? 1u : 0u;

    return (int)(acc & 0x7fu);
}
