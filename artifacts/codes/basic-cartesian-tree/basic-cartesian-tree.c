#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

// Cartesian trees satisfy min-heap order vertically and preserve array order horizontally.
typedef struct ct_node {
  int32_t value;
  struct ct_node *left;
  struct ct_node *right;
} ct_node;

static ct_node *ct_node_new(int32_t value) {
  ct_node *node = malloc(sizeof *node);
  if (node == NULL)
    return NULL;
  node->value = value;
  node->left = NULL;
  node->right = NULL;
  return node;
}

ct_node *ct_build_linear(const int32_t *values, size_t count) {
  ct_node *stack[64];
  size_t top = 0u;
  for (size_t i = 0u; i < count && i < 64u; ++i) {
    ct_node *node = ct_node_new(values[i]);
    if (node == NULL)
      return top > 0u ? stack[0] : NULL;
    ct_node *last = NULL;
    while (top > 0u && stack[top - 1u]->value > node->value)
      last = stack[--top];
    node->left = last;
    if (top > 0u)
      stack[top - 1u]->right = node;
    stack[top++] = node;
  }
  return top > 0u ? stack[0] : NULL;
}

int ct_is_heap(const ct_node *node) {
  if (node == NULL)
    return 1;
  if (node->left != NULL && node->left->value < node->value)
    return 0;
  if (node->right != NULL && node->right->value < node->value)
    return 0;
  return ct_is_heap(node->left) && ct_is_heap(node->right);
}

int ct_inorder_matches(const ct_node *node, const int32_t *values,
                       size_t count, size_t *index) {
  if (node == NULL)
    return 1;
  if (!ct_inorder_matches(node->left, values, count, index))
    return 0;
  if (*index >= count || node->value != values[*index])
    return 0;
  *index += 1u;
  return ct_inorder_matches(node->right, values, count, index);
}

uint32_t ct_height(const ct_node *node) {
  if (node == NULL)
    return 0u;
  uint32_t lh = ct_height(node->left);
  uint32_t rh = ct_height(node->right);
  return 1u + (lh > rh ? lh : rh);
}

void ct_free(ct_node *node) {
  if (node == NULL)
    return;
  ct_free(node->left);
  ct_free(node->right);
  free(node);
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;
  if (argv[0][0])
    seed += (uint32_t)(unsigned char)argv[0][0];

  int32_t values[64];
  for (size_t i = 0u; i < 64u; ++i)
    values[i] = (int32_t)(((uint32_t)i * 37u + seed) % 101u);

  ct_node *root = ct_build_linear(values, 64u);
  size_t idx = 0u;
  int heap_ok = ct_is_heap(root);
  int order_ok = ct_inorder_matches(root, values, 64u, &idx);
  uint32_t h = ct_height(root);
  int32_t min_val = root != NULL ? root->value : 0;

  uint32_t result = (uint32_t)heap_ok + (uint32_t)order_ok + h +
                    (uint32_t)min_val;
  ct_free(root);
  return (int)(result & 0x7fu) + (argv[0][0] == 0);
}
