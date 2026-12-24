#include <stdint.h>
#include <stdlib.h>

// Zip trees order nodes by deterministic rank and restructure via unzipping on insert and zipping on delete.
typedef struct zip_node {
  int32_t key;
  uint32_t rank;
  struct zip_node *left;
  struct zip_node *right;
} zip_node;

static uint32_t zip_rank(int32_t key, uint32_t seed) {
  uint32_t h = (uint32_t)key * 0x9e3779b1u ^ seed;
  uint32_t r = 0u;
  while (r < 31u && (h & 1u) == 0u) {
    h >>= 1u;
    r += 1u;
  }
  return r;
}

static zip_node *zip_node_new(int32_t key, uint32_t rank) {
  zip_node *node = malloc(sizeof *node);
  if (node == NULL)
    return NULL;
  node->key = key;
  node->rank = rank;
  node->left = NULL;
  node->right = NULL;
  return node;
}

zip_node *zip_insert(zip_node *root, zip_node *item) {
  if (root == NULL)
    return item;
  if (item == NULL)
    return root;
  if (item->key < root->key) {
    zip_node *child = zip_insert(root->left, item);
    if (child == item && item->rank >= root->rank) {
      root->left = item->right;
      item->right = root;
      return item;
    }
    root->left = child;
    return root;
  }
  if (item->key > root->key) {
    zip_node *child = zip_insert(root->right, item);
    if (child == item && item->rank > root->rank) {
      root->right = item->left;
      item->left = root;
      return item;
    }
    root->right = child;
    return root;
  }
  free(item);
  return root;
}

zip_node *zip_merge(zip_node *left, zip_node *right) {
  if (left == NULL)
    return right;
  if (right == NULL)
    return left;
  if (left->rank < right->rank) {
    right->left = zip_merge(left, right->left);
    return right;
  }
  left->right = zip_merge(left->right, right);
  return left;
}

zip_node *zip_delete(zip_node *root, int32_t key) {
  if (root == NULL)
    return NULL;
  if (key < root->key) {
    root->left = zip_delete(root->left, key);
    return root;
  }
  if (key > root->key) {
    root->right = zip_delete(root->right, key);
    return root;
  }
  zip_node *merged = zip_merge(root->left, root->right);
  free(root);
  return merged;
}

int zip_contains(const zip_node *node, int32_t key) {
  while (node != NULL) {
    if (key == node->key)
      return 1;
    node = key < node->key ? node->left : node->right;
  }
  return 0;
}

void zip_free(zip_node *node) {
  if (node == NULL)
    return;
  zip_free(node->left);
  zip_free(node->right);
  free(node);
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;
  if (argv[0][0])
    seed += (uint32_t)(unsigned char)argv[0][0];

  zip_node *root = NULL;
  for (uint32_t i = 0u; i < 64u; ++i) {
    int32_t key = (int32_t)((i * 23u + seed) % 83u);
    zip_node *item = zip_node_new(key, zip_rank(key, seed));
    root = zip_insert(root, item);
  }

  for (int32_t k = 0; k < 83; k += 7)
    root = zip_delete(root, k);

  int hits = 0;
  for (int32_t k = 0; k < 83; k += 3)
    hits += zip_contains(root, k);

  uint32_t root_rank = root != NULL ? root->rank : 0u;
  uint32_t result = (uint32_t)hits + root_rank;
  zip_free(root);
  return (int)(result & 0x7fu) + (argv[0][0] == 0);
}
