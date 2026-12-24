#include <stdint.h>
#include <stdlib.h>

// Weight-balanced trees keep subtree sizes within a ratio using single or double rotations.
typedef struct wb_node {
  int32_t key;
  uint32_t size;
  struct wb_node *left;
  struct wb_node *right;
} wb_node;

static uint32_t wb_size(const wb_node *node) {
  return node == NULL ? 0u : node->size;
}

static void wb_update_size(wb_node *node) {
  node->size = 1u + wb_size(node->left) + wb_size(node->right);
}

static wb_node *wb_node_new(int32_t key) {
  wb_node *node = malloc(sizeof *node);
  if (node == NULL)
    return NULL;
  node->key = key;
  node->size = 1u;
  node->left = NULL;
  node->right = NULL;
  return node;
}

static wb_node *wb_rotate_left(wb_node *x) {
  wb_node *y = x->right;
  x->right = y->left;
  y->left = x;
  wb_update_size(x);
  wb_update_size(y);
  return y;
}

static wb_node *wb_rotate_right(wb_node *y) {
  wb_node *x = y->left;
  y->left = x->right;
  x->right = y;
  wb_update_size(y);
  wb_update_size(x);
  return x;
}

static wb_node *wb_rebalance(wb_node *node) {
  wb_update_size(node);
  uint32_t lw = wb_size(node->left) + 1u;
  uint32_t rw = wb_size(node->right) + 1u;
  if (lw * 3u < rw) {
    wb_node *r = node->right;
    if (wb_size(r->left) + 1u >= (wb_size(r->right) + 1u) * 2u)
      node->right = wb_rotate_right(r);
    return wb_rotate_left(node);
  }
  if (rw * 3u < lw) {
    wb_node *l = node->left;
    if (wb_size(l->right) + 1u >= (wb_size(l->left) + 1u) * 2u)
      node->left = wb_rotate_left(l);
    return wb_rotate_right(node);
  }
  return node;
}

wb_node *wb_insert(wb_node *node, int32_t key) {
  if (node == NULL)
    return wb_node_new(key);
  if (key < node->key) {
    node->left = wb_insert(node->left, key);
  } else if (key > node->key) {
    node->right = wb_insert(node->right, key);
  } else {
    return node;
  }
  return wb_rebalance(node);
}

int wb_contains_iterative(const wb_node *node, int32_t key) {
  while (node != NULL) {
    if (key == node->key)
      return 1;
    node = key < node->key ? node->left : node->right;
  }
  return 0;
}

int wb_is_balanced(const wb_node *node) {
  if (node == NULL)
    return 1;
  uint32_t expected = 1u + wb_size(node->left) + wb_size(node->right);
  if (node->size != expected)
    return 0;
  uint32_t lw = wb_size(node->left) + 1u;
  uint32_t rw = wb_size(node->right) + 1u;
  if (lw * 3u < rw || rw * 3u < lw)
    return 0;
  return wb_is_balanced(node->left) && wb_is_balanced(node->right);
}

void wb_free(wb_node *node) {
  if (node == NULL)
    return;
  wb_free(node->left);
  wb_free(node->right);
  free(node);
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;
  if (argv[0][0])
    seed += (uint32_t)(unsigned char)argv[0][0];

  wb_node *root = NULL;
  for (uint32_t i = 0u; i < 64u; ++i) {
    int32_t key = (int32_t)((i * 31u + seed) % 97u);
    root = wb_insert(root, key);
  }

  int hits = 0;
  for (int32_t k = 0; k < 97; k += 4)
    hits += wb_contains_iterative(root, k);

  uint32_t ok = (uint32_t)wb_is_balanced(root);
  uint32_t result = wb_size(root) + (uint32_t)hits + ok;
  wb_free(root);
  return (int)(result & 0x7fu) + (argv[0][0] == 0);
}
