#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

// Splaying lowers to recursive rotations or to top-down pointer relinking.

struct node {
  int64_t key;
  struct node *left;
  struct node *right;
};

struct node *node_new(int64_t key) {
  struct node *n = malloc(sizeof *n);
  if (n == NULL)
    return NULL;
  n->key = key;
  n->left = NULL;
  n->right = NULL;
  return n;
}

struct node *bst_insert(struct node *root, int64_t key) {
  if (root == NULL)
    return node_new(key);
  if (key < root->key) {
    root->left = bst_insert(root->left, key);
  } else if (key > root->key) {
    root->right = bst_insert(root->right, key);
  }
  return root;
}

struct node *rotate_right(struct node *x) {
  struct node *y = x->left;
  x->left = y->right;
  y->right = x;
  return y;
}

struct node *rotate_left(struct node *x) {
  struct node *y = x->right;
  x->right = y->left;
  y->left = x;
  return y;
}

struct node *splay_recursive(struct node *root, int64_t key) {
  if (root == NULL || root->key == key)
    return root;
  if (key < root->key) {
    if (root->left == NULL)
      return root;
    if (key < root->left->key) {
      root->left->left = splay_recursive(root->left->left, key);
      root = rotate_right(root);
    } else if (key > root->left->key) {
      root->left->right = splay_recursive(root->left->right, key);
      if (root->left->right != NULL)
        root->left = rotate_left(root->left);
    }
    return root->left == NULL ? root : rotate_right(root);
  }
  if (root->right == NULL)
    return root;
  if (key > root->right->key) {
    root->right->right = splay_recursive(root->right->right, key);
    root = rotate_left(root);
  } else if (key < root->right->key) {
    root->right->left = splay_recursive(root->right->left, key);
    if (root->right->left != NULL)
      root->right = rotate_right(root->right);
  }
  return root->right == NULL ? root : rotate_left(root);
}

struct node *splay_topdown(struct node *t, int64_t key) {
  if (t == NULL)
    return NULL;
  struct node header = {0, NULL, NULL};
  struct node *left_max = &header;
  struct node *right_min = &header;
  while (key != t->key) {
    if (key < t->key) {
      if (t->left == NULL)
        break;
      if (key < t->left->key) {
        struct node *y = t->left;
        t->left = y->right;
        y->right = t;
        t = y;
        if (t->left == NULL)
          break;
      }
      right_min->left = t;
      right_min = t;
      t = t->left;
    } else {
      if (t->right == NULL)
        break;
      if (key > t->right->key) {
        struct node *y = t->right;
        t->right = y->left;
        y->left = t;
        t = y;
        if (t->right == NULL)
          break;
      }
      left_max->right = t;
      left_max = t;
      t = t->right;
    }
  }
  left_max->right = t->left;
  right_min->left = t->right;
  t->left = header.right;
  t->right = header.left;
  return t;
}

int64_t tree_sum(const struct node *t) {
  if (t == NULL)
    return 0;
  return t->key + tree_sum(t->left) + tree_sum(t->right);
}

void tree_free(struct node *t) {
  if (t == NULL)
    return;
  tree_free(t->left);
  tree_free(t->right);
  free(t);
}

int main(int argc, char **argv) {
  struct node *a = NULL;
  struct node *b = NULL;
  for (size_t i = 0; i < 16; ++i) {
    int64_t key = (int64_t)((i * 7u + (size_t)argc) % 31u);
    a = bst_insert(a, key);
    b = bst_insert(b, key);
  }

  int64_t probe = (int64_t)(((size_t)argc + 5u) % 31u);
  int64_t probe2 = (int64_t)((size_t)(unsigned char)argv[0][0] % 31u);

  a = splay_recursive(a, probe);
  b = splay_topdown(b, probe);
  int64_t sum_a = tree_sum(a);
  int64_t sum_b = tree_sum(b);

  a = splay_recursive(a, probe2);
  b = splay_topdown(b, probe2);

  int64_t mix = sum_a + sum_b + tree_sum(a) + tree_sum(b) + a->key - b->key;
  int result = (int)((uint64_t)mix & 0x7fu) + (argv[0][0] == 0);

  tree_free(a);
  tree_free(b);
  return result;
}