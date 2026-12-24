#include <stdint.h>
#include <stdlib.h>

// Four imbalance shapes: left-left and right-right need one rotation, left-right and right-left need two.
typedef struct avl_node {
  int32_t key;
  int height;
  struct avl_node *left;
  struct avl_node *right;
} avl_node;

static int height_of(const avl_node *node) {
  return node == NULL ? 0 : node->height;
}

static int max_int(int a, int b) {
  return a > b ? a : b;
}

static void update_height(avl_node *node) {
  node->height = max_int(height_of(node->left), height_of(node->right)) + 1;
}

static int balance_factor(const avl_node *node) {
  return height_of(node->left) - height_of(node->right);
}

static avl_node *node_new(int32_t key) {
  avl_node *node = malloc(sizeof *node);
  if (node == NULL)
    return NULL;
  node->key = key;
  node->height = 1;
  node->left = NULL;
  node->right = NULL;
  return node;
}

static avl_node *rotate_right(avl_node *y) {
  avl_node *x = y->left;
  y->left = x->right;
  x->right = y;
  update_height(y);
  update_height(x);
  return x;
}

static avl_node *rotate_left(avl_node *x) {
  avl_node *y = x->right;
  x->right = y->left;
  y->left = x;
  update_height(x);
  update_height(y);
  return y;
}

static avl_node *rebalance(avl_node *node) {
  update_height(node);
  int balance = balance_factor(node);
  if (balance > 1 && balance_factor(node->left) >= 0)
    return rotate_right(node);
  if (balance > 1) {
    node->left = rotate_left(node->left);
    return rotate_right(node);
  }
  if (balance < -1 && balance_factor(node->right) <= 0)
    return rotate_left(node);
  if (balance < -1) {
    node->right = rotate_right(node->right);
    return rotate_left(node);
  }
  return node;
}

avl_node *avl_insert(avl_node *node, int32_t key) {
  if (node == NULL)
    return node_new(key);
  if (key < node->key) {
    node->left = avl_insert(node->left, key);
  } else if (key > node->key) {
    node->right = avl_insert(node->right, key);
  } else {
    return node;
  }
  return rebalance(node);
}

int avl_contains(const avl_node *node, int32_t key) {
  while (node != NULL) {
    if (key == node->key)
      return 1;
    node = key < node->key ? node->left : node->right;
  }
  return 0;
}

static int checked_height(const avl_node *node) {
  if (node == NULL)
    return 0;
  int left = checked_height(node->left);
  int right = checked_height(node->right);
  if (left < 0 || right < 0)
    return -1;
  int diff = left - right;
  if (diff < -1 || diff > 1)
    return -1;
  int expected = max_int(left, right) + 1;
  if (node->height != expected)
    return -1;
  return expected;
}

int avl_is_valid(const avl_node *node) {
  return checked_height(node) >= 0;
}

void avl_free(avl_node *node) {
  if (node == NULL)
    return;
  avl_free(node->left);
  avl_free(node->right);
  free(node);
}

int main(int argc, char **argv) {
  unsigned seed = (unsigned)argc;
  if (argv[0][0])
    seed += (unsigned char)argv[0][0];

  avl_node *ascending = NULL;
  avl_node *descending = NULL;
  avl_node *scattered = NULL;
  for (int32_t i = 0; i < 64; ++i) {
    ascending = avl_insert(ascending, i);
    descending = avl_insert(descending, 63 - i);
    scattered = avl_insert(scattered,
                           (int32_t)(((unsigned)i * 37u + seed) % 101u));
  }

  int ok = avl_is_valid(ascending) && avl_is_valid(descending) &&
           avl_is_valid(scattered);
  int hits = avl_contains(scattered, (int32_t)(seed % 101u)) +
             avl_contains(ascending, 40) + avl_contains(descending, 70);
  int code = (ascending->height + descending->height + scattered->height +
              hits + ok) &
             0x7f;

  avl_free(ascending);
  avl_free(descending);
  avl_free(scattered);
  return code + (argv[0][0] == 0);
}