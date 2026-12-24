#include <stdint.h>
#include <stdlib.h>

// Threaded binary trees use null child slots as inorder threads for stackless traversal.
typedef struct tb_node {
  int32_t key;
  uint8_t lthread;
  uint8_t rthread;
  struct tb_node *left;
  struct tb_node *right;
} tb_node;

static tb_node *tb_node_new(int32_t key) {
  tb_node *node = malloc(sizeof *node);
  if (node == NULL)
    return NULL;
  node->key = key;
  node->lthread = 1u;
  node->rthread = 1u;
  node->left = NULL;
  node->right = NULL;
  return node;
}

tb_node *tb_insert(tb_node *root, int32_t key) {
  tb_node *cur = root;
  tb_node *parent = NULL;
  while (cur != NULL) {
    if (key == cur->key)
      return root;
    parent = cur;
    if (key < cur->key) {
      if (cur->lthread)
        break;
      cur = cur->left;
    } else {
      if (cur->rthread)
        break;
      cur = cur->right;
    }
  }
  tb_node *node = tb_node_new(key);
  if (node == NULL)
    return root;
  if (parent == NULL)
    return node;
  if (key < parent->key) {
    node->left = parent->left;
    node->right = parent;
    parent->lthread = 0u;
    parent->left = node;
  } else {
    node->left = parent;
    node->right = parent->right;
    parent->rthread = 0u;
    parent->right = node;
  }
  return root;
}

uint64_t tb_inorder_sum(const tb_node *root) {
  if (root == NULL)
    return 0u;
  const tb_node *cur = root;
  while (!cur->lthread)
    cur = cur->left;
  uint64_t sum = 0u;
  while (cur != NULL) {
    sum += (uint32_t)cur->key;
    if (cur->rthread) {
      cur = cur->right;
    } else {
      cur = cur->right;
      while (cur != NULL && !cur->lthread)
        cur = cur->left;
    }
  }
  return sum;
}

uint64_t tb_reverse_inorder_sum(const tb_node *root) {
  if (root == NULL)
    return 0u;
  const tb_node *cur = root;
  while (!cur->rthread)
    cur = cur->right;
  uint64_t sum = 0u;
  while (cur != NULL) {
    sum += (uint32_t)cur->key;
    if (cur->lthread) {
      cur = cur->left;
    } else {
      cur = cur->left;
      while (cur != NULL && !cur->rthread)
        cur = cur->right;
    }
  }
  return sum;
}

int tb_contains(const tb_node *cur, int32_t key) {
  while (cur != NULL) {
    if (key == cur->key)
      return 1;
    if (key < cur->key) {
      if (cur->lthread)
        return 0;
      cur = cur->left;
    } else {
      if (cur->rthread)
        return 0;
      cur = cur->right;
    }
  }
  return 0;
}

void tb_free(tb_node *node) {
  if (node == NULL)
    return;
  if (!node->lthread)
    tb_free(node->left);
  if (!node->rthread)
    tb_free(node->right);
  free(node);
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;
  if (argv[0][0])
    seed += (uint32_t)(unsigned char)argv[0][0];

  tb_node *root = NULL;
  for (uint32_t i = 0u; i < 64u; ++i) {
    int32_t key = (int32_t)((i * 29u + seed) % 97u);
    root = tb_insert(root, key);
  }

  uint64_t fwd = tb_inorder_sum(root);
  uint64_t rev = tb_reverse_inorder_sum(root);
  int hits = 0;
  for (int32_t k = 0; k < 97; k += 6)
    hits += tb_contains(root, k);

  uint64_t result = fwd + rev + (uint64_t)hits;
  tb_free(root);
  return (int)(result & 0x7fu) + (argv[0][0] == 0);
}
