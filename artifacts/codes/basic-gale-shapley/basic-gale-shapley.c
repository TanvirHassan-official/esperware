#include <stddef.h>
#include <stdint.h>

/* Variants contrast optimality side, rank lookup, free-list order, and capacities. */

static void gs_build_rank_matrix(const uint32_t *prefs, uint32_t n, uint32_t *ranks) {
    for (uint32_t r = 0u; r < n; ++r) {
        for (uint32_t pos = 0u; pos < n; ++pos) {
            ranks[(size_t)r * n + prefs[(size_t)r * n + pos]] = pos;
        }
    }
}

static uint32_t gs_proposer_optimal_queue(const uint32_t *prop_pref, const uint32_t *recv_rank,
                                          uint32_t n, uint32_t *match_p, uint32_t *match_r) {
    uint32_t next_idx[32] = {0}, queue[64], head = 0u, tail = 0u, proposals = 0u;
    for (uint32_t i = 0u; i < n; ++i) {
        match_p[i] = UINT32_MAX;
        match_r[i] = UINT32_MAX;
        queue[tail++] = i;
    }
    while (head < tail) {
        uint32_t p = queue[head++ & 63u];
        uint32_t r = prop_pref[(size_t)p * n + next_idx[p]++];
        ++proposals;
        uint32_t cur = match_r[r];
        if (cur == UINT32_MAX) {
            match_r[r] = p;
            match_p[p] = r;
        } else if (recv_rank[(size_t)r * n + p] < recv_rank[(size_t)r * n + cur]) {
            match_r[r] = p;
            match_p[p] = r;
            match_p[cur] = UINT32_MAX;
            queue[tail++ & 63u] = cur;
        } else {
            queue[tail++ & 63u] = p;
        }
    }
    return proposals;
}

static uint32_t gs_proposer_optimal_stack(const uint32_t *prop_pref, const uint32_t *recv_rank,
                                          uint32_t n, uint32_t *match_p, uint32_t *match_r) {
    uint32_t next_idx[32] = {0}, stack[32], top = 0u, proposals = 0u;
    for (uint32_t i = 0u; i < n; ++i) {
        match_p[i] = UINT32_MAX;
        match_r[i] = UINT32_MAX;
        stack[top++] = n - 1u - i;
    }
    while (top > 0u) {
        uint32_t p = stack[--top];
        uint32_t r = prop_pref[(size_t)p * n + next_idx[p]++];
        ++proposals;
        uint32_t cur = match_r[r];
        if (cur == UINT32_MAX) {
            match_r[r] = p;
            match_p[p] = r;
        } else if (recv_rank[(size_t)r * n + p] < recv_rank[(size_t)r * n + cur]) {
            match_r[r] = p;
            match_p[p] = r;
            match_p[cur] = UINT32_MAX;
            stack[top++] = cur;
        } else {
            stack[top++] = p;
        }
    }
    return proposals;
}

static uint32_t gs_proposer_optimal_scan(const uint32_t *prop_pref, const uint32_t *recv_rank,
                                         uint32_t n, uint32_t *match_p, uint32_t *match_r) {
    uint32_t next_idx[32] = {0}, proposals = 0u;
    for (uint32_t i = 0u; i < n; ++i) { match_p[i] = UINT32_MAX; match_r[i] = UINT32_MAX; }
    for (;;) {
        uint32_t p = 0u;
        while (p < n && match_p[p] != UINT32_MAX) ++p;
        if (p == n) break;
        uint32_t r = prop_pref[(size_t)p * n + next_idx[p]++];
        ++proposals;
        uint32_t cur = match_r[r];
        if (cur == UINT32_MAX) {
            match_r[r] = p;
            match_p[p] = r;
        } else if (recv_rank[(size_t)r * n + p] < recv_rank[(size_t)r * n + cur]) {
            match_r[r] = p;
            match_p[p] = r;
            match_p[cur] = UINT32_MAX;
        }
    }
    return proposals;
}

static uint32_t gs_receiver_optimal_queue(const uint32_t *prop_rank, const uint32_t *recv_pref,
                                          uint32_t n, uint32_t *match_p, uint32_t *match_r) {
    return gs_proposer_optimal_queue(recv_pref, prop_rank, n, match_r, match_p);
}

static uint32_t gs_rank_by_linear_scan(const uint32_t *pref_row, uint32_t n, uint32_t target) {
    for (uint32_t pos = 0u; pos < n; ++pos) {
        if (pref_row[pos] == target) return pos;
    }
    return n;
}

