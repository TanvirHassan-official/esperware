#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

// Each traversal visits the same tree in a different order, so the emitted keys differ.
typedef struct node {
  int32_t key;
  struct node *left;
  struct node *right;
} node;

static node *node_new(int32_t key) {
  node *n = malloc(sizeof *n);
  if (n == NULL)
    abort();
  n->key = key;
  n->left = NULL;
  n->right = NULL;
  return n;
}

node *tree_insert(node *n, int32_t key) {
  if (n == NULL)
    return node_new(key);
  if (key < n->key)
    n->left = tree_insert(n->left, key);
  else
    n->right = tree_insert(n->right, key);
  return n;
}

void tree_free(node *n) {
  if (n == NULL)
    return;
  tree_free(n->left);
  tree_free(n->right);
  free(n);
}

size_t preorder_recursive(const node *n, int32_t *out, size_t pos) {
  if (n == NULL)
    return pos;
  out[pos++] = n->key;
  pos = preorder_recursive(n->left, out, pos);
  return preorder_recursive(n->right, out, pos);
}

size_t inorder_recursive(const node *n, int32_t *out, size_t pos) {
  if (n == NULL)
    return pos;
  pos = inorder_recursive(n->left, out, pos);
  out[pos++] = n->key;
  return inorder_recursive(n->right, out, pos);
}

size_t postorder_recursive(const node *n, int32_t *out, size_t pos) {
  if (n == NULL)
    return pos;
  pos = postorder_recursive(n->left, out, pos);
  pos = postorder_recursive(n->right, out, pos);
  out[pos++] = n->key;
  return pos;
}

// Stack depth never exceeds the node count, which is at most 64 in main.
size_t inorder_iterative(const node *root, int32_t *out) {
  const node *stack[64];
  size_t top = 0;
  size_t pos = 0;
  const node *cur = root;
  while (cur != NULL || top > 0) {
    while (cur != NULL) {
      stack[top++] = cur;
      cur = cur->left;
    }
    cur = stack[--top];
    out[pos++] = cur->key;
    cur = cur->right;
  }
  return pos;
}

// Each node is enqueued exactly once, so the queue never exceeds 64 entries.
size_t level_order(const node *root, int32_t *out) {
  const node *queue[64];
  size_t head = 0;
  size_t tail = 0;
  size_t pos = 0;
  if (root != NULL)
    queue[tail++] = root;
  while (head < tail) {
    const node *cur = queue[head++];
    out[pos++] = cur->key;
    if (cur->left != NULL)
      queue[tail++] = cur->left;
    if (cur->right != NULL)
      queue[tail++] = cur->right;
  }
  return pos;
}

size_t tree_height(const node *n) {
  if (n == NULL)
    return 0;
  size_t left = tree_height(n->left);
  size_t right = tree_height(n->right);
  return 1 + (left > right ? left : right);
}

uint32_t fold_values(const int32_t *values, size_t count) {
  uint32_t acc = 0;
  for (size_t i = 0; i < count; ++i)
    acc = acc * 31u + (uint32_t)values[i];
  return acc;
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  node *root = NULL;
  for (size_t i = 0; i < 40; ++i) {
    uint32_t raw = (uint32_t)i * 29u + seed * 7u;
    root = tree_insert(root, (int32_t)(raw % 97u));
  }

  int32_t out[64];
  uint32_t mix = 0;

  size_t n = preorder_recursive(root, out, 0);
  mix += fold_values(out, n);

  n = inorder_recursive(root, out, 0);
  mix = mix * 3u + fold_values(out, n);

  n = postorder_recursive(root, out, 0);
  mix = mix * 5u + fold_values(out, n);

  n = inorder_iterative(root, out);
  mix = mix * 7u + fold_values(out, n);

  n = level_order(root, out);
  mix = mix * 11u + fold_values(out, n);

  size_t height = tree_height(root);
  tree_free(root);

  return (int)((mix + (uint32_t)height + seed) & 0x7fu);
}