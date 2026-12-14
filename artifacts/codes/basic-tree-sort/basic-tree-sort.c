#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#define TREE_CAPACITY 64
#define NO_NODE SIZE_MAX

typedef struct Node {
  int32_t value;
  struct Node *left;
  struct Node *right;
} Node;

typedef struct {
  int32_t value;
  size_t left;
  size_t right;
  size_t parent;
} PoolNode;

Node *bst_node_create(int32_t value) {
  Node *node = malloc(sizeof *node);
  if (node != NULL) {
    node->value = value;
    node->left = NULL;
    node->right = NULL;
  }
  return node;
}

void bst_free(Node *node) {
  if (node == NULL)
    return;
  bst_free(node->left);
  bst_free(node->right);
  free(node);
}

int bst_insert_recursive(Node **link, int32_t value) {
  if (*link == NULL) {
    *link = bst_node_create(value);
    return *link != NULL;
  }
  if (value < (*link)->value)
    return bst_insert_recursive(&(*link)->left, value);
  return bst_insert_recursive(&(*link)->right, value);
}

size_t bst_emit_recursive(const Node *node, int32_t *values, size_t index) {
  if (node == NULL)
    return index;
  index = bst_emit_recursive(node->left, values, index);
  values[index++] = node->value;
  return bst_emit_recursive(node->right, values, index);
}

// Same ordering, but insertion, traversal, and node storage lower differently.
int tree_sort_recursive(int32_t *values, size_t count) {
  Node *root = NULL;
  for (size_t i = 0; i < count; ++i) {
    if (!bst_insert_recursive(&root, values[i])) {
      bst_free(root);
      return 0;
    }
  }
  (void)bst_emit_recursive(root, values, 0);
  bst_free(root);
  return 1;
}

// Requires at most TREE_CAPACITY nodes; frees each node once it is emitted.
void bst_drain_with_stack(Node *node, int32_t *values) {
  Node *stack[TREE_CAPACITY];
  size_t depth = 0;
  size_t index = 0;
  while (node != NULL || depth > 0) {
    while (node != NULL) {
      stack[depth++] = node;
      node = node->left;
    }
    node = stack[--depth];
    values[index++] = node->value;
    Node *right = node->right;
    free(node);
    node = right;
  }
}

int tree_sort_iterative(int32_t *values, size_t count) {
  Node *root = NULL;
  if (count > TREE_CAPACITY)
    return 0;
  for (size_t i = 0; i < count; ++i) {
    Node **link = &root;
    while (*link != NULL)
      link = values[i] < (*link)->value ? &(*link)->left : &(*link)->right;
    *link = bst_node_create(values[i]);
    if (*link == NULL) {
      bst_free(root);
      return 0;
    }
  }
  bst_drain_with_stack(root, values);
  return 1;
}

size_t pool_leftmost(const PoolNode *pool, size_t at) {
  while (pool[at].left != NO_NODE)
    at = pool[at].left;
  return at;
}

size_t pool_successor(const PoolNode *pool, size_t at) {
  if (pool[at].right != NO_NODE)
    return pool_leftmost(pool, pool[at].right);
  size_t parent = pool[at].parent;
  while (parent != NO_NODE && pool[parent].right == at) {
    at = parent;
    parent = pool[at].parent;
  }
  return parent;
}

int tree_sort_index_pool(int32_t *values, size_t count) {
  PoolNode pool[TREE_CAPACITY];
  if (count == 0 || count > TREE_CAPACITY)
    return count == 0;
  pool[0] = (PoolNode){values[0], NO_NODE, NO_NODE, NO_NODE};
  for (size_t i = 1; i < count; ++i) {
    size_t parent = 0;
    size_t *link = NULL;
    for (;;) {
      link = values[i] < pool[parent].value ? &pool[parent].left
                                            : &pool[parent].right;
      if (*link == NO_NODE)
        break;
      parent = *link;
    }
    pool[i] = (PoolNode){values[i], NO_NODE, NO_NODE, parent};
    *link = i;
  }
  size_t at = pool_leftmost(pool, 0);
  for (size_t i = 0; i < count; ++i, at = pool_successor(pool, at))
    values[i] = pool[at].value;
  return 1;
}

int main(int argc, char **argv) {
  int32_t recursive[TREE_CAPACITY];
  int32_t iterative[TREE_CAPACITY];
  int32_t pooled[TREE_CAPACITY];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < TREE_CAPACITY; ++i) {
    uint32_t mixed = ((uint32_t)i * 37u + seed) % 101u;
    recursive[i] = (int32_t)mixed - 50;
    iterative[i] = recursive[i];
    pooled[i] = recursive[i];
  }

  int sorted = tree_sort_recursive(recursive, TREE_CAPACITY);
  sorted += tree_sort_iterative(iterative, TREE_CAPACITY);
  sorted += tree_sort_index_pool(pooled, TREE_CAPACITY);

  uint32_t checksum = (uint32_t)sorted;
  for (size_t i = 0; i < TREE_CAPACITY; ++i) {
    checksum = checksum * 31u + (uint32_t)recursive[i];
    checksum = checksum * 31u + (uint32_t)iterative[i];
    checksum = checksum * 31u + (uint32_t)pooled[i];
  }
  return (int)(checksum & 0x7fu) + (argv[0][0] == 0);
}