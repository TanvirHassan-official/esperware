#include <stddef.h>
#include <stdint.h>

#define FL_NIL 0xffffffffu
#define FL_CAP 32u

struct fl_block {
  uint32_t offset;
  uint32_t size;
  uint32_t next;
  uint8_t free;
};

// Contrast: first/next/best/worst fit, split, forward/bidirectional coalesce, ordered vs LIFO insert, segregated bins, frag.
uint32_t fl_find_first_fit(const struct fl_block *blocks, uint32_t head,
                           size_t cap, uint32_t req) {
  uint32_t cur = head;
  while (cur < cap) {
    if (blocks[cur].free != 0u && blocks[cur].size >= req)
      return cur;
    cur = blocks[cur].next;
  }
  return FL_NIL;
}

uint32_t fl_find_next_fit(const struct fl_block *blocks, size_t count,
                          uint32_t *cursor, uint32_t req) {
  uint32_t start = *cursor % (uint32_t)count;
  for (size_t step = 0; step < count; ++step) {
    uint32_t idx = (start + (uint32_t)step) % (uint32_t)count;
    if (blocks[idx].free != 0u && blocks[idx].size >= req) {
      *cursor = (idx + 1u) % (uint32_t)count;
      return idx;
    }
  }
  return FL_NIL;
}

uint32_t fl_find_best_fit(const struct fl_block *blocks, size_t count,
                          uint32_t req) {
  uint32_t best = FL_NIL;
  uint32_t best_size = UINT32_MAX;
  for (size_t i = 0; i < count; ++i) {
    if (blocks[i].free != 0u && blocks[i].size >= req &&
        blocks[i].size < best_size) {
      best_size = blocks[i].size;
      best = (uint32_t)i;
    }
  }
  return best;
}

uint32_t fl_find_worst_fit(const struct fl_block *blocks, size_t count,
                           uint32_t req) {
  uint32_t worst = FL_NIL;
  uint32_t worst_size = 0;
  for (size_t i = 0; i < count; ++i) {
    if (blocks[i].free != 0u && blocks[i].size >= req &&
        blocks[i].size >= worst_size) {
      worst_size = blocks[i].size;
      worst = (uint32_t)i;
    }
  }
  return worst;
}

uint32_t fl_split_block(struct fl_block *blocks, size_t *count, size_t cap,
                        uint32_t idx, uint32_t req) {
  if (idx >= *count || blocks[idx].free == 0u || blocks[idx].size < req)
    return FL_NIL;
  blocks[idx].free = 0u;
  uint32_t rem = blocks[idx].size - req;
  if (rem > 0u && *count < cap) {
    uint32_t tail = (uint32_t)(*count);
    *count += 1u;
    blocks[tail].offset = blocks[idx].offset + req;
    blocks[tail].size = rem;
    blocks[tail].next = blocks[idx].next;
    blocks[tail].free = 1u;
    blocks[idx].size = req;
    blocks[idx].next = tail;
    return tail;
  }
  return idx;
}

uint32_t fl_coalesce_next_only(struct fl_block *blocks, size_t cap,
                               uint32_t idx) {
  if (idx >= cap || blocks[idx].free == 0u)
    return 0u;
  uint32_t nxt = blocks[idx].next;
  if (nxt < cap && blocks[nxt].free != 0u &&
      blocks[idx].offset + blocks[idx].size == blocks[nxt].offset) {
    blocks[idx].size += blocks[nxt].size;
    blocks[idx].next = blocks[nxt].next;
    blocks[nxt].size = 0u;
    blocks[nxt].free = 0u;
    return blocks[idx].size;
  }
  return 0u;
}

uint32_t fl_coalesce_bidirectional(struct fl_block *blocks, size_t count,
                                   uint32_t idx) {
  if (idx >= count || blocks[idx].free == 0u)
    return 0u;
  uint32_t merged = blocks[idx].size;
  if (idx + 1u < count && blocks[idx + 1u].free != 0u) {
    merged += blocks[idx + 1u].size;
    blocks[idx].size = merged;
    blocks[idx + 1u].size = 0u;
    blocks[idx + 1u].free = 0u;
  }
  if (idx > 0u && blocks[idx - 1u].free != 0u) {
    blocks[idx - 1u].size += blocks[idx].size;
    merged = blocks[idx - 1u].size;
    blocks[idx].size = 0u;
    blocks[idx].free = 0u;
  }
  return merged;
}

