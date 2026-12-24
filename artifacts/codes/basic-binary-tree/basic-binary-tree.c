#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

enum { LEFT, RIGHT };
enum { TREE_CAPACITY = 64 };

typedef struct Node {
  uint32_t key;
  struct Node *child[2];
} Node;

Node *node_create(uint32_t key) {
  Node *node = malloc(sizeof *node);
  if (node == NULL)
    return NULL;
  node->key = key;
  node->child[LEFT] = NULL;
  node->child[RIGHT] = NULL;
  return node;
}

bool insert_link_walk(Node **link, uint32_t key) {
  while (*link != NULL) {
    if ((*link)->key == key)
      return true;
    link = &(*link)->child[key > (*link)->key];
  }
  *link = node_create(key);
  return *link != NULL;
}

bool contains_tail_recursive(const Node *node, uint32_t key) {
  if (node == NULL)
    return false;
  if (node->key == key)
    return true;
  if (key < node->key)
    return contains_tail_recursive(node->child[LEFT], key);
  return contains_tail_recursive(node->child[RIGHT], key);
}

bool contains_iterative_branch(const Node *node, uint32_t key) {
  while (node != NULL) {
    if (key < node->key)
      node = node->child[LEFT];
    else if (key > node->key)
      node = node->child[RIGHT];
    else
      return true;
  }
  return false;
}

bool contains_indexed_child(const Node *node, uint32_t key) {
  while (node != NULL && node->key != key)
    node = node->child[key > node->key];
  return node != NULL;
}

uint32_t height_double_recursive(const Node *node) {
  if (node == NULL)
    return 0;
  uint32_t left = height_double_recursive(node->child[LEFT]);
  uint32_t right = height_double_recursive(node->child[RIGHT]);
  return 1u + (left > right ? left : right);
}

uint32_t hash_inorder_recursive(const Node *node, uint32_t hash) {
  if (node == NULL)
    return hash;
  hash = hash_inorder_recursive(node->child[LEFT], hash);
  hash = hash * 31u + node->key;
  return hash_inorder_recursive(node->child[RIGHT], hash);
}

// The tree must hold at most TREE_CAPACITY nodes.
uint32_t hash_preorder_explicit_stack(const Node *root) {
  const Node *stack[TREE_CAPACITY];
  size_t depth = 0;
  uint32_t hash = 0;
  if (root != NULL)
    stack[depth++] = root;
  while (depth > 0) {
    const Node *node = stack[--depth];
    hash = hash * 31u + node->key;
    if (node->child[RIGHT] != NULL)
      stack[depth++] = node->child[RIGHT];
    if (node->child[LEFT] != NULL)
      stack[depth++] = node->child[LEFT];
  }
  return hash;
}

// The tree must hold at most TREE_CAPACITY nodes.
uint32_t hash_level_order_queue(const Node *root) {
  const Node *queue[TREE_CAPACITY];
  size_t head = 0;
  size_t tail = 0;
  uint32_t hash = 0;
  if (root != NULL)
    queue[tail++] = root;
  while (head < tail) {
    const Node *node = queue[head++];
    hash = hash * 31u + node->key;
    if (node->child[LEFT] != NULL)
      queue[tail++] = node->child[LEFT];
    if (node->child[RIGHT] != NULL)
      queue[tail++] = node->child[RIGHT];
  }
  return hash;
}

// Temporary threads are all removed before the traversal returns.
uint32_t hash_inorder_morris(Node *node) {
  uint32_t hash = 0;
  while (node != NULL) {
    Node *previous = node->child[LEFT];
    if (previous != NULL) {
      while (previous->child[RIGHT] != NULL && previous->child[RIGHT] != node)
        previous = previous->child[RIGHT];
      if (previous->child[RIGHT] == NULL) {
        previous->child[RIGHT] = node;
        node = node->child[LEFT];
        continue;
      }
      previous->child[RIGHT] = NULL;
    }
    hash = hash * 31u + node->key;
    node = node->child[RIGHT];
  }
  return hash;
}

void free_postorder_recursive(Node *node) {
  if (node == NULL)
    return;
  free_postorder_recursive(node->child[LEFT]);
  free_postorder_recursive(node->child[RIGHT]);
  free(node);
}

int main(int argc, char **argv) {
  Node *root = NULL;
  for (uint32_t i = 0; i < TREE_CAPACITY; ++i) {
    uint32_t key = (i * 37u + (uint32_t)argc) % 97u;
    if (!insert_link_walk(&root, key)) {
      free_postorder_recursive(root);
      return 1;
    }
  }

  uint32_t probe = (uint32_t)(unsigned char)argv[0][0] % 97u;
  uint32_t result = (uint32_t)contains_tail_recursive(root, probe);
  result += (uint32_t)contains_iterative_branch(root, probe + 1u) * 2u;
  result += (uint32_t)contains_indexed_child(root, probe + 2u) * 4u;
  result += height_double_recursive(root);
  result += hash_inorder_recursive(root, 0);
  result += hash_preorder_explicit_stack(root);
  result += hash_level_order_queue(root);
  result += hash_inorder_morris(root);

  free_postorder_recursive(root);
  return (int)(result & 0x7fu) + (argv[0][0] == 0);
}