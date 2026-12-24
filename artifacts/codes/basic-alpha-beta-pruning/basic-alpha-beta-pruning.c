#include <stddef.h>
#include <stdint.h>

struct ab_node {
  int32_t score;
  uint16_t first_child;
  uint16_t child_count;
};

// Variants contrast fail-hard/soft windows, move ordering, PVS, MTD(f), and TT memoization.
int32_t alphabeta_fail_hard_rec(const int32_t *leaves, size_t lo, size_t hi,
                                int32_t alpha, int32_t beta, uint32_t is_max) {
  if (hi - lo <= 1u)
    return leaves[lo];
  size_t mid = lo + (hi - lo) / 2u;
  if (is_max != 0u) {
    int32_t v = alphabeta_fail_hard_rec(leaves, lo, mid, alpha, beta, 0u);
    if (v > alpha)
      alpha = v;
    if (alpha >= beta)
      return beta;
    v = alphabeta_fail_hard_rec(leaves, mid, hi, alpha, beta, 0u);
    return v > alpha ? (v >= beta ? beta : v) : alpha;
  }
  int32_t v = alphabeta_fail_hard_rec(leaves, lo, mid, alpha, beta, 1u);
  if (v < beta)
    beta = v;
  if (alpha >= beta)
    return alpha;
  v = alphabeta_fail_hard_rec(leaves, mid, hi, alpha, beta, 1u);
  return v < beta ? (v <= alpha ? alpha : v) : beta;
}

int32_t alphabeta_fail_soft_rec(const int32_t *leaves, size_t lo, size_t hi,
                                int32_t alpha, int32_t beta, uint32_t is_max) {
  if (hi - lo <= 1u)
    return leaves[lo];
  size_t mid = lo + (hi - lo) / 2u;
  if (is_max != 0u) {
    int32_t best = alphabeta_fail_soft_rec(leaves, lo, mid, alpha, beta, 0u);
    if (best >= beta)
      return best;
    if (best > alpha)
      alpha = best;
    int32_t v = alphabeta_fail_soft_rec(leaves, mid, hi, alpha, beta, 0u);
    return v > best ? v : best;
  }
  int32_t best = alphabeta_fail_soft_rec(leaves, lo, mid, alpha, beta, 1u);
  if (best <= alpha)
    return best;
  if (best < beta)
    beta = best;
  int32_t v = alphabeta_fail_soft_rec(leaves, mid, hi, alpha, beta, 1u);
  return v < best ? v : best;
}

int32_t negamax_alphabeta_rec(const int32_t *leaves, size_t lo, size_t hi,
                              int32_t alpha, int32_t beta, int32_t sign) {
  if (hi - lo <= 1u)
    return sign * leaves[lo];
  size_t mid = lo + (hi - lo) / 2u;
  int32_t best = -negamax_alphabeta_rec(leaves, lo, mid, -beta, -alpha, -sign);
  if (best >= beta)
    return best;
  if (best > alpha)
    alpha = best;
  int32_t v = -negamax_alphabeta_rec(leaves, mid, hi, -beta, -alpha, -sign);
  return v > best ? v : best;
}

int32_t alphabeta_general_tree(const struct ab_node *nodes, size_t idx,
                               int32_t alpha, int32_t beta, uint32_t is_max,
                               uint32_t *visited) {
  (*visited)++;
  if (nodes[idx].child_count == 0u)
    return nodes[idx].score;
  size_t first = nodes[idx].first_child;
  int32_t best = is_max != 0u ? -10000 : 10000;
  for (uint16_t k = 0; k < nodes[idx].child_count; ++k) {
    int32_t v = alphabeta_general_tree(nodes, first + k, alpha, beta,
                                       is_max ^ 1u, visited);
    if (is_max != 0u) {
      if (v > best)
        best = v;
      if (best > alpha)
        alpha = best;
    } else {
      if (v < best)
        best = v;
      if (best < beta)
        beta = best;
    }
    if (alpha >= beta)
      break;
  }
  return best;
}

int32_t alphabeta_reverse_order(const struct ab_node *nodes, size_t idx,
                                int32_t alpha, int32_t beta, uint32_t is_max,
                                uint32_t *visited) {
  (*visited)++;
  if (nodes[idx].child_count == 0u)
    return nodes[idx].score;
  size_t first = nodes[idx].first_child;
  int32_t best = is_max != 0u ? -10000 : 10000;
  for (size_t k = nodes[idx].child_count; k > 0u; --k) {
    int32_t v = alphabeta_reverse_order(nodes, first + k - 1u, alpha, beta,
                                        is_max ^ 1u, visited);
    if (is_max != 0u) {
      if (v > best)
        best = v;
      if (best > alpha)
        alpha = best;
    } else {
      if (v < best)
        best = v;
      if (best < beta)
        beta = best;
    }
    if (alpha >= beta)
      break;
  }
  return best;
}

