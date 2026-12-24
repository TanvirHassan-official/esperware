#include <stddef.h>
#include <stdint.h>

#define BUDDY_MAX_ORDER 6u
#define BUDDY_LEVELS 7u
#define BUDDY_LEAVES 64u
#define BUDDY_TREE_LEN 127u
#define BUDDY_NIL 0xffffffffu

// Contrast: loop vs branchless order, list split vs tree walk, iter vs rec coalesce, bitset scan, internal frag.
uint32_t buddy_order_for_size_loop(uint32_t req) {
  uint32_t order = 0;
  uint32_t size = 1u;
  while (size < req && order < BUDDY_MAX_ORDER) {
    size <<= 1;
    order += 1u;
  }
  return order;
}

uint32_t buddy_order_for_size_bithack(uint32_t req) {
  if (req <= 1u)
    return 0u;
  uint32_t v = req - 1u;
  v |= v >> 1;
  v |= v >> 2;
  v |= v >> 4;
  v |= v >> 8;
  v |= v >> 16;
  uint32_t order = 0;
  while (v > 0u) {
    v >>= 1;
    order += 1u;
  }
  return order > BUDDY_MAX_ORDER ? BUDDY_MAX_ORDER : order;
}

uint32_t buddy_index_xor(uint32_t block_idx, uint32_t order) {
  return block_idx ^ (1u << order);
}

uint32_t buddy_is_aligned_mask(uint32_t block_idx, uint32_t order) {
  uint32_t mask = (1u << order) - 1u;
  return (uint32_t)((block_idx & mask) == 0u);
}

uint32_t buddy_find_free_bitset_scan(uint64_t free_mask) {
  if (free_mask == 0ull)
    return BUDDY_NIL;
  uint32_t bit = 0;
  while (((free_mask >> bit) & 1ull) == 0ull)
    bit += 1u;
  return bit;
}

uint32_t buddy_split_bitset(uint64_t *levels, uint32_t req_order) {
  if (req_order > BUDDY_MAX_ORDER)
    return BUDDY_NIL;
  uint32_t ord = req_order;
  while (ord <= BUDDY_MAX_ORDER && levels[ord] == 0ull)
    ord += 1u;
  if (ord > BUDDY_MAX_ORDER)
    return BUDDY_NIL;
  uint32_t slot = buddy_find_free_bitset_scan(levels[ord]);
  levels[ord] &= ~(1ull << slot);
  while (ord > req_order) {
    ord -= 1u;
    slot <<= 1;
    levels[ord] |= (1ull << (slot + 1u));
  }
  return slot << req_order;
}

uint32_t buddy_alloc_split_list(uint32_t *free_head, uint32_t *next_node,
                                uint32_t req_order) {
  uint32_t ord = req_order;
  while (ord <= BUDDY_MAX_ORDER && free_head[ord] == BUDDY_NIL)
    ord += 1u;
  if (ord > BUDDY_MAX_ORDER)
    return BUDDY_NIL;
  uint32_t idx = free_head[ord];
  free_head[ord] = next_node[idx];
  while (ord > req_order) {
    ord -= 1u;
    uint32_t buddy = idx + (1u << ord);
    next_node[buddy] = free_head[ord];
    free_head[ord] = buddy;
  }
  return idx;
}

uint32_t buddy_free_coalesce_iter(uint64_t *levels, uint32_t block_idx,
                                  uint32_t order) {
  uint32_t slot = block_idx >> order;
  while (order < BUDDY_MAX_ORDER) {
    uint32_t mate = slot ^ 1u;
    uint64_t mate_bit = 1ull << mate;
    if ((levels[order] & mate_bit) == 0ull)
      break;
    levels[order] &= ~mate_bit;
    slot >>= 1;
    order += 1u;
  }
  levels[order] |= (1ull << slot);
  return order;
}

uint32_t buddy_free_coalesce_rec(uint64_t *levels, uint32_t slot,
                                 uint32_t order) {
  if (order >= BUDDY_MAX_ORDER) {
    levels[order] |= (1ull << slot);
    return order;
  }
  uint32_t mate = slot ^ 1u;
  uint64_t mate_bit = 1ull << mate;
  if ((levels[order] & mate_bit) == 0ull) {
    levels[order] |= (1ull << slot);
    return order;
  }
  levels[order] &= ~mate_bit;
  return buddy_free_coalesce_rec(levels, slot >> 1, order + 1u);
}

