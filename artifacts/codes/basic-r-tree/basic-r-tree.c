#include <stddef.h>
#include <stdint.h>

typedef struct {
  int32_t min_x;
  int32_t min_y;
  int32_t max_x;
  int32_t max_y;
} RBox;

typedef struct {
  RBox box;
  int32_t children[4];
  uint32_t count;
  uint32_t is_leaf;
} RNode;

typedef struct {
  RNode nodes[64];
  uint32_t count;
} RTree;

// Bounding-box helpers, split heuristics, and stack-based queries contrast branch, arithmetic, and traversal lowering.
uint64_t rbox_area(RBox b) {
  int64_t dx = (int64_t)b.max_x - (int64_t)b.min_x;
  int64_t dy = (int64_t)b.max_y - (int64_t)b.min_y;
  if (dx <= 0 || dy <= 0)
    return 0;
  return (uint64_t)dx * (uint64_t)dy;
}

RBox rbox_union(RBox a, RBox b) {
  RBox out;
  out.min_x = a.min_x < b.min_x ? a.min_x : b.min_x;
  out.min_y = a.min_y < b.min_y ? a.min_y : b.min_y;
  out.max_x = a.max_x > b.max_x ? a.max_x : b.max_x;
  out.max_y = a.max_y > b.max_y ? a.max_y : b.max_y;
  return out;
}

RBox rbox_union_branchless(RBox a, RBox b) {
  RBox out;
  uint32_t mx = (uint32_t)-(int32_t)(a.min_x < b.min_x);
  uint32_t my = (uint32_t)-(int32_t)(a.min_y < b.min_y);
  uint32_t xx = (uint32_t)-(int32_t)(a.max_x > b.max_x);
  uint32_t xy = (uint32_t)-(int32_t)(a.max_y > b.max_y);
  out.min_x = (int32_t)(((uint32_t)a.min_x & mx) | ((uint32_t)b.min_x & ~mx));
  out.min_y = (int32_t)(((uint32_t)a.min_y & my) | ((uint32_t)b.min_y & ~my));
  out.max_x = (int32_t)(((uint32_t)a.max_x & xx) | ((uint32_t)b.max_x & ~xx));
  out.max_y = (int32_t)(((uint32_t)a.max_y & xy) | ((uint32_t)b.max_y & ~xy));
  return out;
}

uint32_t rbox_overlaps(RBox a, RBox b) {
  if (a.max_x < b.min_x || b.max_x < a.min_x)
    return 0;
  if (a.max_y < b.min_y || b.max_y < a.min_y)
    return 0;
  return 1;
}

uint64_t rbox_enlargement(RBox base, RBox add) {
  RBox merged = rbox_union(base, add);
  uint64_t a_merged = rbox_area(merged);
  uint64_t a_base = rbox_area(base);
  return a_merged > a_base ? a_merged - a_base : 0;
}

uint64_t rbox_overlap_area(RBox a, RBox b) {
  int32_t min_x = a.min_x > b.min_x ? a.min_x : b.min_x;
  int32_t max_x = a.max_x < b.max_x ? a.max_x : b.max_x;
  int32_t min_y = a.min_y > b.min_y ? a.min_y : b.min_y;
  int32_t max_y = a.max_y < b.max_y ? a.max_y : b.max_y;
  int64_t dx = (int64_t)max_x - (int64_t)min_x;
  int64_t dy = (int64_t)max_y - (int64_t)min_y;
  if (dx <= 0 || dy <= 0)
    return 0;
  return (uint64_t)dx * (uint64_t)dy;
}

uint64_t rbox_margin(RBox b) {
  int64_t dx = (int64_t)b.max_x - (int64_t)b.min_x;
  int64_t dy = (int64_t)b.max_y - (int64_t)b.min_y;
  uint64_t wx = dx > 0 ? (uint64_t)dx : 0;
  uint64_t wy = dy > 0 ? (uint64_t)dy : 0;
  return wx + wy;
}