uint32_t fl_insert_addr_ordered(struct fl_block *blocks, size_t cap,
                                uint32_t *head, uint32_t node) {
  if (node >= cap)
    return 0u;
  blocks[node].free = 1u;
  uint32_t steps = 0;
  if (*head == FL_NIL || blocks[node].offset < blocks[*head].offset) {
    blocks[node].next = *head;
    *head = node;
    return 1u;
  }
  uint32_t cur = *head;
  while (blocks[cur].next < cap &&
         blocks[blocks[cur].next].offset < blocks[node].offset &&
         steps < cap) {
    cur = blocks[cur].next;
    steps += 1u;
  }
  blocks[node].next = blocks[cur].next;
  blocks[cur].next = node;
  return steps + 1u;
}

uint32_t fl_insert_lifo_head(struct fl_block *blocks, size_t cap,
                             uint32_t *head, uint32_t node) {
  if (node >= cap)
    return FL_NIL;
  blocks[node].free = 1u;
  blocks[node].next = *head;
  *head = node;
  return *head;
}

uint32_t fl_segregated_bin_index(uint32_t req) {
  if (req <= 8u)
    return 0u;
  if (req <= 16u)
    return 1u;
  if (req <= 32u)
    return 2u;
  if (req <= 64u)
    return 3u;
  if (req <= 128u)
    return 4u;
  return 5u;
}

uint32_t fl_segregated_alloc(uint32_t *bin_mask, uint32_t *bin_heads,
                             uint32_t req) {
  uint32_t bin = fl_segregated_bin_index(req);
  uint32_t eligible = *bin_mask >> bin;
  if (eligible == 0u)
    return FL_NIL;
  while ((eligible & 1u) == 0u) {
    eligible >>= 1;
    bin += 1u;
  }
  uint32_t block = bin_heads[bin];
  *bin_mask &= ~(1u << bin);
  return block;
}

uint32_t fl_compute_external_frag(const struct fl_block *blocks, size_t count) {
  uint32_t total = 0;
  uint32_t largest = 0;
  for (size_t i = 0; i < count; ++i) {
    if (blocks[i].free != 0u) {
      total += blocks[i].size;
      if (blocks[i].size > largest)
        largest = blocks[i].size;
    }
  }
  return total - largest;
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  struct fl_block blocks[FL_CAP];
  size_t count = 16u;
  uint32_t offset = 0;
  for (size_t i = 0; i < count; ++i) {
    uint32_t sz = 8u + ((seed + (uint32_t)i * 7u) % 48u);
    blocks[i].offset = offset;
    blocks[i].size = sz;
    blocks[i].next = (i + 1u < count) ? (uint32_t)(i + 1u) : FL_NIL;
    blocks[i].free = (uint8_t)(((i + seed) & 1u) == 0u);
    offset += sz;
  }

  uint32_t req = 12u + (seed % 24u);
  uint32_t cursor = seed % (uint32_t)count;
  uint32_t acc = 0;
  uint32_t f1 = fl_find_first_fit(blocks, 0u, count, req);
  uint32_t f2 = fl_find_next_fit(blocks, count, &cursor, req);
  uint32_t f3 = fl_find_best_fit(blocks, count, req);
  uint32_t f4 = fl_find_worst_fit(blocks, count, req);
  acc += (f1 == FL_NIL ? 0u : f1) + (f2 == FL_NIL ? 0u : f2);
  acc += (f3 == FL_NIL ? 0u : f3) + (f4 == FL_NIL ? 0u : f4);
  if (f4 != FL_NIL)
    acc += fl_split_block(blocks, &count, FL_CAP, f4, req);
  acc += fl_coalesce_next_only(blocks, count, 2u);
  acc += fl_coalesce_bidirectional(blocks, count, 4u);

  uint32_t free_head = FL_NIL;
  acc += fl_insert_addr_ordered(blocks, count, &free_head, 5u);
  acc += fl_insert_addr_ordered(blocks, count, &free_head, 1u);
  acc += fl_insert_lifo_head(blocks, count, &free_head, 3u);

  uint32_t bin_mask = 0x2au;
  uint32_t bin_heads[6] = {10u, 11u, 12u, 13u, 14u, 15u};
  acc += fl_segregated_bin_index(req);
  uint32_t s = fl_segregated_alloc(&bin_mask, bin_heads, req);
  acc += (s == FL_NIL ? 0u : s);
  acc += fl_compute_external_frag(blocks, count);

  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
