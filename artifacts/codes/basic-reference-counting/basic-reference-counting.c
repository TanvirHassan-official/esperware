#include <stddef.h>
#include <stdint.h>

#define RC_NIL 0xffffffffu
#define RC_CAP 32u
#define RC_SAT_MAX 15u

struct rc_node {
  uint32_t refcount;
  uint32_t child;
  uint32_t payload;
  uint8_t alive;
};

struct rc_bin_node {
  uint32_t refcount;
  uint32_t left;
  uint32_t right;
  uint32_t payload;
  uint8_t alive;
};

struct rc_delta {
  uint32_t idx;
  int32_t delta;
};

// Contrast: checked vs saturating retain, eager vs branchless vs deferred ZCT, iter/rec/stack release, SoA, coalescing, cycles.
uint32_t rc_retain_checked(struct rc_node *nodes, size_t count, uint32_t idx) {
  if (idx >= count || nodes[idx].alive == 0)
    return 0;
  if (nodes[idx].refcount == UINT32_MAX)
    return nodes[idx].refcount;
  nodes[idx].refcount += 1u;
  return nodes[idx].refcount;
}

uint32_t rc_retain_saturating(uint32_t *counts, size_t count, uint32_t idx) {
  if (idx >= count)
    return 0;
  uint32_t c = counts[idx];
  uint32_t next = c < RC_SAT_MAX ? c + 1u : RC_SAT_MAX;
  counts[idx] = next;
  return next;
}

uint32_t rc_release_eager(struct rc_node *nodes, size_t count, uint32_t idx) {
  if (idx >= count || nodes[idx].alive == 0 || nodes[idx].refcount == 0)
    return 0;
  nodes[idx].refcount -= 1u;
  if (nodes[idx].refcount == 0) {
    nodes[idx].alive = 0;
    uint32_t dropped = nodes[idx].payload;
    nodes[idx].payload = 0;
    return dropped + 1u;
  }
  return 0;
}

uint32_t rc_release_branchless(struct rc_node *nodes, size_t count,
                               uint32_t idx) {
  if (idx >= count)
    return 0;
  uint32_t active = (uint32_t)(nodes[idx].alive != 0 && nodes[idx].refcount > 0);
  uint32_t next = nodes[idx].refcount - active;
  uint32_t dead_now = active & (uint32_t)(next == 0);
  uint32_t keep_mask = (uint32_t)0 - (dead_now ^ 1u);
  nodes[idx].refcount = next;
  nodes[idx].alive = (uint8_t)((uint32_t)nodes[idx].alive & (dead_now ^ 1u));
  uint32_t dropped = nodes[idx].payload & ((uint32_t)0 - dead_now);
  nodes[idx].payload &= keep_mask;
  return dropped + dead_now;
}

uint32_t rc_release_chain_iter(struct rc_node *nodes, size_t count,
                               uint32_t root, uint32_t limit) {
  uint32_t freed = 0;
  uint32_t cur = root;
  uint32_t steps = 0;
  while (cur < count && steps < limit && nodes[cur].alive != 0 &&
         nodes[cur].refcount > 0) {
    nodes[cur].refcount -= 1u;
    if (nodes[cur].refcount != 0)
      break;
    nodes[cur].alive = 0;
    freed += nodes[cur].payload + 1u;
    cur = nodes[cur].child;
    steps += 1u;
  }
  return freed;
}

uint32_t rc_release_chain_rec(struct rc_node *nodes, size_t count, uint32_t idx,
                              uint32_t depth) {
  if (depth == 0 || idx >= count || nodes[idx].alive == 0 ||
      nodes[idx].refcount == 0)
    return 0;
  nodes[idx].refcount -= 1u;
  if (nodes[idx].refcount != 0)
    return 0;
  nodes[idx].alive = 0;
  uint32_t freed = nodes[idx].payload + 1u;
  return freed + rc_release_chain_rec(nodes, count, nodes[idx].child, depth - 1u);
}

uint32_t rc_release_tree_stack(struct rc_bin_node *nodes, size_t count,
                               uint32_t root) {
  uint32_t stack[RC_CAP];
  size_t top = 0;
  uint32_t freed = 0;
  if (root < count)
    stack[top++] = root;
  while (top > 0) {
    uint32_t idx = stack[--top];
    if (idx >= count || nodes[idx].alive == 0 || nodes[idx].refcount == 0)
      continue;
    nodes[idx].refcount -= 1u;
    if (nodes[idx].refcount == 0) {
      nodes[idx].alive = 0;
      freed += nodes[idx].payload + 1u;
      if (nodes[idx].left < count && top < RC_CAP)
        stack[top++] = nodes[idx].left;
      if (nodes[idx].right < count && top < RC_CAP)
        stack[top++] = nodes[idx].right;
    }
  }
  return freed;
}

uint32_t rc_retain_soa(uint32_t *refcounts, uint8_t *alive, size_t count,
                       const uint32_t *indices, size_t ops) {
  uint32_t sum = 0;
  for (size_t i = 0; i < ops; ++i) {
    uint32_t idx = indices[i];
    if (idx < count && alive[idx] != 0 && refcounts[idx] < UINT32_MAX) {
      refcounts[idx] += 1u;
      sum += refcounts[idx];
    }
  }
  return sum;
}

