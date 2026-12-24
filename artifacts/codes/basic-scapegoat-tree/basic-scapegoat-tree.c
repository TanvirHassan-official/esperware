#include <stdint.h>
#include <stdlib.h>

// Scapegoat trees store no balance metadata; deep inserts trigger subtree flattening and rebuild.
typedef struct sg_node {
  int32_t key;
  struct sg_node *left;
  struct sg_node *right;
} sg_node;

typedef struct sg_tree {
  sg_node *root;
  uint32_t size;
} sg_tree;

static sg_node *sg_node_new(int32_t key) {
  sg_node *node = malloc(sizeof *node);
  if (node == NULL)
    return NULL;
  node->key = key;
  node->left = NULL;
  node->right = NULL;
  return node;
}

static uint32_t sg_subtree_size(const sg_node *node) {
  if (node == NULL)
    return 0u;
  return 1u + sg_subtree_size(node->left) + sg_subtree_size(node->right);
}

static int sg_depth_exceeds_bound(uint32_t depth, uint32_t size) {
  if (depth > 38u)
    return 1;
  uint64_t lhs = 1u;
  uint64_t rhs = (uint64_t)size;
  for (uint32_t i = 0u; i < depth; ++i) {
    lhs *= 3u;
    rhs *= 2u;
  }
  return lhs > rhs;
}

static uint32_t sg_flatten_inorder(sg_node *node, sg_node **out, uint32_t idx) {
  if (node == NULL)
    return idx;
  idx = sg_flatten_inorder(node->left, out, idx);
  out[idx++] = node;
  return sg_flatten_inorder(node->right, out, idx);
}

static sg_node *sg_build_balanced(sg_node **nodes, uint32_t lo, uint32_t hi) {
  if (lo >= hi)
    return NULL;
  uint32_t mid = lo + (hi - lo) / 2u;
  sg_node *root = nodes[mid];
  root->left = sg_build_balanced(nodes, lo, mid);
  root->right = sg_build_balanced(nodes, mid + 1u, hi);
  return root;
}

static sg_node *sg_rebuild_subtree(sg_node *node, uint32_t count) {
  sg_node **buf = malloc((size_t)count * sizeof *buf);
  if (buf == NULL)
    return node;
  uint32_t filled = sg_flatten_inorder(node, buf, 0u);
  sg_node *rebuilt = sg_build_balanced(buf, 0u, filled);
  free(buf);
  return rebuilt;
}

static void sg_rebalance_path(sg_tree *tree, sg_node **path, uint32_t depth) {
  uint32_t child_size = 1u;
  for (uint32_t i = depth; i > 0u; --i) {
    sg_node *parent = path[i - 1u];
    sg_node *child = path[i];
    sg_node *sibling = parent->left == child ? parent->right : parent->left;
    uint32_t parent_size = 1u + child_size + sg_subtree_size(sibling);
    if (3u * child_size > 2u * parent_size) {
      sg_node *rebuilt = sg_rebuild_subtree(parent, parent_size);
      if (i == 1u) {
        tree->root = rebuilt;
      } else {
        sg_node *grand = path[i - 2u];
        if (grand->left == parent)
          grand->left = rebuilt;
        else
          grand->right = rebuilt;
      }
      return;
    }
    child_size = parent_size;
  }
}

void sg_insert(sg_tree *tree, int32_t key) {
  sg_node *path[64];
  uint32_t depth = 0u;
  sg_node *cur = tree->root;
  sg_node *parent = NULL;
  while (cur != NULL && depth < 63u) {
    path[depth++] = cur;
    parent = cur;
    if (key < cur->key)
      cur = cur->left;
    else if (key > cur->key)
      cur = cur->right;
    else
      return;
  }
  if (cur != NULL)
    return;
  sg_node *added = sg_node_new(key);
  if (added == NULL)
    return;
  if (parent == NULL) {
    tree->root = added;
    tree->size = 1u;
    return;
  }
  if (key < parent->key)
    parent->left = added;
  else
    parent->right = added;
  path[depth] = added;
  tree->size += 1u;
  if (sg_depth_exceeds_bound(depth, tree->size))
    sg_rebalance_path(tree, path, depth);
}

int sg_contains_iterative(const sg_node *node, int32_t key) {
  while (node != NULL) {
    if (key == node->key)
      return 1;
    node = key < node->key ? node->left : node->right;
  }
  return 0;
}

uint32_t sg_height(const sg_node *node) {
  if (node == NULL)
    return 0u;
  uint32_t left = sg_height(node->left);
  uint32_t right = sg_height(node->right);
  return 1u + (left > right ? left : right);
}

void sg_free(sg_node *node) {
  if (node == NULL)
    return;
  sg_free(node->left);
  sg_free(node->right);
  free(node);
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;
  if (argv[0][0])
    seed += (uint32_t)(unsigned char)argv[0][0];

  sg_tree tree = {NULL, 0u};
  for (uint32_t i = 0u; i < 48u; ++i) {
    int32_t key = (int32_t)((i * 29u + seed) % 89u);
    sg_insert(&tree, key);
  }

  int hits = 0;
  for (int32_t k = 0; k < 89; k += 5)
    hits += sg_contains_iterative(tree.root, k);

  uint32_t h = sg_height(tree.root);
  uint32_t result = tree.size + h + (uint32_t)hits;
  sg_free(tree.root);
  return (int)(result & 0x7fu) + (argv[0][0] == 0);
}
