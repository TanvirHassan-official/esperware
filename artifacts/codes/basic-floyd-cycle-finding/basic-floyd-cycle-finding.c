#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t mu;
    uint32_t lambda;
} CycleInfo;

typedef struct LinkNode {
    uint32_t value;
    struct LinkNode *next;
} LinkNode;

/* Variants contrast array-index, linked-node, functional LCG, bounded, mu/lambda, and unrolled Floyd cycle finding. */

static uint32_t floyd_array_detect(const uint32_t *next, size_t n, uint32_t start) {
    if (n == 0u || start >= n) {
        return 0u;
    }
    uint32_t slow = start;
    uint32_t fast = start;
    while (fast < n && next[fast] < n) {
        slow = next[slow];
        fast = next[next[fast]];
        if (slow == fast) {
            return 1u;
        }
    }
    return 0u;
}

static uint32_t floyd_array_meet(const uint32_t *next, size_t n, uint32_t start) {
    if (n == 0u || start >= n) {
        return (uint32_t)n;
    }
    uint32_t slow = start;
    uint32_t fast = start;
    while (fast < n && next[fast] < n) {
        slow = next[slow];
        fast = next[next[fast]];
        if (slow == fast) {
            return slow;
        }
    }
    return (uint32_t)n;
}

static uint32_t floyd_array_entry(const uint32_t *next, size_t n, uint32_t start) {
    uint32_t meet = floyd_array_meet(next, n, start);
    if (meet >= n) {
        return (uint32_t)n;
    }
    uint32_t ptr = start;
    while (ptr != meet) {
        ptr = next[ptr];
        meet = next[meet];
    }
    return ptr;
}

static uint32_t floyd_array_mu(const uint32_t *next, size_t n, uint32_t start) {
    uint32_t meet = floyd_array_meet(next, n, start);
    if (meet >= n) {
        return (uint32_t)n;
    }
    uint32_t ptr = start;
    uint32_t mu = 0u;
    while (ptr != meet) {
        ptr = next[ptr];
        meet = next[meet];
        mu += 1u;
    }
    return mu;
}

static uint32_t floyd_array_lambda(const uint32_t *next, size_t n, uint32_t start) {
    uint32_t meet = floyd_array_meet(next, n, start);
    if (meet >= n) {
        return 0u;
    }
    uint32_t cur = next[meet];
    uint32_t lambda = 1u;
    while (cur != meet) {
        cur = next[cur];
        lambda += 1u;
    }
    return lambda;
}

static CycleInfo floyd_array_info(const uint32_t *next, size_t n, uint32_t start) {
    CycleInfo info = { (uint32_t)n, 0u };
    uint32_t meet = floyd_array_meet(next, n, start);
    if (meet >= n) {
        return info;
    }
    uint32_t ptr = start;
    uint32_t mu = 0u;
    while (ptr != meet) {
        ptr = next[ptr];
        meet = next[meet];
        mu += 1u;
    }
    uint32_t cur = next[ptr];
    uint32_t lambda = 1u;
    while (cur != ptr) {
        cur = next[cur];
        lambda += 1u;
    }
    info.mu = mu;
    info.lambda = lambda;
    return info;
}

static uint32_t floyd_array_bounded(const uint32_t *next, size_t n, uint32_t start, uint32_t max_steps) {
    if (n == 0u || start >= n) {
        return 0u;
    }
    uint32_t slow = start;
    uint32_t fast = start;
    for (uint32_t step = 0u; step < max_steps; ++step) {
        if (fast >= n || next[fast] >= n) {
            return 0u;
        }
        slow = next[slow];
        fast = next[next[fast]];
        if (slow == fast) {
            return 1u;
        }
    }
    return 0u;
}

static uint32_t floyd_linked_detect(const LinkNode *head) {
    const LinkNode *slow = head;
    const LinkNode *fast = head;
    while (fast != NULL && fast->next != NULL) {
        slow = slow->next;
        fast = fast->next->next;
        if (slow == fast) {
            return 1u;
        }
    }
    return 0u;
}

static uint32_t floyd_linked_entry_offset(const LinkNode *head) {
    const LinkNode *slow = head;
    const LinkNode *fast = head;
    while (fast != NULL && fast->next != NULL) {
        slow = slow->next;
        fast = fast->next->next;
        if (slow == fast) {
            const LinkNode *ptr = head;
            uint32_t mu = 0u;
            while (ptr != slow) {
                ptr = ptr->next;
                slow = slow->next;
                mu += 1u;
            }
            return mu;
        }
    }
    return UINT32_MAX;
}

