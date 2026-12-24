#include <stddef.h>
#include <stdint.h>

struct mm_node {
  int32_t score;
  uint16_t first_child;
  uint16_t child_count;
};

// Variants contrast minimax vs negamax, recursion vs bottom-up/stack, and tree shapes.
int32_t minimax_binary_rec(const int32_t *leaves, size_t lo, size_t hi,
                           uint32_t is_max) {
  if (hi - lo <= 1u)
    return leaves[lo];
  size_t mid = lo + (hi - lo) / 2u;
  int32_t left = minimax_binary_rec(leaves, lo, mid, is_max ^ 1u);
  int32_t right = minimax_binary_rec(leaves, mid, hi, is_max ^ 1u);
  if (is_max != 0u)
    return left > right ? left : right;
  return left < right ? left : right;
}

int32_t negamax_binary_rec(const int32_t *leaves, size_t lo, size_t hi,
                           int32_t sign) {
  if (hi - lo <= 1u)
    return sign * leaves[lo];
  size_t mid = lo + (hi - lo) / 2u;
  int32_t left = -negamax_binary_rec(leaves, lo, mid, -sign);
  int32_t right = -negamax_binary_rec(leaves, mid, hi, -sign);
  return left > right ? left : right;
}

int32_t minimax_branchless_pair(const int32_t *leaves, size_t lo, size_t hi,
                                uint32_t is_max) {
  if (hi - lo <= 1u)
    return leaves[lo];
  size_t mid = lo + (hi - lo) / 2u;
  int32_t a = minimax_branchless_pair(leaves, lo, mid, is_max ^ 1u);
  int32_t b = minimax_branchless_pair(leaves, mid, hi, is_max ^ 1u);
  int32_t hi_v = a > b ? a : b;
  int32_t lo_v = a < b ? a : b;
  return is_max != 0u ? hi_v : lo_v;
}

int32_t minimax_bottom_up_levels(const int32_t *leaves, size_t n) {
  int32_t buf[64];
  for (size_t i = 0; i < n; ++i)
    buf[i] = leaves[i];
  size_t width = n;
  uint32_t is_max = 0u;
  size_t depth = 0u;
  for (size_t t = n; t > 1u; t >>= 1u)
    ++depth;
  is_max = (uint32_t)(depth & 1u);
  while (width > 1u) {
    size_t half = width >> 1u;
    for (size_t i = 0; i < half; ++i) {
      int32_t a = buf[i * 2u];
      int32_t b = buf[i * 2u + 1u];
      buf[i] = is_max != 0u ? (a > b ? a : b) : (a < b ? a : b);
    }
    width = half;
    is_max ^= 1u;
  }
  return buf[0];
}

int32_t minimax_unrolled_depth2(const int32_t *leaves, size_t base) {
  int32_t a = leaves[base];
  int32_t b = leaves[base + 1u];
  int32_t c = leaves[base + 2u];
  int32_t d = leaves[base + 3u];
  int32_t min0 = a < b ? a : b;
  int32_t min1 = c < d ? c : d;
  return min0 > min1 ? min0 : min1;
}

int32_t minimax_iter_explicit_stack(const int32_t *leaves, size_t n) {
  size_t st_lo[32], st_hi[32];
  uint8_t st_max[32], st_phase[32];
  int32_t st_left[32];
  int32_t ret = 0;
  size_t sp = 0;
  st_lo[0] = 0u;
  st_hi[0] = n;
  st_max[0] = 1u;
  st_phase[0] = 0u;
  for (;;) {
    size_t lo = st_lo[sp];
    size_t hi = st_hi[sp];
    if (st_phase[sp] == 0u) {
      if (hi - lo <= 1u) {
        ret = leaves[lo];
        if (sp == 0u)
          return ret;
        --sp;
        continue;
      }
      st_phase[sp] = 1u;
      size_t mid = lo + (hi - lo) / 2u;
      ++sp;
      st_lo[sp] = lo;
      st_hi[sp] = mid;
      st_max[sp] = (uint8_t)(st_max[sp - 1u] ^ 1u);
      st_phase[sp] = 0u;
    } else if (st_phase[sp] == 1u) {
      st_left[sp] = ret;
      st_phase[sp] = 2u;
      size_t mid = lo + (hi - lo) / 2u;
      ++sp;
      st_lo[sp] = mid;
      st_hi[sp] = hi;
      st_max[sp] = (uint8_t)(st_max[sp - 1u] ^ 1u);
      st_phase[sp] = 0u;
    } else {
      int32_t a = st_left[sp];
      int32_t b = ret;
      ret = st_max[sp] != 0u ? (a > b ? a : b) : (a < b ? a : b);
      if (sp == 0u)
        return ret;
      --sp;
    }
  }
}

int32_t minimax_general_tree_rec(const struct mm_node *nodes, size_t idx,
                                 uint32_t is_max) {
  if (nodes[idx].child_count == 0u)
    return nodes[idx].score;
  size_t first = nodes[idx].first_child;
  int32_t best = is_max != 0u ? -100000 : 100000;
  for (uint16_t k = 0; k < nodes[idx].child_count; ++k) {
    int32_t val = minimax_general_tree_rec(nodes, first + k, is_max ^ 1u);
    if ((is_max != 0u && val > best) || (is_max == 0u && val < best))
      best = val;
  }
  return best;
}

