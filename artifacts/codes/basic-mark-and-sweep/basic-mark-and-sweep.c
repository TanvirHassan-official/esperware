#include <stddef.h>
#include <stdint.h>

#define MS_NIL 0xffffffffu
#define MS_CAP 64u

struct ms_node {
  uint32_t left;
  uint32_t right;
  uint32_t value;
  uint8_t mark;
};

// Contrast: recursive/stack/queue/bitset/tricolor mark, AoS/SoA/word/freelist/lazy sweep, popcount.
uint32_t ms_mark_recursive(struct ms_node *nodes, size_t count, uint32_t idx,
                           uint32_t depth) {
  if (depth == 0 || idx >= count || nodes[idx].mark != 0)
    return 0;
  nodes[idx].mark = 1u;
  uint32_t n = 1u;
  n += ms_mark_recursive(nodes, count, nodes[idx].left, depth - 1u);
  n += ms_mark_recursive(nodes, count, nodes[idx].right, depth - 1u);
  return n;
}

uint32_t ms_mark_dfs_stack(struct ms_node *nodes, size_t count, uint32_t root) {
  uint32_t stack[MS_CAP];
  size_t top = 0;
  uint32_t marked = 0;
  if (root < count)
    stack[top++] = root;
  while (top > 0) {
    uint32_t idx = stack[--top];
    if (idx >= count || nodes[idx].mark != 0)
      continue;
    nodes[idx].mark = 1u;
    marked += 1u;
    if (nodes[idx].right < count && top < MS_CAP)
      stack[top++] = nodes[idx].right;
    if (nodes[idx].left < count && top < MS_CAP)
      stack[top++] = nodes[idx].left;
  }
  return marked;
}

uint32_t ms_mark_bfs_queue(struct ms_node *nodes, size_t count, uint32_t root) {
  uint32_t queue[MS_CAP];
  size_t head = 0;
  size_t tail = 0;
  uint32_t marked = 0;
  if (root < count && nodes[root].mark == 0) {
    nodes[root].mark = 1u;
    queue[tail++] = root;
  }
  while (head < tail) {
    uint32_t idx = queue[head++];
    marked += 1u;
    uint32_t l = nodes[idx].left;
    uint32_t r = nodes[idx].right;
    if (l < count && nodes[l].mark == 0 && tail < MS_CAP) {
      nodes[l].mark = 1u;
      queue[tail++] = l;
    }
    if (r < count && nodes[r].mark == 0 && tail < MS_CAP) {
      nodes[r].mark = 1u;
      queue[tail++] = r;
    }
  }
  return marked;
}

uint32_t ms_mark_bitset_dfs(const struct ms_node *nodes, size_t count,
                            uint32_t root, uint64_t *bits) {
  uint32_t stack[MS_CAP];
  size_t top = 0;
  uint32_t marked = 0;
  if (root < count)
    stack[top++] = root;
  while (top > 0) {
    uint32_t idx = stack[--top];
    if (idx >= count)
      continue;
    uint64_t mask = 1ull << (idx & 63u);
    if ((bits[idx >> 6] & mask) != 0)
      continue;
    bits[idx >> 6] |= mask;
    marked += 1u;
    if (nodes[idx].left < count && top < MS_CAP)
      stack[top++] = nodes[idx].left;
    if (nodes[idx].right < count && top < MS_CAP)
      stack[top++] = nodes[idx].right;
  }
  return marked;
}

// Color encoding: 0=white, 1=grey, 2=black.
uint32_t ms_mark_tricolor_step(const struct ms_node *nodes, size_t count,
                               uint8_t *color, uint32_t budget) {
  uint32_t blackened = 0;
  for (uint32_t step = 0; step < budget; ++step) {
    uint32_t found = MS_NIL;
    for (size_t i = 0; i < count; ++i) {
      if (color[i] == 1u) {
        found = (uint32_t)i;
        break;
      }
    }
    if (found == MS_NIL)
      break;
    color[found] = 2u;
    blackened += 1u;
    uint32_t l = nodes[found].left;
    uint32_t r = nodes[found].right;
    if (l < count && color[l] == 0u)
      color[l] = 1u;
    if (r < count && color[r] == 0u)
      color[r] = 1u;
  }
  return blackened;
}

uint32_t ms_mark_pointer_walk(struct ms_node *nodes, size_t count,
                              const uint32_t *grey, size_t grey_len) {
  uint32_t marked = 0;
  const uint32_t *end = grey + grey_len;
  for (const uint32_t *p = grey; p != end; ++p) {
    uint32_t idx = *p;
    if (idx < count && nodes[idx].mark == 0) {
      nodes[idx].mark = 1u;
      marked += nodes[idx].value;
    }
  }
  return marked;
}

uint32_t ms_sweep_flag_aos(struct ms_node *nodes, size_t count) {
  uint32_t freed = 0;
  for (size_t i = 0; i < count; ++i) {
    if (nodes[i].mark == 0) {
      nodes[i].value = 0;
      freed += 1u;
    } else {
      nodes[i].mark = 0;
    }
  }
  return freed;
}