static uint32_t floyd_lcg_lambda(uint32_t seed, uint32_t a, uint32_t c, uint32_t mod) {
    if (mod == 0u) {
        return 0u;
    }
    uint32_t slow = (uint32_t)(((uint64_t)a * seed + c) % mod);
    uint32_t fast = (uint32_t)(((uint64_t)a * slow + c) % mod);
    while (slow != fast) {
        slow = (uint32_t)(((uint64_t)a * slow + c) % mod);
        fast = (uint32_t)(((uint64_t)a * fast + c) % mod);
        fast = (uint32_t)(((uint64_t)a * fast + c) % mod);
    }
    uint32_t lambda = 1u;
    fast = (uint32_t)(((uint64_t)a * slow + c) % mod);
    while (slow != fast) {
        fast = (uint32_t)(((uint64_t)a * fast + c) % mod);
        lambda += 1u;
    }
    return lambda;
}

static uint32_t floyd_lcg_mu_plus_lambda(uint32_t seed, uint32_t a, uint32_t c, uint32_t mod) {
    if (mod == 0u) {
        return 0u;
    }
    uint32_t slow = (uint32_t)(((uint64_t)a * seed + c) % mod);
    uint32_t fast = (uint32_t)(((uint64_t)a * slow + c) % mod);
    while (slow != fast) {
        slow = (uint32_t)(((uint64_t)a * slow + c) % mod);
        fast = (uint32_t)(((uint64_t)a * fast + c) % mod);
        fast = (uint32_t)(((uint64_t)a * fast + c) % mod);
    }
    uint32_t mu = 0u;
    slow = seed % mod;
    while (slow != fast) {
        slow = (uint32_t)(((uint64_t)a * slow + c) % mod);
        fast = (uint32_t)(((uint64_t)a * fast + c) % mod);
        mu += 1u;
    }
    uint32_t lambda = 1u;
    fast = (uint32_t)(((uint64_t)a * slow + c) % mod);
    while (slow != fast) {
        fast = (uint32_t)(((uint64_t)a * fast + c) % mod);
        lambda += 1u;
    }
    return mu + lambda;
}

static uint32_t floyd_array_unrolled_lambda(const uint32_t *next, size_t n, uint32_t start) {
    if (n == 0u || start >= n) {
        return 0u;
    }
    uint32_t slow = start;
    uint32_t fast = start;
    uint32_t met = 0u;
    while (fast < n && next[fast] < n) {
        slow = next[slow];
        fast = next[next[fast]];
        if (slow == fast) { met = 1u; break; }
        if (fast >= n || next[fast] >= n) {
            return 0u;
        }
        slow = next[slow];
        fast = next[next[fast]];
        if (slow == fast) { met = 1u; break; }
    }
    if (!met) {
        return 0u;
    }
    uint32_t cur = next[slow];
    uint32_t lambda = 1u;
    while (cur != slow) {
        cur = next[cur];
        lambda += 1u;
    }
    return lambda;
}

int main(int argc, char **argv) {
    enum { N = 32 };
    uint32_t seed = (uint32_t)argc;
    uint32_t first_ch = (argc > 0 && argv != NULL && argv[0] != NULL) ? (uint32_t)(unsigned char)argv[0][0] : 0u;
    uint32_t next_cyc[N];
    uint32_t next_acyc[N];
    LinkNode nodes[N];
    uint32_t entry_target = 6u + (first_ch % 10u);

    for (uint32_t i = 0u; i < N; ++i) {
        next_cyc[i] = (i + 1u < N) ? (i + 1u) : entry_target;
        next_acyc[i] = (i + 1u < N) ? (i + 1u) : (uint32_t)N;
        nodes[i].value = i ^ seed;
        nodes[i].next = (i + 1u < N) ? &nodes[i + 1u] : &nodes[entry_target];
    }

    CycleInfo info = floyd_array_info(next_cyc, N, 0u);
    uint32_t acc = 0u;
    acc += floyd_array_detect(next_cyc, N, 0u);
    acc += floyd_array_detect(next_acyc, N, 0u) * 3u;
    acc += floyd_array_meet(next_cyc, N, 0u);
    acc += floyd_array_entry(next_cyc, N, 0u);
    acc += floyd_array_mu(next_cyc, N, 0u);
    acc += floyd_array_lambda(next_cyc, N, 0u);
    acc += info.mu * 5u + info.lambda * 7u;
    acc += floyd_array_bounded(next_cyc, N, 0u, 8u + (seed % 40u));
    acc += floyd_linked_detect(&nodes[0]);
    acc += floyd_linked_entry_offset(&nodes[0]);
    acc += floyd_lcg_lambda(seed + first_ch, 17u, 11u, 97u);
    acc += floyd_lcg_mu_plus_lambda(seed + first_ch, 17u, 11u, 97u);
    acc += floyd_array_unrolled_lambda(next_cyc, N, 0u);
    acc += (first_ch == 0u) ? 1u : 0u;

    return (int)(acc & 0x7fu);
}