static uint32_t gs_proposer_linear_pref(const uint32_t *prop_pref, const uint32_t *recv_pref,
                                        uint32_t n, uint32_t *match_p, uint32_t *match_r) {
    uint32_t next_idx[32] = {0}, queue[64], head = 0u, tail = 0u, proposals = 0u;
    for (uint32_t i = 0u; i < n; ++i) {
        match_p[i] = UINT32_MAX;
        match_r[i] = UINT32_MAX;
        queue[tail++] = i;
    }
    while (head < tail) {
        uint32_t p = queue[head++ & 63u];
        uint32_t r = prop_pref[(size_t)p * n + next_idx[p]++];
        ++proposals;
        uint32_t cur = match_r[r];
        if (cur == UINT32_MAX) { match_r[r] = p; match_p[p] = r; continue; }
        uint32_t rp = gs_rank_by_linear_scan(&recv_pref[(size_t)r * n], n, p);
        uint32_t rc = gs_rank_by_linear_scan(&recv_pref[(size_t)r * n], n, cur);
        if (rp < rc) {
            match_r[r] = p; match_p[p] = r; match_p[cur] = UINT32_MAX;
            queue[tail++ & 63u] = cur;
        } else {
            queue[tail++ & 63u] = p;
        }
    }
    return proposals;
}

static uint32_t gs_proposer_bitset_free(const uint32_t *prop_pref, const uint32_t *recv_rank,
                                        uint32_t n, uint32_t *match_p, uint32_t *match_r) {
    uint32_t next_idx[32] = {0}, proposals = 0u;
    uint64_t free_mask = (n == 64u) ? UINT64_MAX : (((uint64_t)1u << n) - 1u);
    for (uint32_t i = 0u; i < n; ++i) { match_p[i] = UINT32_MAX; match_r[i] = UINT32_MAX; }
    while (free_mask != 0u) {
        uint32_t p = 0u;
        while (((free_mask >> p) & 1u) == 0u) ++p;
        uint32_t r = prop_pref[(size_t)p * n + next_idx[p]++];
        ++proposals;
        uint32_t cur = match_r[r];
        if (cur == UINT32_MAX) {
            match_r[r] = p; match_p[p] = r;
            free_mask &= ~((uint64_t)1u << p);
        } else if (recv_rank[(size_t)r * n + p] < recv_rank[(size_t)r * n + cur]) {
            match_r[r] = p; match_p[p] = r; match_p[cur] = UINT32_MAX;
            free_mask = (free_mask & ~((uint64_t)1u << p)) | ((uint64_t)1u << cur);
        }
    }
    return proposals;
}

static uint32_t gs_check_stability_matrix(const uint32_t *prop_rank, const uint32_t *recv_rank,
                                          uint32_t n, const uint32_t *match_p,
                                          const uint32_t *match_r) {
    uint32_t blocking = 0u;
    for (uint32_t p = 0u; p < n; ++p) {
        uint32_t cur_r = match_p[p];
        uint32_t p_cur = prop_rank[(size_t)p * n + cur_r];
        for (uint32_t r = 0u; r < n; ++r) {
            if (r == cur_r) continue;
            uint32_t cur_p = match_r[r];
            if (prop_rank[(size_t)p * n + r] < p_cur &&
                recv_rank[(size_t)r * n + p] < recv_rank[(size_t)r * n + cur_p]) {
                ++blocking;
            }
        }
    }
    return blocking;
}

static uint32_t gs_check_stability_linear(const uint32_t *prop_pref, const uint32_t *recv_pref,
                                          uint32_t n, const uint32_t *match_p,
                                          const uint32_t *match_r) {
    uint32_t blocking = 0u;
    for (uint32_t p = 0u; p < n; ++p) {
        uint32_t p_cur = gs_rank_by_linear_scan(&prop_pref[(size_t)p * n], n, match_p[p]);
        for (uint32_t idx = 0u; idx < p_cur; ++idx) {
            uint32_t r = prop_pref[(size_t)p * n + idx];
            uint32_t rp = gs_rank_by_linear_scan(&recv_pref[(size_t)r * n], n, p);
            uint32_t rc = gs_rank_by_linear_scan(&recv_pref[(size_t)r * n], n, match_r[r]);
            if (rp < rc) ++blocking;
        }
    }
    return blocking;
}

static uint32_t gs_proposer_regret_sum(const uint32_t *prop_rank, uint32_t n,
                                       const uint32_t *match_p) {
    uint32_t sum = 0u;
    for (uint32_t p = 0u; p < n; ++p) sum += prop_rank[(size_t)p * n + match_p[p]];
    return sum;
}

static uint32_t gs_receiver_regret_sum(const uint32_t *recv_rank, uint32_t n,
                                       const uint32_t *match_r) {
    uint32_t sum = 0u;
    for (uint32_t r = 0u; r < n; ++r) sum += recv_rank[(size_t)r * n + match_r[r]];
    return sum;
}