int32_t alphabeta_ordered_children(const struct ab_node *nodes, size_t idx,
                                   int32_t alpha, int32_t beta, uint32_t is_max,
                                   uint32_t *visited) {
  (*visited)++;
  uint16_t cnt = nodes[idx].child_count;
  if (cnt == 0u)
    return nodes[idx].score;
  uint16_t order[8];
  size_t first = nodes[idx].first_child;
  for (uint16_t i = 0; i < cnt; ++i)
    order[i] = (uint16_t)(first + i);
  for (uint16_t i = 1; i < cnt; ++i) {
    uint16_t key = order[i];
    uint16_t j = i;
    while (j > 0u &&
           ((is_max != 0u && nodes[order[j - 1u]].score < nodes[key].score) ||
            (is_max == 0u && nodes[order[j - 1u]].score > nodes[key].score))) {
      order[j] = order[j - 1u];
      --j;
    }
    order[j] = key;
  }
  int32_t best = is_max != 0u ? -10000 : 10000;
  for (uint16_t i = 0; i < cnt; ++i) {
    int32_t v = alphabeta_ordered_children(nodes, order[i], alpha, beta,
                                           is_max ^ 1u, visited);
    if (is_max != 0u) {
      if (v > best)
        best = v;
      if (best > alpha)
        alpha = best;
    } else {
      if (v < best)
        best = v;
      if (best < beta)
        beta = best;
    }
    if (alpha >= beta)
      break;
  }
  return best;
}

int32_t alphabeta_pvs_rec(const struct ab_node *nodes, size_t idx,
                          int32_t alpha, int32_t beta, int32_t sign,
                          uint32_t *visited) {
  (*visited)++;
  if (nodes[idx].child_count == 0u)
    return sign * nodes[idx].score;
  size_t first = nodes[idx].first_child;
  int32_t best = -10000;
  for (uint16_t k = 0; k < nodes[idx].child_count; ++k) {
    int32_t v;
    if (k == 0u) {
      v = -alphabeta_pvs_rec(nodes, first, -beta, -alpha, -sign, visited);
    } else {
      v = -alphabeta_pvs_rec(nodes, first + k, -alpha - 1, -alpha, -sign,
                             visited);
      if (v > alpha && v < beta)
        v = -alphabeta_pvs_rec(nodes, first + k, -beta, -v, -sign, visited);
    }
    if (v > best)
      best = v;
    if (best > alpha)
      alpha = best;
    if (alpha >= beta)
      break;
  }
  return best;
}

int32_t alphabeta_aspiration_window(const struct ab_node *nodes, size_t root,
                                    int32_t guess, int32_t delta,
                                    uint32_t *visited) {
  int32_t lo = guess - delta;
  int32_t hi = guess + delta;
  int32_t v = alphabeta_general_tree(nodes, root, lo, hi, 1u, visited);
  if (v <= lo || v >= hi)
    return alphabeta_general_tree(nodes, root, -10000, 10000, 1u, visited);
  return v;
}

int32_t alphabeta_null_window_test(const struct ab_node *nodes, size_t idx,
                                   int32_t bound, int32_t sign) {
  if (nodes[idx].child_count == 0u)
    return sign * nodes[idx].score;
  size_t first = nodes[idx].first_child;
  int32_t best = -10000;
  for (uint16_t k = 0; k < nodes[idx].child_count; ++k) {
    int32_t v = -alphabeta_null_window_test(nodes, first + k, 1 - bound, -sign);
    if (v > best)
      best = v;
    if (best >= bound)
      return best;
  }
  return best;
}

int32_t alphabeta_mtdf_driver(const struct ab_node *nodes, size_t root,
                              int32_t guess) {
  int32_t lo = -1000;
  int32_t hi = 1000;
  int32_t g = guess;
  while (lo < hi) {
    int32_t beta = g == lo ? g + 1 : g;
    g = alphabeta_null_window_test(nodes, root, beta, 1);
    if (g < beta)
      hi = g;
    else
      lo = g;
  }
  return g;
}

int32_t alphabeta_iter_stack(const int32_t *leaves, size_t n) {
  size_t st_lo[32], st_hi[32];
  int32_t st_a[32], st_b[32], st_best[32];
  uint8_t st_max[32], st_phase[32];
  int32_t ret = 0;
  size_t sp = 0;
  st_lo[0] = 0u;
  st_hi[0] = n;
  st_a[0] = -10000;
  st_b[0] = 10000;
  st_max[0] = 1u;
  st_phase[0] = 0u;
  for (;;) {
    size_t lo = st_lo[sp], hi = st_hi[sp];
    if (st_phase[sp] == 0u) {
      if (hi - lo <= 1u) {
        ret = leaves[lo];
        if (sp == 0u)
          return ret;
        --sp;
        continue;
      }
      st_phase[sp] = 1u;
      ++sp;
      st_lo[sp] = lo;
      st_hi[sp] = lo + (hi - lo) / 2u;
      st_a[sp] = st_a[sp - 1u];
      st_b[sp] = st_b[sp - 1u];
      st_max[sp] = (uint8_t)(st_max[sp - 1u] ^ 1u);
      st_phase[sp] = 0u;
    } else if (st_phase[sp] == 1u) {
      st_best[sp] = ret;
      if (st_max[sp] != 0u) {
        if (ret > st_a[sp])
          st_a[sp] = ret;
      } else if (ret < st_b[sp]) {
        st_b[sp] = ret;
      }
      if (st_a[sp] >= st_b[sp]) {
        ret = st_best[sp];
        if (sp == 0u)
          return ret;
        --sp;
        continue;
      }
      st_phase[sp] = 2u;
      ++sp;
      st_lo[sp] = lo + (hi - lo) / 2u;
      st_hi[sp] = hi;
      st_a[sp] = st_a[sp - 1u];
      st_b[sp] = st_b[sp - 1u];
      st_max[sp] = (uint8_t)(st_max[sp - 1u] ^ 1u);
      st_phase[sp] = 0u;
    } else {
      ret = st_max[sp] != 0u ? (ret > st_best[sp] ? ret : st_best[sp])
                             : (ret < st_best[sp] ? ret : st_best[sp]);
      if (sp == 0u)
        return ret;
      --sp;
    }
  }
}

