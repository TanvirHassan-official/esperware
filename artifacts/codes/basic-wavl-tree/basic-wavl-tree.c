#include <stdint.h>
#include <stdlib.h>

// WAVL trees maintain rank differences of 1 or 2 via promotion, single, or double rotation.
typedef struct wavl_node {
  int32_t key;
  int32_t rank;
  struct wavl_node *left;
  struct wavl_node *right;
} wavl_node;

static int32_t wavl_rank(const wavl_node *node) {
  return node == NULL ? -1 : node->rank;
}

static wavl_node *wavl_node_new(int32_t key) {
  wavl_node *node = malloc(sizeof *node);
  if (node == NULL)
    return NULL;
  node->key = key;
  node->rank = 0;
  node->left = NULL;
  node->right = NULL;
  return node;
}

static wavl_node *wavl_rebalance_left(wavl_node *node) {
  wavl_node *c = node->left;
  if (node->rank - wavl_rank(c) != 0)
    return node;
  if (node->rank - wavl_rank(node->right) == 1) {
    node->rank += 1;
    return node;
  }
  if (c->rank - wavl_rank(c->left) == 1) {
    node->left = c->right;
    c->right = node;
    node->rank -= 1;
    return c;
  }
  wavl_node *d = c->right;
  c->right = d->left;
  d->left = c;
  node->left = d->right;
  d->right = node;
  d->rank += 1;
  c->rank -= 1;
  node->rank -= 1;
  return d;
}

static wavl_node *wavl_rebalance_right(wavl_node *node) {
  wavl_node *c = node->right;
  if (node->rank - wavl_rank(c) != 0)
    return node;
  if (node->rank - wavl_rank(node->left) == 1) {
    node->rank += 1;
    return node;
  }
  if (c->rank - wavl_rank(c->right) == 1) {
    node->right = c->left;
    c->left = node;
    node->rank -= 1;
    return c;
  }
  wavl_node *d = c->left;
  c->left = d->right;
  d->right = c;
  node->right = d->left;
  d->left = node;
  d->rank += 1;
  c->rank -= 1;
  node->rank -= 1;
  return d;
}

wavl_node *wavl_insert(wavl_node *node, int32_t key) {
  if (node == NULL)
    return wavl_node_new(key);
  if (key < node->key) {
    wavl_node *child = wavl_insert(node->left, key);
    if (child == NULL)
      return node;
    node->left = child;
    return wavl_rebalance_left(node);
  }
  if (key > node->key) {
    wavl_node *child = wavl_insert(node->right, key);
    if (child == NULL)
      return node;
    node->right = child;
    return wavl_rebalance_right(node);
  }
  return node;
}

int wavl_contains(const wavl_node *node, int32_t key) {
  while (node != NULL) {
    if (key == node->key)
      return 1;
    node = key < node->key ? node->left : node->right;
  }
  return 0;
}

int wavl_is_valid(const wavl_node *node) {
  if (node == NULL)
    return 1;
  if (node->left == NULL && node->right == NULL && node->rank != 0)
    return 0;
  int32_t ld = node->rank - wavl_rank(node->left);
  int32_t rd = node->rank - wavl_rank(node->right);
  if (ld < 1 || ld > 2 || rd < 1 || rd > 2)
    return 0;
  return wavl_is_valid(node->left) && wavl_is_valid(node->right);
}

void wavl_free(wavl_node *node) {
  if (node == NULL)
    return;
  wavl_free(node->left);
  wavl_free(node->right);
  free(node);
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;
  if (argv[0][0])
    seed += (uint32_t)(unsigned char)argv[0][0];

  wavl_node *root = NULL;
  for (uint32_t i = 0u; i < 64u; ++i) {
    int32_t key = (int32_t)((i * 37u + seed) % 101u);
    root = wavl_insert(root, key);
  }

  int hits = 0;
  for (int32_t k = 0; k < 101; k += 5)
    hits += wavl_contains(root, k);

  int ok = wavl_is_valid(root);
  int32_t rank = wavl_rank(root);
  uint32_t result = (uint32_t)hits + (uint32_t)ok + (uint32_t)(rank + 1);
  wavl_free(root);
  return (int)(result & 0x7fu) + (argv[0][0] == 0);
}
