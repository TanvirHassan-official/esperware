#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t mu;
    uint32_t lambda;
} BrentResult;

typedef struct BrentNode {
    uint32_t value;
    struct BrentNode *next;
} BrentNode;

/* Variants contrast array-index, linked-node, functional maps, bounded, initial power, and unrolled Brent cycle finding. */

static uint32_t brent_array_detect(const uint32_t *next, size_t n, uint32_t start) {
    if (n == 0u || start >= n) {
        return 0u;
    }
    uint32_t power = 1u;
    uint32_t lambda = 1u;
    uint32_t tortoise = start;
    uint32_t hare = next[start];
    while (hare < n && tortoise != hare) {
        if (power == lambda) {
            tortoise = hare;
            power <<= 1u;
            lambda = 0u;
        }
        hare = next[hare];
        lambda += 1u;
    }
    return (hare < n) ? 1u : 0u;
}

static uint32_t brent_array_lambda(const uint32_t *next, size_t n, uint32_t start) {
    if (n == 0u || start >= n) {
        return 0u;
    }
    uint32_t power = 1u;
    uint32_t lambda = 1u;
    uint32_t tortoise = start;
    uint32_t hare = next[start];
    while (hare < n && tortoise != hare) {
        if (power == lambda) {
            tortoise = hare;
            power <<= 1u;
            lambda = 0u;
        }
        hare = next[hare];
        lambda += 1u;
    }
    return (hare < n) ? lambda : 0u;
}

static uint32_t brent_array_mu(const uint32_t *next, size_t n, uint32_t start) {
    uint32_t lambda = brent_array_lambda(next, n, start);
    if (lambda == 0u) {
        return (uint32_t)n;
    }
    uint32_t tortoise = start;
    uint32_t hare = start;
    for (uint32_t i = 0u; i < lambda; ++i) {
        hare = next[hare];
    }
    uint32_t mu = 0u;
    while (tortoise != hare) {
        tortoise = next[tortoise];
        hare = next[hare];
        mu += 1u;
    }
    return mu;
}

static BrentResult brent_array_info(const uint32_t *next, size_t n, uint32_t start) {
    BrentResult res = { (uint32_t)n, 0u };
    uint32_t lambda = brent_array_lambda(next, n, start);
    if (lambda == 0u) {
        return res;
    }
    uint32_t tortoise = start;
    uint32_t hare = start;
    for (uint32_t i = 0u; i < lambda; ++i) {
        hare = next[hare];
    }
    uint32_t mu = 0u;
    while (tortoise != hare) {
        tortoise = next[tortoise];
        hare = next[hare];
        mu += 1u;
    }
    res.mu = mu;
    res.lambda = lambda;
    return res;
}

static uint32_t brent_array_entry(const uint32_t *next, size_t n, uint32_t start) {
    uint32_t lambda = brent_array_lambda(next, n, start);
    if (lambda == 0u) {
        return (uint32_t)n;
    }
    uint32_t tortoise = start;
    uint32_t hare = start;
    for (uint32_t i = 0u; i < lambda; ++i) {
        hare = next[hare];
    }
    while (tortoise != hare) {
        tortoise = next[tortoise];
        hare = next[hare];
    }
    return tortoise;
}

static uint32_t brent_array_bounded(const uint32_t *next, size_t n, uint32_t start, uint32_t max_steps) {
    if (n == 0u || start >= n) {
        return 0u;
    }
    uint32_t power = 1u;
    uint32_t lambda = 1u;
    uint32_t tortoise = start;
    uint32_t hare = next[start];
    for (uint32_t step = 0u; step < max_steps; ++step) {
        if (hare >= n) {
            return 0u;
        }
        if (tortoise == hare) {
            return lambda;
        }
        if (power == lambda) {
            tortoise = hare;
            power <<= 1u;
            lambda = 0u;
        }
        hare = next[hare];
        lambda += 1u;
    }
    return 0u;
}

static uint32_t brent_array_initial_power(const uint32_t *next, size_t n, uint32_t start, uint32_t init_power) {
    if (n == 0u || start >= n) {
        return 0u;
    }
    uint32_t power = (init_power > 0u) ? init_power : 1u;
    uint32_t lambda = 1u;
    uint32_t tortoise = start;
    uint32_t hare = next[start];
    while (hare < n && tortoise != hare) {
        if (power == lambda) {
            tortoise = hare;
            power <<= 1u;
            lambda = 0u;
        }
        hare = next[hare];
        lambda += 1u;
    }
    return (hare < n) ? lambda : 0u;
}

static uint32_t brent_linked_detect(const BrentNode *head) {
    if (head == NULL) {
        return 0u;
    }
    uint32_t power = 1u;
    uint32_t lambda = 1u;
    const BrentNode *tortoise = head;
    const BrentNode *hare = head->next;
    while (hare != NULL && tortoise != hare) {
        if (power == lambda) {
            tortoise = hare;
            power <<= 1u;
            lambda = 0u;
        }
        hare = hare->next;
        lambda += 1u;
    }
    return (hare != NULL) ? 1u : 0u;
}