int32_t alphabeta_tt_memo_rec(const struct ab_node *nodes, size_t idx,
                              int32_t alpha, int32_t beta, int32_t sign,
                              int32_t *tt_val, uint8_t *tt_flag) {
  int32_t orig_alpha = alpha;
  size_t slot = idx & 63u;
  if (tt_flag[slot] == 1u)
    return tt_val[slot];
  if (tt_flag[slot] == 2u && tt_val[slot] > alpha)
    alpha = tt_val[slot];
  else if (tt_flag[slot] == 3u && tt_val[slot] < beta)
    beta = tt_val[slot];
  if (alpha >= beta)
    return tt_val[slot];
  if (nodes[idx].child_count == 0u)
    return sign * nodes[idx].score;
  size_t first = nodes[idx].first_child;
  int32_t best = -10000;
  for (uint16_t k = 0; k < nodes[idx].child_count; ++k) {
    int32_t v = -alphabeta_tt_memo_rec(nodes, first + k, -beta, -alpha, -sign,
                                       tt_val, tt_flag);
    if (v > best)
      best = v;
    if (best > alpha)
      alpha = best;
    if (alpha >= beta)
      break;
  }
  tt_val[slot] = best;
  tt_flag[slot] = best <= orig_alpha ? 3u : (best >= beta ? 2u : 1u);
  return best;
}

int main(int argc, char **argv) {
  int32_t leaves[32];
  uint32_t seed = (uint32_t)argc * 31u + (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 32u; ++i)
    leaves[i] = (int32_t)((seed + (uint32_t)i * 43u) % 201u) - 100;
  struct ab_node nodes[40];
  nodes[0] = (struct ab_node){0, 1u, 3u};
  for (size_t i = 1; i <= 3u; ++i)
    nodes[i] = (struct ab_node){(int32_t)((seed + (uint32_t)i * 17u) % 81u) - 40,
                                (uint16_t)(4u + (i - 1u) * 3u), 3u};
  for (size_t i = 4; i <= 12u; ++i)
    nodes[i] = (struct ab_node){leaves[i % 32u],
                                (uint16_t)(13u + (i - 4u) * 3u), 3u};
  for (size_t i = 13; i < 40u; ++i)
    nodes[i] = (struct ab_node){(int32_t)((seed + (uint32_t)i * 47u) % 199u) - 99,
                                0u, 0u};
  int32_t tt_val[64];
  uint8_t tt_flag[64];
  for (size_t i = 0; i < 64u; ++i) {
    tt_val[i] = 0;
    tt_flag[i] = 0u;
  }
  uint32_t v1 = 0u, v2 = 0u, v3 = 0u, v4 = 0u, v5 = 0u;
  int32_t r1 = alphabeta_fail_hard_rec(leaves, 0u, 32u, -10000, 10000, 1u);
  int32_t r2 = alphabeta_fail_soft_rec(leaves, 0u, 32u, -10000, 10000, 1u);
  int32_t r3 = negamax_alphabeta_rec(leaves, 0u, 32u, -10000, 10000, 1);
  int32_t r4 = alphabeta_general_tree(nodes, 0u, -10000, 10000, 1u, &v1);
  int32_t r5 = alphabeta_reverse_order(nodes, 0u, -10000, 10000, 1u, &v2);
  int32_t r6 = alphabeta_ordered_children(nodes, 0u, -10000, 10000, 1u, &v3);
  int32_t r7 = alphabeta_pvs_rec(nodes, 0u, -10000, 10000, 1, &v4);
  int32_t r8 = alphabeta_aspiration_window(nodes, 0u, r4, 10, &v5);
  int32_t r9 = alphabeta_null_window_test(nodes, 0u, 0, 1);
  int32_t r10 = alphabeta_mtdf_driver(nodes, 0u, 0);
  int32_t r11 = alphabeta_iter_stack(leaves, 32u);
  int32_t r12 = alphabeta_tt_memo_rec(nodes, 0u, -10000, 10000, 1, tt_val, tt_flag);
  uint32_t acc = (uint32_t)(r1 + r2 + r3 + r4 + r5 + r6) +
                 (uint32_t)(r7 + r8 + r9 + r10 + r11 + r12) +
                 v1 + v2 + v3 + v4 + v5;
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
