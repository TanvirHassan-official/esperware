#include <stdint.h>
#include <stdlib.h>

// Recursive and iterative forms build the same tree shape from the same keys.
struct bst_node {
  int32_t key;
  struct bst_node *left;
  struct bst_node *right;
};

struct bst_node *node_new(int32_t key) {
  struct bst_node *node = malloc(sizeof *node);
  if (node == NULL)
    return NULL;
  node->key = key;
  node->left = NULL;
  node->right = NULL;
  return node;
}

struct bst_node *insert_recursive(struct bst_node *node, int32_t key) {
  if (node == NULL)
    return node_new(key);
  if (key < node->key)
    node->left = insert_recursive(node->left, key);
  else if (key > node->key)
    node->right = insert_recursive(node->right, key);
  return node;
}

struct bst_node *insert_iterative(struct bst_node *root, int32_t key) {
  if (root == NULL)
    return node_new(key);
  struct bst_node *cur = root;
  for (;;) {
    if (key == cur->key)
      return root;
    struct bst_node **slot = key < cur->key ? &cur->left : &cur->right;
    if (*slot == NULL) {
      *slot = node_new(key);
      return root;
    }
    cur = *slot;
  }
}

int contains_recursive(const struct bst_node *node, int32_t key) {
  if (node == NULL)
    return 0;
  if (key == node->key)
    return 1;
  return key < node->key ? contains_recursive(node->left, key)
                         : contains_recursive(node->right, key);
}

int contains_iterative(const struct bst_node *node, int32_t key) {
  while (node != NULL) {
    if (key == node->key)
      return 1;
    node = key < node->key ? node->left : node->right;
  }
  return 0;
}

int32_t min_key_iterative(const struct bst_node *node) {
  if (node == NULL)
    return 0;
  while (node->left != NULL)
    node = node->left;
  return node->key;
}

size_t tree_height(const struct bst_node *node) {
  if (node == NULL)
    return 0;
  size_t left = tree_height(node->left);
  size_t right = tree_height(node->right);
  return 1 + (left > right ? left : right);
}

uint64_t sum_in_order(const struct bst_node *node) {
  if (node == NULL)
    return 0;
  return sum_in_order(node->left) + (uint64_t)(uint32_t)node->key +
         sum_in_order(node->right);
}

void free_tree(struct bst_node *node) {
  if (node == NULL)
    return;
  free_tree(node->left);
  free_tree(node->right);
  free(node);
}

int main(int argc, char **argv) {
  struct bst_node *root_rec = NULL;
  struct bst_node *root_iter = NULL;
  for (int i = 0; i < 64; ++i) {
    int32_t key = (int32_t)((i * 37 + argc) % 101) - 50;
    root_rec = insert_recursive(root_rec, key);
    root_iter = insert_iterative(root_iter, key);
  }

  int32_t probe = (int32_t)(unsigned char)argv[0][0] - 50;
  int hits = contains_recursive(root_rec, probe) +
             contains_iterative(root_iter, probe) +
             contains_recursive(root_rec, probe + 1) +
             contains_iterative(root_iter, probe + 1);

  uint64_t mixed = sum_in_order(root_rec) + sum_in_order(root_iter) +
                   (uint64_t)tree_height(root_rec) +
                   (uint64_t)(uint32_t)min_key_iterative(root_iter) +
                   (uint64_t)hits;

  free_tree(root_rec);
  free_tree(root_iter);
  return (int)(mixed & 0x7fu) + (argv[0][0] == 0);
}