// Tree state encoding: 0=free, 1=split, 2=used.
uint32_t buddy_alloc_tree_walk(uint8_t *tree, uint32_t req_order) {
  uint32_t target_level = BUDDY_MAX_ORDER - req_order;
  uint32_t level_start = (1u << target_level) - 1u;
  uint32_t level_count = 1u << target_level;
  for (uint32_t i = 0; i < level_count; ++i) {
    uint32_t node = level_start + i;
    if (tree[node] != 0u)
      continue;
    uint32_t ok = 1u;
    uint32_t p = node;
    while (p > 0u) {
      p = (p - 1u) >> 1;
      if (tree[p] == 2u) {
        ok = 0u;
        break;
      }
    }
    if (ok) {
      tree[node] = 2u;
      p = node;
      while (p > 0u) {
        p = (p - 1u) >> 1;
        tree[p] = 1u;
      }
      return i << req_order;
    }
  }
  return BUDDY_NIL;
}

uint32_t buddy_tree_update_parents(uint8_t *tree, uint32_t node) {
  uint32_t merged = 0;
  while (node > 0u) {
    uint32_t parent = (node - 1u) >> 1;
    uint32_t left = parent * 2u + 1u;
    uint32_t right = left + 1u;
    if (tree[left] == 0u && tree[right] == 0u) {
      tree[parent] = 0u;
      merged += 1u;
    } else if (tree[left] == 2u && tree[right] == 2u) {
      tree[parent] = 2u;
    } else {
      tree[parent] = 1u;
    }
    node = parent;
  }
  return merged;
}

uint32_t buddy_internal_frag(const uint32_t *reqs, size_t count) {
  uint32_t waste = 0;
  for (size_t i = 0; i < count; ++i) {
    uint32_t order = buddy_order_for_size_bithack(reqs[i]);
    uint32_t granted = 1u << order;
    waste += granted > reqs[i] ? granted - reqs[i] : 0u;
  }
  return waste;
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  uint64_t levels[BUDDY_LEVELS];
  uint32_t free_head[BUDDY_LEVELS];
  uint32_t next_node[BUDDY_LEAVES];
  uint8_t tree[BUDDY_TREE_LEN];
  uint32_t reqs[12];

  for (size_t i = 0; i < BUDDY_LEVELS; ++i) {
    levels[i] = 0ull;
    free_head[i] = BUDDY_NIL;
  }
  levels[BUDDY_MAX_ORDER] = 1ull;
  free_head[BUDDY_MAX_ORDER] = 0u;
  for (size_t i = 0; i < BUDDY_LEAVES; ++i)
    next_node[i] = BUDDY_NIL;
  for (size_t i = 0; i < BUDDY_TREE_LEN; ++i)
    tree[i] = 0u;
  for (size_t i = 0; i < 12u; ++i)
    reqs[i] = 1u + ((seed + (uint32_t)i * 5u) % 24u);

  uint32_t acc = 0;
  uint32_t o1 = buddy_order_for_size_loop(reqs[0]);
  uint32_t o2 = buddy_order_for_size_bithack(reqs[1]);
  acc += o1 + o2;
  uint32_t b1 = buddy_split_bitset(levels, 2u);
  uint32_t b2 = buddy_split_bitset(levels, 3u);
  acc += (b1 == BUDDY_NIL ? 0u : b1) + (b2 == BUDDY_NIL ? 0u : b2);
  acc += buddy_index_xor(b1 == BUDDY_NIL ? 0u : b1, 2u);
  acc += buddy_is_aligned_mask(b2 == BUDDY_NIL ? 0u : b2, 3u);
  acc += buddy_find_free_bitset_scan(levels[2]);
  if (b1 != BUDDY_NIL)
    acc += buddy_free_coalesce_iter(levels, b1, 2u);
  if (b2 != BUDDY_NIL)
    acc += buddy_free_coalesce_rec(levels, b2 >> 3, 3u);
  uint32_t l1 = buddy_alloc_split_list(free_head, next_node, 1u);
  uint32_t l2 = buddy_alloc_split_list(free_head, next_node, 2u);
  acc += (l1 == BUDDY_NIL ? 0u : l1) + (l2 == BUDDY_NIL ? 0u : l2);
  uint32_t t1 = buddy_alloc_tree_walk(tree, 2u);
  acc += (t1 == BUDDY_NIL ? 0u : t1);
  uint32_t leaf = (1u << (BUDDY_MAX_ORDER - 2u)) - 1u;
  tree[leaf] = 0u;
  acc += buddy_tree_update_parents(tree, leaf);
  acc += buddy_internal_frag(reqs, 12u);

  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
