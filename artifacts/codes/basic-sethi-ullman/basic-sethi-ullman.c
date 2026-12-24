#include <stddef.h>
#include <stdint.h>

struct expr_node {
  uint8_t op; // 0=leaf, 1=add, 2=sub, 3=mul, 4=xor, 5=neg
  uint8_t left;
  uint8_t right;
  uint32_t value;
};

// Contrast: labeling (recursive/leaf-zero/2-stack/1-stack/flat/commutative), peak regs, schedule (recursive/iterative), spill/eval/balance.
uint8_t su_label_recursive(const struct expr_node *nodes, uint8_t idx,
                           uint8_t *labels) {
  const struct expr_node *n = &nodes[idx];
  if (n->op == 0u) {
    labels[idx] = 1u;
    return 1u;
  }
  if (n->op == 5u) {
    uint8_t l = su_label_recursive(nodes, n->left, labels);
    labels[idx] = l;
    return l;
  }
  uint8_t l = su_label_recursive(nodes, n->left, labels);
  uint8_t r = su_label_recursive(nodes, n->right, labels);
  uint8_t need = l == r ? (uint8_t)(l + 1u) : (l > r ? l : r);
  labels[idx] = need;
  return need;
}

uint8_t su_label_leaf_zero(const struct expr_node *nodes, uint8_t idx,
                           uint8_t is_left, uint8_t *labels) {
  const struct expr_node *n = &nodes[idx];
  if (n->op == 0u) {
    uint8_t v = is_left != 0u ? 1u : 0u;
    labels[idx] = v;
    return v;
  }
  if (n->op == 5u) {
    uint8_t l = su_label_leaf_zero(nodes, n->left, 1u, labels);
    labels[idx] = l;
    return l;
  }
  uint8_t l = su_label_leaf_zero(nodes, n->left, 1u, labels);
  uint8_t r = su_label_leaf_zero(nodes, n->right, 0u, labels);
  uint8_t need = l == r ? (uint8_t)(l + 1u) : (l > r ? l : r);
  labels[idx] = need;
  return need;
}

uint8_t su_label_two_stack(const struct expr_node *nodes, uint8_t root,
                           uint8_t *labels) {
  uint8_t s1[64];
  uint8_t s2[64];
  size_t t1 = 0;
  size_t t2 = 0;
  s1[t1++] = root;
  while (t1 > 0) {
    uint8_t u = s1[--t1];
    s2[t2++] = u;
    if (nodes[u].left != 0xffu)
      s1[t1++] = nodes[u].left;
    if (nodes[u].right != 0xffu)
      s1[t1++] = nodes[u].right;
  }
  while (t2 > 0) {
    uint8_t u = s2[--t2];
    const struct expr_node *n = &nodes[u];
    if (n->op == 0u) {
      labels[u] = 1u;
    } else if (n->op == 5u) {
      labels[u] = labels[n->left];
    } else {
      uint8_t l = labels[n->left];
      uint8_t r = labels[n->right];
      labels[u] = l == r ? (uint8_t)(l + 1u) : (l > r ? l : r);
    }
  }
  return labels[root];
}

uint8_t su_label_one_stack(const struct expr_node *nodes, uint8_t root,
                           uint8_t *labels) {
  uint8_t stack[64];
  uint8_t done[64];
  size_t top = 0;
  for (size_t i = 0; i < 64u; ++i)
    done[i] = 0;
  stack[top++] = root;
  while (top > 0) {
    uint8_t u = stack[top - 1u];
    const struct expr_node *n = &nodes[u];
    if (done[u] != 0u || n->op == 0u) {
      --top;
      if (n->op == 0u)
        labels[u] = 1u;
      else if (n->op == 5u)
        labels[u] = labels[n->left];
      else {
        uint8_t l = labels[n->left];
        uint8_t r = labels[n->right];
        labels[u] = l == r ? (uint8_t)(l + 1u) : (l > r ? l : r);
      }
      continue;
    }
    done[u] = 1u;
    if (n->right != 0xffu)
      stack[top++] = n->right;
    if (n->left != 0xffu)
      stack[top++] = n->left;
  }
  return labels[root];
}

uint8_t su_label_bottom_up_flat(const struct expr_node *nodes, size_t count,
                                uint8_t *labels) {
  for (size_t i = 0; i < count; ++i) {
    const struct expr_node *n = &nodes[i];
    if (n->op == 0u) {
      labels[i] = 1u;
    } else if (n->op == 5u) {
      labels[i] = labels[n->left];
    } else {
      uint8_t l = labels[n->left];
      uint8_t r = labels[n->right];
      labels[i] = l == r ? (uint8_t)(l + 1u) : (l > r ? l : r);
    }
  }
  return count > 0 ? labels[count - 1u] : 0u;
}

