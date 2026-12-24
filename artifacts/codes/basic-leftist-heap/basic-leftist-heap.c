#include <stdint.h>
#include <stdlib.h>

// Leftist heaps maintain min-heap order and keep right-spine null-path lengths <= left.
typedef struct lh_node {
  int32_t key;
  uint32_t dist;
  struct lh_node *left;
  struct lh_node *right;
} lh_node;

static uint32_t lh_dist(const lh_node *node) {
  return node == NULL ? 0u : node->dist;
}

static lh_node *lh_node_new(int32_t key) {
  lh_node *node = malloc(sizeof *node);
  if (node == NULL)
    return NULL;
  node->key = key;
  node->dist = 1u;
  node->left = NULL;
  node->right = NULL;
  return node;
}

lh_node *lh_merge(lh_node *a, lh_node *b) {
  if (a == NULL)
    return b;
  if (b == NULL)
    return a;
  if (b->key < a->key) {
    lh_node *tmp = a;
    a = b;
    b = tmp;
  }
  a->right = lh_merge(a->right, b);
  if (lh_dist(a->left) < lh_dist(a->right)) {
    lh_node *tmp = a->left;
    a->left = a->right;
    a->right = tmp;
  }
  a->dist = lh_dist(a->right) + 1u;
  return a;
}

lh_node *lh_insert(lh_node *root, int32_t key) {
  lh_node *node = lh_node_new(key);
  return lh_merge(root, node);
}

lh_node *lh_pop_min(lh_node *root, int32_t *out_min) {
  if (root == NULL)
    return NULL;
  *out_min = root->key;
  lh_node *merged = lh_merge(root->left, root->right);
  free(root);
  return merged;
}

int lh_is_valid(const lh_node *node) {
  if (node == NULL)
    return 1;
  if (lh_dist(node->left) < lh_dist(node->right))
    return 0;
  if (node->left != NULL && node->left->key < node->key)
    return 0;
  if (node->right != NULL && node->right->key < node->key)
    return 0;
  return lh_is_valid(node->left) && lh_is_valid(node->right);
}

void lh_free(lh_node *node) {
  if (node == NULL)
    return;
  lh_free(node->left);
  lh_free(node->right);
  free(node);
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;
  if (argv[0][0])
    seed += (uint32_t)(unsigned char)argv[0][0];

  lh_node *a = NULL;
  lh_node *b = NULL;
  for (uint32_t i = 0u; i < 32u; ++i) {
    a = lh_insert(a, (int32_t)((i * 31u + seed) % 97u));
    b = lh_insert(b, (int32_t)((i * 19u + seed * 3u) % 97u));
  }

  lh_node *merged = lh_merge(a, b);
  int ok = lh_is_valid(merged);
  int32_t min_sum = 0;
  for (uint32_t i = 0u; i < 8u; ++i) {
    int32_t val = 0;
    merged = lh_pop_min(merged, &val);
    min_sum += val;
  }

  uint32_t result = (uint32_t)min_sum + (uint32_t)ok + lh_dist(merged);
  lh_free(merged);
  return (int)(result & 0x7fu) + (argv[0][0] == 0);
}
