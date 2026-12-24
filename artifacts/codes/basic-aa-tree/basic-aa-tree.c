#include <stdint.h>
#include <stdlib.h>

// AA trees rebalance with two local rules, skew and split; lookups differ only in control flow.
typedef struct aa_node {
  int32_t key;
  uint32_t level;
  struct aa_node *left;
  struct aa_node *right;
} aa_node;

aa_node *aa_node_new(int32_t key) {
  aa_node *node = malloc(sizeof *node);
  if (node == NULL)
    return NULL;
  node->key = key;
  node->level = 1u;
  node->left = NULL;
  node->right = NULL;
  return node;
}

aa_node *aa_skew(aa_node *node) {
  if (node == NULL)
    return NULL;
  aa_node *left = node->left;
  if (left == NULL || left->level != node->level)
    return node;
  node->left = left->right;
  left->right = node;
  return left;
}

aa_node *aa_split(aa_node *node) {
  if (node == NULL)
    return NULL;
  aa_node *right = node->right;
  if (right == NULL || right->right == NULL || right->right->level != node->level)
    return node;
  node->right = right->left;
  right->left = node;
  right->level += 1u;
  return right;
}

aa_node *aa_insert(aa_node *node, int32_t key) {
  if (node == NULL)
    return aa_node_new(key);
  if (key < node->key) {
    aa_node *child = aa_insert(node->left, key);
    if (child != NULL)
      node->left = child;
  } else if (key > node->key) {
    aa_node *child = aa_insert(node->right, key);
    if (child != NULL)
      node->right = child;
  } else {
    return node;
  }
  node = aa_skew(node);
  return aa_split(node);
}

int aa_contains_iterative(const aa_node *node, int32_t key) {
  while (node != NULL) {
    if (key == node->key)
      return 1;
    node = key < node->key ? node->left : node->right;
  }
  return 0;
}

int aa_contains_recursive(const aa_node *node, int32_t key) {
  if (node == NULL)
    return 0;
  if (key == node->key)
    return 1;
  return key < node->key ? aa_contains_recursive(node->left, key)
                         : aa_contains_recursive(node->right, key);
}

void aa_free_postorder(aa_node *node) {
  if (node == NULL)
    return;
  aa_free_postorder(node->left);
  aa_free_postorder(node->right);
  free(node);
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;
  if (argv[0][0])
    seed += (uint32_t)(unsigned char)argv[0][0];

  aa_node *root = NULL;
  for (uint32_t i = 0; i < 64u; ++i) {
    uint32_t key = (i * 37u + seed) % 101u;
    root = aa_insert(root, (int32_t)key);
  }

  root = aa_skew(root);
  root = aa_split(root);

  int iter_hits = 0;
  int rec_hits = 0;
  for (int32_t k = 0; k < 101; ++k) {
    iter_hits += aa_contains_iterative(root, k);
    rec_hits += aa_contains_recursive(root, k);
  }

  uint32_t root_level = root != NULL ? root->level : 0u;
  uint32_t root_key = root != NULL ? (uint32_t)root->key : 0u;
  uint32_t result = (uint32_t)iter_hits * 3u + (uint32_t)rec_hits +
                    root_level + root_key;

  aa_free_postorder(root);
  return (int)(result & 0x7fu) + (argv[0][0] == 0);
}