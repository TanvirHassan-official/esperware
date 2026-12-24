#include <stdint.h>
#include <stdlib.h>

// Order-statistic trees augment each BST node with subtree size for O(h) select and rank.
typedef struct os_node {
  int32_t key;
  uint32_t size;
  struct os_node *left;
  struct os_node *right;
} os_node;

static uint32_t os_size(const os_node *node) {
  return node == NULL ? 0u : node->size;
}

static os_node *os_node_new(int32_t key) {
  os_node *node = malloc(sizeof *node);
  if (node == NULL)
    return NULL;
  node->key = key;
  node->size = 1u;
  node->left = NULL;
  node->right = NULL;
  return node;
}

os_node *os_insert(os_node *node, int32_t key) {
  if (node == NULL)
    return os_node_new(key);
  if (key < node->key)
    node->left = os_insert(node->left, key);
  else if (key > node->key)
    node->right = os_insert(node->right, key);
  else
    return node;
  node->size = 1u + os_size(node->left) + os_size(node->right);
  return node;
}

int32_t os_select_iterative(const os_node *node, uint32_t index) {
  while (node != NULL) {
    uint32_t left_size = os_size(node->left);
    if (index == left_size)
      return node->key;
    if (index < left_size) {
      node = node->left;
    } else {
      index -= left_size + 1u;
      node = node->right;
    }
  }
  return -1;
}

int32_t os_select_recursive(const os_node *node, uint32_t index) {
  if (node == NULL)
    return -1;
  uint32_t left_size = os_size(node->left);
  if (index == left_size)
    return node->key;
  if (index < left_size)
    return os_select_recursive(node->left, index);
  return os_select_recursive(node->right, index - left_size - 1u);
}

uint32_t os_rank_iterative(const os_node *node, int32_t key) {
  uint32_t rank = 0u;
  while (node != NULL) {
    if (key <= node->key) {
      node = node->left;
    } else {
      rank += os_size(node->left) + 1u;
      node = node->right;
    }
  }
  return rank;
}

void os_free(os_node *node) {
  if (node == NULL)
    return;
  os_free(node->left);
  os_free(node->right);
  free(node);
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;
  if (argv[0][0])
    seed += (uint32_t)(unsigned char)argv[0][0];

  os_node *root = NULL;
  for (uint32_t i = 0u; i < 64u; ++i) {
    int32_t key = (int32_t)((i * 37u + seed) % 101u);
    root = os_insert(root, key);
  }

  uint32_t total = os_size(root);
  int32_t s_iter = total > 0u ? os_select_iterative(root, total / 2u) : 0;
  int32_t s_rec = total > 0u ? os_select_recursive(root, total / 3u) : 0;
  uint32_t rank = os_rank_iterative(root, s_iter);

  uint32_t result = total + (uint32_t)s_iter + (uint32_t)s_rec + rank;
  os_free(root);
  return (int)(result & 0x7fu) + (argv[0][0] == 0);
}