uint8_t su_label_commutative_cost(const struct expr_node *nodes, size_t count,
                                  uint8_t *labels, uint8_t *swap_flags) {
  for (size_t i = 0; i < count; ++i) {
    const struct expr_node *n = &nodes[i];
    swap_flags[i] = 0;
    if (n->op == 0u) {
      labels[i] = 1u;
    } else if (n->op == 5u) {
      labels[i] = labels[n->left];
    } else {
      uint8_t l = labels[n->left];
      uint8_t r = labels[n->right];
      uint8_t is_comm = (uint8_t)(n->op == 1u || n->op == 3u || n->op == 4u);
      if (is_comm != 0u && r > l)
        swap_flags[i] = 1u;
      labels[i] = l == r ? (uint8_t)(l + 1u) : (l > r ? l : r);
    }
  }
  return count > 0 ? labels[count - 1u] : 0u;
}

uint8_t su_peak_regs_naive_left(const struct expr_node *nodes, uint8_t idx) {
  const struct expr_node *n = &nodes[idx];
  if (n->op == 0u)
    return 1u;
  if (n->op == 5u)
    return su_peak_regs_naive_left(nodes, n->left);
  uint8_t l = su_peak_regs_naive_left(nodes, n->left);
  uint8_t r = su_peak_regs_naive_left(nodes, n->right);
  uint8_t r_need = (uint8_t)(r + 1u);
  return l > r_need ? l : r_need;
}

size_t su_gen_order_recursive(const struct expr_node *nodes,
                              const uint8_t *labels, uint8_t idx,
                              uint8_t *out_order, size_t pos) {
  const struct expr_node *n = &nodes[idx];
  if (n->op == 0u) {
    out_order[pos++] = idx;
    return pos;
  }
  if (n->op == 5u) {
    pos = su_gen_order_recursive(nodes, labels, n->left, out_order, pos);
    out_order[pos++] = idx;
    return pos;
  }
  if (labels[n->right] > labels[n->left]) {
    pos = su_gen_order_recursive(nodes, labels, n->right, out_order, pos);
    pos = su_gen_order_recursive(nodes, labels, n->left, out_order, pos);
  } else {
    pos = su_gen_order_recursive(nodes, labels, n->left, out_order, pos);
    pos = su_gen_order_recursive(nodes, labels, n->right, out_order, pos);
  }
  out_order[pos++] = idx;
  return pos;
}

size_t su_gen_order_iterative(const struct expr_node *nodes,
                              const uint8_t *labels, uint8_t root,
                              uint8_t *out_order) {
  uint8_t stack[64];
  uint8_t visited[64];
  size_t top = 0;
  size_t pos = 0;
  for (size_t i = 0; i < 64u; ++i)
    visited[i] = 0;
  stack[top++] = root;
  while (top > 0) {
    uint8_t u = stack[top - 1u];
    const struct expr_node *n = &nodes[u];
    if (visited[u] != 0u || n->op == 0u) {
      --top;
      out_order[pos++] = u;
      continue;
    }
    visited[u] = 1u;
    if (n->op == 5u) {
      stack[top++] = n->left;
    } else if (labels[n->right] > labels[n->left]) {
      stack[top++] = n->left;
      stack[top++] = n->right;
    } else {
      stack[top++] = n->right;
      stack[top++] = n->left;
    }
  }
  return pos;
}

uint32_t su_count_spills(const struct expr_node *nodes, const uint8_t *labels,
                         size_t count, uint8_t budget) {
  uint32_t spills = 0;
  for (size_t i = 0; i < count; ++i) {
    const struct expr_node *n = &nodes[i];
    if (n->op >= 1u && n->op <= 4u) {
      if (labels[n->left] >= budget && labels[n->right] >= budget)
        ++spills;
    }
  }
  return spills;
}

