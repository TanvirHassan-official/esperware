#include <stdint.h>
#include <stdlib.h>

// Two treap insert lowerings: rotate up on the way back vs split then merge.
struct node {
  uint32_t key;
  uint32_t priority;
  struct node *left;
  struct node *right;
};

uint32_t priority_of(uint32_t key) {
  uint32_t h = key * 2654435761u;
  h ^= h >> 15;
  return h * 2246822519u;
}

struct node *node_new(uint32_t key) {
  struct node *n = malloc(sizeof *n);
  if (n == NULL)
    return NULL;
  n->key = key;
  n->priority = priority_of(key);
  n->left = NULL;
  n->right = NULL;
  return n;
}

struct node *rotate_right(struct node *root) {
  struct node *pivot = root->left;
  root->left = pivot->right;
  pivot->right = root;
  return pivot;
}

struct node *rotate_left(struct node *root) {
  struct node *pivot = root->right;
  root->right = pivot->left;
  pivot->left = root;
  return pivot;
}

int treap_contains(const struct node *n, uint32_t key) {
  while (n != NULL) {
    if (key == n->key)
      return 1;
    n = key < n->key ? n->left : n->right;
  }
  return 0;
}

struct node *treap_insert_rotate(struct node *root, uint32_t key) {
  if (root == NULL)
    return node_new(key);
  if (key == root->key)
    return root;
  if (key < root->key) {
    struct node *child = treap_insert_rotate(root->left, key);
    if (child == NULL)
      return root;
    root->left = child;
    if (root->left->priority > root->priority)
      return rotate_right(root);
    return root;
  }
  struct node *child = treap_insert_rotate(root->right, key);
  if (child == NULL)
    return root;
  root->right = child;
  if (root->right->priority > root->priority)
    return rotate_left(root);
  return root;
}

void split(struct node *root, uint32_t key, struct node **less, struct node **geq) {
  if (root == NULL) {
    *less = NULL;
    *geq = NULL;
    return;
  }
  if (root->key < key) {
    struct node *l = NULL;
    struct node *g = NULL;
    split(root->right, key, &l, &g);
    root->right = l;
    *less = root;
    *geq = g;
  } else {
    struct node *l = NULL;
    struct node *g = NULL;
    split(root->left, key, &l, &g);
    root->left = g;
    *less = l;
    *geq = root;
  }
}

struct node *merge(struct node *a, struct node *b) {
  if (a == NULL)
    return b;
  if (b == NULL)
    return a;
  if (a->priority > b->priority) {
    a->right = merge(a->right, b);
    return a;
  }
  b->left = merge(a, b->left);
  return b;
}

struct node *treap_insert_split(struct node *root, uint32_t key) {
  if (treap_contains(root, key))
    return root;
  struct node *fresh = node_new(key);
  if (fresh == NULL)
    return root;
  struct node *less = NULL;
  struct node *geq = NULL;
  split(root, key, &less, &geq);
  return merge(merge(less, fresh), geq);
}

struct node *treap_erase(struct node *root, uint32_t key) {
  if (root == NULL)
    return NULL;
  if (key < root->key) {
    root->left = treap_erase(root->left, key);
    return root;
  }
  if (key > root->key) {
    root->right = treap_erase(root->right, key);
    return root;
  }
  struct node *joined = merge(root->left, root->right);
  free(root);
  return joined;
}

uint64_t treap_sum(const struct node *n) {
  if (n == NULL)
    return 0;
  return treap_sum(n->left) + n->key + treap_sum(n->right);
}

void treap_free(struct node *n) {
  if (n == NULL)
    return;
  treap_free(n->left);
  treap_free(n->right);
  free(n);
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;
  if (argv[0][0])
    seed += (unsigned char)argv[0][0];

  struct node *a = NULL;
  struct node *b = NULL;
  for (uint32_t i = 0; i < 48; ++i) {
    uint32_t key = (i * 37u + seed) % 101u;
    a = treap_insert_rotate(a, key);
    b = treap_insert_split(b, key);
  }

  uint64_t sum_before = treap_sum(a) + treap_sum(b);
  a = treap_erase(a, seed % 101u);
  b = treap_erase(b, seed % 101u);
  uint64_t sum_after = treap_sum(a) + treap_sum(b);
  int hit = treap_contains(a, (seed * 3u) % 101u) +
            treap_contains(b, (seed * 3u) % 101u);

  treap_free(a);
  treap_free(b);
  return (int)((sum_before + sum_after + (uint64_t)hit) & 0x7fu) +
         (argv[0][0] == 0);
}