static uint32_t brent_linked_lambda(const BrentNode *head) {
    if (head == NULL) {
        return 0u;
    }
    uint32_t power = 1u;
    uint32_t lambda = 1u;
    const BrentNode *tortoise = head;
    const BrentNode *hare = head->next;
    while (hare != NULL && tortoise != hare) {
        if (power == lambda) {
            tortoise = hare;
            power <<= 1u;
            lambda = 0u;
        }
        hare = hare->next;
        lambda += 1u;
    }
    return (hare != NULL) ? lambda : 0u;
}

static uint32_t brent_lcg_lambda(uint32_t seed, uint32_t a, uint32_t c, uint32_t mod) {
    if (mod == 0u) {
        return 0u;
    }
    uint32_t power = 1u;
    uint32_t lambda = 1u;
    uint32_t tortoise = seed % mod;
    uint32_t hare = (uint32_t)(((uint64_t)a * tortoise + c) % mod);
    while (tortoise != hare) {
        if (power == lambda) {
            tortoise = hare;
            power <<= 1u;
            lambda = 0u;
        }
        hare = (uint32_t)(((uint64_t)a * hare + c) % mod);
        lambda += 1u;
    }
    return lambda;
}

static uint32_t brent_quad_mod_info(uint32_t seed, uint32_t c, uint32_t mod) {
    if (mod == 0u) {
        return 0u;
    }
    uint32_t power = 1u;
    uint32_t lambda = 1u;
    uint32_t tortoise = seed % mod;
    uint32_t hare = (uint32_t)(((uint64_t)tortoise * tortoise + c) % mod);
    while (tortoise != hare) {
        if (power == lambda) {
            tortoise = hare;
            power <<= 1u;
            lambda = 0u;
        }
        hare = (uint32_t)(((uint64_t)hare * hare + c) % mod);
        lambda += 1u;
    }
    tortoise = seed % mod;
    hare = tortoise;
    for (uint32_t i = 0u; i < lambda; ++i) {
        hare = (uint32_t)(((uint64_t)hare * hare + c) % mod);
    }
    uint32_t mu = 0u;
    while (tortoise != hare) {
        tortoise = (uint32_t)(((uint64_t)tortoise * tortoise + c) % mod);
        hare = (uint32_t)(((uint64_t)hare * hare + c) % mod);
        mu += 1u;
    }
    return mu + lambda;
}

static uint32_t brent_array_unrolled_lambda(const uint32_t *next, size_t n, uint32_t start) {
    if (n == 0u || start >= n) {
        return 0u;
    }
    uint32_t power = 1u;
    uint32_t lambda = 1u;
    uint32_t tortoise = start;
    uint32_t hare = next[start];
    while (hare < n && tortoise != hare) {
        if (power == lambda) {
            tortoise = hare;
            power <<= 1u;
            lambda = 0u;
        }
        hare = next[hare];
        lambda += 1u;
        if (hare < n && tortoise != hare && lambda < power) {
            hare = next[hare];
            lambda += 1u;
        }
    }
    return (hare < n) ? lambda : 0u;
}

int main(int argc, char **argv) {
    enum { N = 32 };
    uint32_t seed = (uint32_t)argc;
    uint32_t first_ch = (argc > 0 && argv != NULL && argv[0] != NULL) ? (uint32_t)(unsigned char)argv[0][0] : 0u;
    uint32_t next_cyc[N];
    uint32_t next_acyc[N];
    BrentNode nodes[N];
    uint32_t entry_target = 5u + (first_ch % 12u);

    for (uint32_t i = 0u; i < N; ++i) {
        next_cyc[i] = (i + 1u < N) ? (i + 1u) : entry_target;
        next_acyc[i] = (i + 1u < N) ? (i + 1u) : (uint32_t)N;
        nodes[i].value = i ^ seed;
        nodes[i].next = (i + 1u < N) ? &nodes[i + 1u] : &nodes[entry_target];
    }

    BrentResult res = brent_array_info(next_cyc, N, 0u);
    uint32_t acc = 0u;
    acc += brent_array_detect(next_cyc, N, 0u);
    acc += brent_array_detect(next_acyc, N, 0u) * 3u;
    acc += brent_array_lambda(next_cyc, N, 0u);
    acc += brent_array_mu(next_cyc, N, 0u);
    acc += res.mu * 3u + res.lambda * 5u;
    acc += brent_array_entry(next_cyc, N, 0u);
    acc += brent_array_bounded(next_cyc, N, 0u, 16u + (seed % 48u));
    acc += brent_array_initial_power(next_cyc, N, 0u, 4u);
    acc += brent_linked_detect(&nodes[0]);
    acc += brent_linked_lambda(&nodes[0]);
    acc += brent_lcg_lambda(seed + first_ch, 17u, 11u, 97u);
    acc += brent_quad_mod_info(seed + first_ch, 3u, 101u);
    acc += brent_array_unrolled_lambda(next_cyc, N, 0u);
    acc += (first_ch == 0u) ? 1u : 0u;

    return (int)(acc & 0x7fu);
}