uint32_t ms_sweep_soa_branchless(uint8_t *marks, uint32_t *values,
                                 size_t count) {
  uint32_t freed = 0;
  for (size_t i = 0; i < count; ++i) {
    uint32_t is_free = (uint32_t)(marks[i] == 0);
    uint32_t keep_mask = (uint32_t)0 - (is_free ^ 1u);
    values[i] &= keep_mask;
    marks[i] = 0;
    freed += is_free;
  }
  return freed;
}

uint32_t ms_sweep_freelist_push(struct ms_node *nodes, size_t count,
                                uint32_t *head_out) {
  uint32_t head = MS_NIL;
  uint32_t free_count = 0;
  for (size_t i = 0; i < count; ++i) {
    if (nodes[i].mark == 0) {
      nodes[i].left = head;
      head = (uint32_t)i;
      free_count += 1u;
    } else {
      nodes[i].mark = 0;
    }
  }
  *head_out = head;
  return free_count;
}

uint32_t ms_sweep_lazy_alloc(uint8_t *marks, size_t count, size_t *cursor) {
  size_t i = *cursor;
  while (i < count) {
    if (marks[i] == 0) {
      marks[i] = 1u;
      *cursor = i + 1u;
      return (uint32_t)i;
    }
    marks[i] = 0;
    i += 1u;
  }
  *cursor = count;
  return MS_NIL;
}

uint32_t ms_sweep_bitset_words(uint64_t *bits, size_t words) {
  uint32_t free_slots = 0;
  for (size_t w = 0; w < words; ++w) {
    uint64_t inv = ~bits[w];
    for (uint32_t b = 0; b < 64u; ++b)
      free_slots += (uint32_t)((inv >> b) & 1ull);
    bits[w] = 0ull;
  }
  return free_slots;
}

uint32_t ms_count_live_popcount(const uint64_t *bits, size_t words) {
  uint32_t total = 0;
  for (size_t w = 0; w < words; ++w) {
    uint64_t x = bits[w];
    x = x - ((x >> 1) & 0x5555555555555555ull);
    x = (x & 0x3333333333333333ull) + ((x >> 2) & 0x3333333333333333ull);
    x = (x + (x >> 4)) & 0x0f0f0f0f0f0f0f0full;
    total += (uint32_t)((x * 0x0101010101010101ull) >> 56);
  }
  return total;
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  struct ms_node nodes_a[MS_CAP];
  struct ms_node nodes_b[MS_CAP];
  struct ms_node nodes_c[MS_CAP];
  uint8_t marks[MS_CAP];
  uint8_t color[MS_CAP];
  uint32_t values[MS_CAP];
  uint64_t bits[1];
  uint32_t grey[8];

  bits[0] = 0ull;
  for (size_t i = 0; i < MS_CAP; ++i) {
    uint32_t l = (i * 2u + 1u + (seed & 3u)) % MS_CAP;
    uint32_t r = (i * 2u + 2u + (seed & 1u)) % MS_CAP;
    struct ms_node n = {l, r, (uint32_t)(i + seed), 0u};
    nodes_a[i] = n;
    nodes_b[i] = n;
    nodes_c[i] = n;
    marks[i] = (uint8_t)((i + seed) & 1u);
    color[i] = 0u;
    values[i] = (uint32_t)(i * 3u + seed);
  }
  for (size_t i = 0; i < 8u; ++i)
    grey[i] = (uint32_t)((i * 7u + seed) % MS_CAP);
  color[seed % MS_CAP] = 1u;

  uint32_t root = seed % MS_CAP;
  uint32_t acc = 0;
  acc += ms_mark_recursive(nodes_a, MS_CAP, root, 6u);
  acc += ms_mark_dfs_stack(nodes_b, MS_CAP, (root + 3u) % MS_CAP);
  acc += ms_mark_bfs_queue(nodes_c, MS_CAP, (root + 5u) % MS_CAP);
  acc += ms_mark_bitset_dfs(nodes_a, MS_CAP, (root + 9u) % MS_CAP, bits);
  acc += ms_count_live_popcount(bits, 1u);
  acc += ms_mark_tricolor_step(nodes_a, MS_CAP, color, 10u);
  acc += ms_mark_pointer_walk(nodes_a, MS_CAP, grey, 8u);
  acc += ms_sweep_flag_aos(nodes_a, MS_CAP);
  acc += ms_sweep_soa_branchless(marks, values, MS_CAP);
  uint32_t fl_head = MS_NIL;
  acc += ms_sweep_freelist_push(nodes_b, MS_CAP, &fl_head);
  acc += (fl_head == MS_NIL ? 0u : fl_head);
  size_t cursor = (size_t)(seed & 7u);
  acc += ms_sweep_lazy_alloc(color, MS_CAP, &cursor);
  acc += ms_sweep_bitset_words(bits, 1u);

  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