size_t rc_zct_enqueue_zero(const struct rc_node *nodes, size_t count,
                           uint32_t *zct, size_t zct_cap) {
  size_t len = 0;
  for (size_t i = 0; i < count && len < zct_cap; ++i) {
    if (nodes[i].alive != 0 && nodes[i].refcount == 0)
      zct[len++] = (uint32_t)i;
  }
  return len;
}

uint32_t rc_zct_reconcile(struct rc_node *nodes, size_t count,
                          const uint32_t *zct, size_t zct_len) {
  uint32_t reclaimed = 0;
  for (size_t i = 0; i < zct_len; ++i) {
    uint32_t idx = zct[i];
    if (idx < count && nodes[idx].alive != 0 && nodes[idx].refcount == 0) {
      nodes[idx].alive = 0;
      reclaimed += nodes[idx].payload + 1u;
      nodes[idx].payload = 0;
    }
  }
  return reclaimed;
}

uint32_t rc_coalesce_delta(uint32_t *refcounts, size_t count,
                           const struct rc_delta *log, size_t log_len) {
  uint32_t zeros = 0;
  for (size_t i = 0; i < log_len; ++i) {
    uint32_t idx = log[i].idx;
    if (idx >= count)
      continue;
    int32_t d = log[i].delta;
    if (d > 0 && refcounts[idx] < UINT32_MAX - (uint32_t)d)
      refcounts[idx] += (uint32_t)d;
    else if (d < 0) {
      uint32_t sub = (uint32_t)(-(int64_t)d);
      refcounts[idx] = refcounts[idx] > sub ? refcounts[idx] - sub : 0u;
    }
  }
  for (size_t i = 0; i < count; ++i)
    zeros += (uint32_t)(refcounts[i] == 0);
  return zeros;
}

uint32_t rc_sweep_cycle_colors(struct rc_node *nodes, size_t count,
                               uint32_t start) {
  uint32_t trial[RC_CAP];
  for (size_t i = 0; i < count; ++i)
    trial[i] = nodes[i].refcount;
  for (size_t i = 0; i < count; ++i) {
    uint32_t c = nodes[i].child;
    if (nodes[i].alive != 0 && c < count && trial[c] > 0)
      trial[c] -= 1u;
  }
  uint32_t cyclic_dead = 0;
  for (size_t step = 0; step < count; ++step) {
    uint32_t idx = (start + (uint32_t)step) % (uint32_t)count;
    if (nodes[idx].alive != 0 && trial[idx] == 0) {
      nodes[idx].alive = 0;
      cyclic_dead += 1u;
    }
  }
  return cyclic_dead;
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  struct rc_node nodes[RC_CAP];
  struct rc_bin_node tree[RC_CAP];
  uint32_t sat_counts[RC_CAP];
  uint32_t soa_rc[RC_CAP];
  uint8_t soa_alive[RC_CAP];
  uint32_t zct[RC_CAP];
  uint32_t ops[16];
  struct rc_delta deltas[16];

  for (size_t i = 0; i < RC_CAP; ++i) {
    nodes[i].refcount = (uint32_t)((i + seed) % 4u);
    nodes[i].child = i + 1u < RC_CAP ? (uint32_t)(i + 1u) : 0u;
    nodes[i].payload = (uint32_t)((i * 3u + seed) & 0x1fu);
    nodes[i].alive = 1u;

    tree[i].refcount = 1u + (uint32_t)((i + seed) & 1u);
    tree[i].left = (2u * i + 1u < RC_CAP) ? (uint32_t)(2u * i + 1u) : RC_NIL;
    tree[i].right = (2u * i + 2u < RC_CAP) ? (uint32_t)(2u * i + 2u) : RC_NIL;
    tree[i].payload = (uint32_t)(i + (seed & 7u));
    tree[i].alive = 1u;

    sat_counts[i] = (uint32_t)(RC_SAT_MAX - (i % 5u));
    soa_rc[i] = (uint32_t)((i + seed) % 3u);
    soa_alive[i] = (uint8_t)(i % 7u != 0u);
  }
  for (size_t i = 0; i < 16u; ++i) {
    ops[i] = (uint32_t)((i * 3u + seed) % RC_CAP);
    deltas[i].idx = (uint32_t)((i * 5u + seed) % RC_CAP);
    deltas[i].delta = (i & 1u) ? 1 : -1;
  }

  uint32_t acc = 0;
  uint32_t p = seed % RC_CAP;
  acc += rc_retain_checked(nodes, RC_CAP, p);
  acc += rc_retain_saturating(sat_counts, RC_CAP, p);
  acc += rc_release_eager(nodes, RC_CAP, (p + 1u) % RC_CAP);
  acc += rc_release_branchless(nodes, RC_CAP, (p + 2u) % RC_CAP);
  acc += rc_release_chain_iter(nodes, RC_CAP, (p + 3u) % RC_CAP, 8u);
  acc += rc_release_chain_rec(nodes, RC_CAP, (p + 7u) % RC_CAP, 6u);
  acc += rc_release_tree_stack(tree, RC_CAP, 0u);
  acc += rc_retain_soa(soa_rc, soa_alive, RC_CAP, ops, 16u);
  size_t zlen = rc_zct_enqueue_zero(nodes, RC_CAP, zct, RC_CAP);
  acc += (uint32_t)zlen;
  acc += rc_zct_reconcile(nodes, RC_CAP, zct, zlen);
  acc += rc_coalesce_delta(soa_rc, RC_CAP, deltas, 16u);
  acc += rc_sweep_cycle_colors(nodes, RC_CAP, p);

  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