uint32_t su_eval_schedule(const struct expr_node *nodes, const uint8_t *order,
                          size_t count, uint8_t budget) {
  uint32_t vals[64];
  size_t live_stack = 0;
  uint32_t max_depth = 0;
  uint32_t spills = 0;
  for (size_t i = 0; i < count; ++i) {
    const struct expr_node *n = &nodes[order[i]];
    if (n->op == 0u) {
      vals[live_stack++] = n->value;
    } else if (n->op == 5u) {
      vals[live_stack - 1u] = 0u - vals[live_stack - 1u];
    } else {
      uint32_t b = vals[--live_stack];
      uint32_t a = vals[live_stack - 1u];
      if (n->op == 1u)
        vals[live_stack - 1u] = a + b;
      else if (n->op == 2u)
        vals[live_stack - 1u] = a - b;
      else if (n->op == 3u)
        vals[live_stack - 1u] = a * b;
      else
        vals[live_stack - 1u] = a ^ b;
    }
    if ((uint32_t)live_stack > max_depth)
      max_depth = (uint32_t)live_stack;
    if (live_stack > (size_t)budget)
      ++spills;
  }
  return vals[0] ^ (max_depth << 4u) ^ (spills << 12u);
}

uint32_t su_balance_stats(const struct expr_node *nodes, const uint8_t *labels,
                          size_t count) {
  uint32_t equal_nodes = 0;
  uint32_t diff_sum = 0;
  for (size_t i = 0; i < count; ++i) {
    const struct expr_node *n = &nodes[i];
    if (n->op >= 1u && n->op <= 4u) {
      uint8_t l = labels[n->left];
      uint8_t r = labels[n->right];
      if (l == r)
        ++equal_nodes;
      else
        diff_sum += (uint32_t)(l > r ? l - r : r - l);
    }
  }
  return equal_nodes + (diff_sum << 8u);
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)(argc > 0 ? argc : 1) + (uint8_t)argv[0][0];
  struct expr_node nodes[15];
  // Topological order: leaves 0..6, unary 7, inner 8..13, root 14.
  for (size_t i = 0; i < 7u; ++i) {
    nodes[i].op = 0u;
    nodes[i].left = 0xffu;
    nodes[i].right = 0xffu;
    nodes[i].value = seed + (uint32_t)(i * 3u + 1u);
  }
  nodes[7] = (struct expr_node){5u, 6u, 0xffu, 0u};
  nodes[8] = (struct expr_node){1u, 0u, 1u, 0u};
  nodes[9] = (struct expr_node){2u, 2u, 3u, 0u};
  nodes[10] = (struct expr_node){3u, 4u, 5u, 0u};
  nodes[11] = (struct expr_node){1u, 7u, 10u, 0u};
  nodes[12] = (struct expr_node){4u, 8u, 9u, 0u};
  nodes[13] = (struct expr_node){5u, 12u, 0xffu, 0u};
  nodes[14] = (struct expr_node){(uint8_t)(1u + (seed & 3u)), 13u, 11u, 0u};

  uint8_t l_rec[15] = {0};
  uint8_t l_zero[15] = {0};
  uint8_t l_two[15] = {0};
  uint8_t l_one[15] = {0};
  uint8_t l_flat[15] = {0};
  uint8_t l_comm[15] = {0};
  uint8_t swaps[15] = {0};
  uint8_t ord_rec[15] = {0};
  uint8_t ord_iter[15] = {0};

  uint32_t acc = 0;
  acc += su_label_recursive(nodes, 14u, l_rec);
  acc ^= su_label_leaf_zero(nodes, 14u, 1u, l_zero);
  acc += su_label_two_stack(nodes, 14u, l_two);
  acc ^= su_label_one_stack(nodes, 14u, l_one);
  acc += su_label_bottom_up_flat(nodes, 15u, l_flat);
  acc ^= su_label_commutative_cost(nodes, 15u, l_comm, swaps);
  acc += su_peak_regs_naive_left(nodes, 14u);
  size_t len_rec = su_gen_order_recursive(nodes, l_rec, 14u, ord_rec, 0u);
  size_t len_iter = su_gen_order_iterative(nodes, l_flat, 14u, ord_iter);
  acc ^= (uint32_t)len_rec;
  acc += (uint32_t)len_iter;
  acc ^= su_count_spills(nodes, l_rec, 15u, 2u + (uint8_t)(seed & 1u));
  acc += su_eval_schedule(nodes, ord_rec, len_rec, 3u);
  acc ^= su_eval_schedule(nodes, ord_iter, len_iter, 2u);
  acc += su_balance_stats(nodes, l_rec, 15u);
  for (size_t i = 0; i < 15u; ++i)
    acc ^= swaps[i];
  return (int)((acc + (uint32_t)(argv[0][0] == 0)) & 0x7fu);
}