int32_t negamax_general_tree_rec(const struct mm_node *nodes, size_t idx,
                                 int32_t sign) {
  if (nodes[idx].child_count == 0u)
    return sign * nodes[idx].score;
  size_t first = nodes[idx].first_child;
  int32_t best = -100000;
  for (uint16_t k = 0; k < nodes[idx].child_count; ++k) {
    int32_t val = -negamax_general_tree_rec(nodes, first + k, -sign);
    if (val > best)
      best = val;
  }
  return best;
}

int32_t minimax_best_move_root(const struct mm_node *nodes, size_t root,
                               uint32_t *best_child) {
  size_t first = nodes[root].first_child;
  int32_t best = -100000;
  uint32_t pick = 0u;
  for (uint16_t k = 0; k < nodes[root].child_count; ++k) {
    int32_t val = minimax_general_tree_rec(nodes, first + k, 0u);
    if (val > best) {
      best = val;
      pick = (uint32_t)k;
    }
  }
  *best_child = pick;
  return best;
}

int32_t minimax_depth_limited(const struct mm_node *nodes, size_t idx,
                              uint32_t depth, uint32_t is_max) {
  if (depth == 0u || nodes[idx].child_count == 0u)
    return nodes[idx].score;
  size_t first = nodes[idx].first_child;
  int32_t best = is_max != 0u ? -100000 : 100000;
  for (uint16_t k = 0; k < nodes[idx].child_count; ++k) {
    int32_t val = minimax_depth_limited(nodes, first + k, depth - 1u,
                                        is_max ^ 1u);
    if ((is_max != 0u && val > best) || (is_max == 0u && val < best))
      best = val;
  }
  return best;
}

int32_t minimax_expectiminimax_avg(const int32_t *leaves, size_t lo, size_t hi,
                                   uint32_t node_kind) {
  if (hi - lo <= 1u)
    return leaves[lo];
  size_t mid = lo + (hi - lo) / 2u;
  uint32_t next_kind = (node_kind + 1u) % 3u;
  int32_t a = minimax_expectiminimax_avg(leaves, lo, mid, next_kind);
  int32_t b = minimax_expectiminimax_avg(leaves, mid, hi, next_kind);
  if (node_kind == 0u)
    return a > b ? a : b;
  if (node_kind == 1u)
    return a < b ? a : b;
  return (a + b) / 2;
}

int32_t minimax_tiebreak_shallow(const struct mm_node *nodes, size_t idx,
                                 uint32_t depth, uint32_t is_max) {
  if (nodes[idx].child_count == 0u) {
    int32_t s = nodes[idx].score;
    return s > 0 ? s - (int32_t)depth : (s < 0 ? s + (int32_t)depth : 0);
  }
  size_t first = nodes[idx].first_child;
  int32_t best = is_max != 0u ? -100000 : 100000;
  for (uint16_t k = 0; k < nodes[idx].child_count; ++k) {
    int32_t val = minimax_tiebreak_shallow(nodes, first + k, depth + 1u,
                                           is_max ^ 1u);
    if ((is_max != 0u && val > best) || (is_max == 0u && val < best))
      best = val;
  }
  return best;
}

int main(int argc, char **argv) {
  int32_t leaves[32];
  uint32_t seed = (uint32_t)argc * 29u + (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 32u; ++i)
    leaves[i] = (int32_t)((seed + (uint32_t)i * 37u) % 201u) - 100;
  struct mm_node nodes[40];
  nodes[0] = (struct mm_node){0, 1u, 3u};
  for (size_t i = 1; i <= 3u; ++i)
    nodes[i] = (struct mm_node){(int32_t)(i * 10u) - 20, (uint16_t)(4u + (i - 1u) * 3u), 3u};
  for (size_t i = 4; i <= 12u; ++i)
    nodes[i] = (struct mm_node){leaves[i % 32u], (uint16_t)(13u + (i - 4u) * 3u), 3u};
  for (size_t i = 13; i < 40u; ++i)
    nodes[i] = (struct mm_node){(int32_t)((seed + (uint32_t)i * 41u) % 199u) - 99, 0u, 0u};
  uint32_t best_child = 0u;
  int32_t r1 = minimax_binary_rec(leaves, 0u, 32u, 1u);
  int32_t r2 = negamax_binary_rec(leaves, 0u, 32u, 1);
  int32_t r3 = minimax_branchless_pair(leaves, 0u, 32u, 1u);
  int32_t r4 = minimax_bottom_up_levels(leaves, 32u);
  int32_t r5 = minimax_unrolled_depth2(leaves, (size_t)(seed & 28u));
  int32_t r6 = minimax_iter_explicit_stack(leaves, 32u);
  int32_t r7 = minimax_general_tree_rec(nodes, 0u, 1u);
  int32_t r8 = negamax_general_tree_rec(nodes, 0u, 1);
  int32_t r9 = minimax_best_move_root(nodes, 0u, &best_child);
  int32_t r10 = minimax_depth_limited(nodes, 0u, 2u, 1u);
  int32_t r11 = minimax_expectiminimax_avg(leaves, 0u, 32u, 0u);
  int32_t r12 = minimax_tiebreak_shallow(nodes, 0u, 0u, 1u);
  uint32_t acc = (uint32_t)(r1 + r2 + r3 + r4 + r5 + r6) +
                 (uint32_t)(r7 + r8 + r9 + r10 + r11 + r12) + best_child;
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