static uint32_t gs_hospital_residents_queue(const uint32_t *res_pref, const uint32_t *hosp_rank,
                                            const uint32_t *cap, uint32_t res_n, uint32_t hosp_n,
                                            uint32_t *match_res) {
    uint32_t next_idx[32] = {0}, h_cnt[16] = {0}, h_list[16 * 16];
    uint32_t queue[64], head = 0u, tail = 0u, accepted = 0u;
    for (uint32_t r = 0u; r < res_n; ++r) { match_res[r] = UINT32_MAX; queue[tail++] = r; }
    while (head < tail) {
        uint32_t r = queue[head++ & 63u];
        if (next_idx[r] >= hosp_n) continue;
        uint32_t h = res_pref[(size_t)r * hosp_n + next_idx[r]++];
        if (h_cnt[h] < cap[h]) {
            h_list[(size_t)h * 16u + h_cnt[h]++] = r;
            match_res[r] = h;
            continue;
        }
        uint32_t worst = 0u;
        for (uint32_t k = 1u; k < h_cnt[h]; ++k) {
            if (hosp_rank[(size_t)h * res_n + h_list[(size_t)h * 16u + k]] >
                hosp_rank[(size_t)h * res_n + h_list[(size_t)h * 16u + worst]]) worst = k;
        }
        uint32_t wr = h_list[(size_t)h * 16u + worst];
        if (hosp_rank[(size_t)h * res_n + r] < hosp_rank[(size_t)h * res_n + wr]) {
            h_list[(size_t)h * 16u + worst] = r;
            match_res[r] = h; match_res[wr] = UINT32_MAX;
            queue[tail++ & 63u] = wr;
        } else {
            queue[tail++ & 63u] = r;
        }
    }
    for (uint32_t r = 0u; r < res_n; ++r) accepted += (uint32_t)(match_res[r] != UINT32_MAX);
    return accepted;
}

int main(int argc, char **argv) {
    uint32_t seed = (argc > 0 && argv[0] != NULL) ? (uint32_t)(unsigned char)argv[0][0] : 5u;
    seed ^= (uint32_t)argc * 19u;
    enum { N = 8u, H = 4u };
    uint32_t prop_pref[N * N], recv_pref[N * N], prop_rank[N * N], recv_rank[N * N];
    uint32_t res_pref[N * H], hosp_rank[H * N], cap[H] = {2u, 2u, 2u, 2u};
    for (uint32_t i = 0u; i < N; ++i) {
        for (uint32_t k = 0u; k < N; ++k) {
            prop_pref[(size_t)i * N + k] = (i + k * 3u + seed) % N;
            recv_pref[(size_t)i * N + k] = (i * 3u + k * 5u + seed + 1u) % N;
        }
        for (uint32_t k = 0u; k < H; ++k) {
            res_pref[(size_t)i * H + k] = (i + k + seed) % H;
        }
    }
    for (uint32_t h = 0u; h < H; ++h) {
        for (uint32_t r = 0u; r < N; ++r) {
            hosp_rank[(size_t)h * N + ((r + h * 3u + seed) % N)] = r;
        }
    }
    gs_build_rank_matrix(prop_pref, N, prop_rank);
    gs_build_rank_matrix(recv_pref, N, recv_rank);
    uint32_t mp[N], mr[N], mres[N], acc = 0u;
    acc += gs_proposer_optimal_queue(prop_pref, recv_rank, N, mp, mr);
    acc += gs_check_stability_matrix(prop_rank, recv_rank, N, mp, mr);
    acc += gs_check_stability_linear(prop_pref, recv_pref, N, mp, mr);
    acc += gs_proposer_regret_sum(prop_rank, N, mp);
    acc += gs_receiver_regret_sum(recv_rank, N, mr);
    acc += gs_proposer_optimal_stack(prop_pref, recv_rank, N, mp, mr);
    acc += gs_proposer_optimal_scan(prop_pref, recv_rank, N, mp, mr);
    acc += gs_proposer_linear_pref(prop_pref, recv_pref, N, mp, mr);
    acc += gs_proposer_bitset_free(prop_pref, recv_rank, N, mp, mr);
    acc += gs_receiver_optimal_queue(prop_rank, recv_pref, N, mp, mr);
    acc += gs_hospital_residents_queue(res_pref, hosp_rank, cap, N, H, mres);
    uint32_t arg_bit = (argc > 0 && argv[0] != NULL && argv[0][0] == 0) ? 1u : 0u;
    return (int)((acc ^ arg_bit) & 0x7fu);
}