uint64_t rbox_min_dist2(RBox b, int32_t px, int32_t py) {
  int64_t dx = 0;
  int64_t dy = 0;
  if (px < b.min_x)
    dx = (int64_t)b.min_x - (int64_t)px;
  else if (px > b.max_x)
    dx = (int64_t)px - (int64_t)b.max_x;
  if (py < b.min_y)
    dy = (int64_t)b.min_y - (int64_t)py;
  else if (py > b.max_y)
    dy = (int64_t)py - (int64_t)b.max_y;
  return (uint64_t)dx * (uint64_t)dx + (uint64_t)dy * (uint64_t)dy;
}

uint32_t rtree_choose_min_enlargement(const RTree *t, uint32_t node_idx, RBox item) {
  const RNode *n = &t->nodes[node_idx];
  uint32_t best = 0;
  uint64_t best_enl = UINT64_MAX;
  uint64_t best_area = UINT64_MAX;
  for (uint32_t i = 0; i < n->count; ++i) {
    uint32_t child = (uint32_t)n->children[i];
    uint64_t enl = rbox_enlargement(t->nodes[child].box, item);
    uint64_t area = rbox_area(t->nodes[child].box);
    if (enl < best_enl || (enl == best_enl && area < best_area)) {
      best_enl = enl;
      best_area = area;
      best = child;
    }
  }
  return best;
}

uint32_t rtree_choose_min_overlap(const RTree *t, uint32_t node_idx, RBox item) {
  const RNode *n = &t->nodes[node_idx];
  uint32_t best = 0;
  uint64_t best_delta = UINT64_MAX;
  uint64_t best_enl = UINT64_MAX;
  for (uint32_t i = 0; i < n->count; ++i) {
    uint32_t ci = (uint32_t)n->children[i];
    RBox orig = t->nodes[ci].box;
    RBox grown = rbox_union(orig, item);
    uint64_t delta = 0;
    for (uint32_t j = 0; j < n->count; ++j) {
      if (i == j)
        continue;
      RBox sib = t->nodes[(uint32_t)n->children[j]].box;
      uint64_t after = rbox_overlap_area(grown, sib);
      uint64_t before = rbox_overlap_area(orig, sib);
      delta += after > before ? after - before : 0;
    }
    uint64_t enl = rbox_area(grown) - rbox_area(orig);
    if (delta < best_delta || (delta == best_delta && enl < best_enl)) {
      best_delta = delta;
      best_enl = enl;
      best = ci;
    }
  }
  return best;
}

uint64_t rtree_split_quadratic_seeds(const RBox *items, uint32_t count,
                                     uint32_t *seed_a, uint32_t *seed_b) {
  uint64_t max_waste = 0;
  uint32_t best_i = 0;
  uint32_t best_j = count > 1 ? 1u : 0u;
  for (uint32_t i = 0; i < count; ++i) {
    uint64_t ai = rbox_area(items[i]);
    for (uint32_t j = i + 1; j < count; ++j) {
      uint64_t combined = rbox_area(rbox_union(items[i], items[j]));
      uint64_t aj = rbox_area(items[j]);
      uint64_t parts = ai + aj;
      uint64_t waste = combined > parts ? combined - parts : 0;
      if (waste > max_waste) {
        max_waste = waste;
        best_i = i;
        best_j = j;
      }
    }
  }
  *seed_a = best_i;
  *seed_b = best_j;
  return max_waste;
}

uint32_t rtree_search_stack(const RTree *t, uint32_t root, RBox query) {
  uint32_t stack[64];
  uint32_t sp = 0;
  uint32_t hits = 0;
  if (root >= t->count)
    return 0;
  stack[sp++] = root;
  while (sp > 0) {
    uint32_t idx = stack[--sp];
    const RNode *n = &t->nodes[idx];
    if (!rbox_overlaps(n->box, query))
      continue;
    if (n->is_leaf) {
      hits += n->count;
    } else {
      for (uint32_t i = 0; i < n->count && sp < 64; ++i)
        stack[sp++] = (uint32_t)n->children[i];
    }
  }
  return hits;
}

uint64_t rtree_knn_stack(const RTree *t, uint32_t root, int32_t px, int32_t py) {
  uint32_t stack[64];
  uint32_t sp = 0;
  uint64_t best = UINT64_MAX;
  if (root >= t->count)
    return best;
  stack[sp++] = root;
  while (sp > 0) {
    uint32_t idx = stack[--sp];
    const RNode *n = &t->nodes[idx];
    uint64_t d2 = rbox_min_dist2(n->box, px, py);
    if (d2 >= best)
      continue;
    if (n->is_leaf) {
      best = d2;
    } else {
      for (uint32_t i = 0; i < n->count && sp < 64; ++i)
        stack[sp++] = (uint32_t)n->children[i];
    }
  }
  return best;
}

int main(int argc, char **argv) {
  RBox items[16];
  RTree tree;
  uint32_t seed_a = 0;
  uint32_t seed_b = 0;
  int32_t base = (int32_t)(argc & 15) - 4;
  for (uint32_t i = 0; i < 16; ++i) {
    int32_t x = (int32_t)((i * 7u + (uint32_t)argc) & 31u) + base;
    int32_t y = (int32_t)((i * 11u + (uint32_t)argc * 3u) & 31u) + base;
    items[i].min_x = x;
    items[i].min_y = y;
    items[i].max_x = x + (int32_t)((i & 3u) + 2u);
    items[i].max_y = y + (int32_t)(((i + 1u) & 3u) + 2u);
  }
  tree.count = 21;
  for (uint32_t i = 0; i < 16; ++i) {
    tree.nodes[i].box = items[i];
    tree.nodes[i].count = 1;
    tree.nodes[i].is_leaf = 1;
    for (uint32_t c = 0; c < 4; ++c)
      tree.nodes[i].children[c] = -1;
  }
  for (uint32_t g = 0; g < 4; ++g) {
    uint32_t ni = 16 + g;
    RBox b = items[g * 4];
    for (uint32_t c = 0; c < 4; ++c) {
      uint32_t ci = g * 4 + c;
      b = rbox_union(b, items[ci]);
      tree.nodes[ni].children[c] = (int32_t)ci;
    }
    tree.nodes[ni].box = b;
    tree.nodes[ni].count = 4;
    tree.nodes[ni].is_leaf = 0;
  }
  RBox root_box = tree.nodes[16].box;
  for (uint32_t g = 0; g < 4; ++g) {
    root_box = rbox_union_branchless(root_box, tree.nodes[16 + g].box);
    tree.nodes[20].children[g] = (int32_t)(16 + g);
  }
  tree.nodes[20].box = root_box;
  tree.nodes[20].count = 4;
  tree.nodes[20].is_leaf = 0;

  RBox query = {base + 4, base + 4, base + 20, base + 18};
  uint64_t acc = 0;
  acc += rbox_area(root_box);
  acc += rbox_enlargement(tree.nodes[16].box, query);
  acc += rbox_overlap_area(tree.nodes[16].box, tree.nodes[17].box);
  acc += rbox_margin(root_box);
  acc += rbox_overlaps(tree.nodes[16].box, query);
  acc += rbox_min_dist2(query, base + 2, base + 25);
  acc += rtree_choose_min_enlargement(&tree, 20, query);
  acc += rtree_choose_min_overlap(&tree, 20, query);
  acc += rtree_split_quadratic_seeds(items, 16, &seed_a, &seed_b);
  acc += seed_a + seed_b;
  acc += rtree_search_stack(&tree, 20, query);
  acc += rtree_knn_stack(&tree, 20, base + 9, base + 13);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
