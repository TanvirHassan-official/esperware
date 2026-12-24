#include <stdint.h>
#include <stdlib.h>

// B-trees of minimum degree 3 store up to 5 keys per node and split full children top-down.
typedef struct bt_node {
  int32_t keys[5];
  struct bt_node *children[6];
  uint32_t count;
  uint8_t leaf;
} bt_node;

static bt_node *bt_node_new(uint8_t leaf) {
  bt_node *node = malloc(sizeof *node);
  if (node == NULL)
    return NULL;
  node->count = 0u;
  node->leaf = leaf;
  for (uint32_t i = 0u; i < 6u; ++i)
    node->children[i] = NULL;
  return node;
}

static void bt_split_child(bt_node *parent, uint32_t index) {
  bt_node *full = parent->children[index];
  bt_node *right = bt_node_new(full->leaf);
  if (right == NULL)
    return;
  right->count = 2u;
  right->keys[0] = full->keys[3];
  right->keys[1] = full->keys[4];
  if (!full->leaf) {
    for (uint32_t j = 0u; j < 3u; ++j)
      right->children[j] = full->children[j + 3u];
  }
  full->count = 2u;
  for (uint32_t j = parent->count; j > index; --j)
    parent->children[j + 1u] = parent->children[j];
  parent->children[index + 1u] = right;
  for (uint32_t j = parent->count; j > index; --j)
    parent->keys[j] = parent->keys[j - 1u];
  parent->keys[index] = full->keys[2];
  parent->count += 1u;
}

static void bt_insert_nonfull(bt_node *node, int32_t key) {
  while (!node->leaf) {
    uint32_t i = node->count;
    while (i > 0u && key < node->keys[i - 1u])
      --i;
    if (i > 0u && key == node->keys[i - 1u])
      return;
    if (node->children[i]->count == 5u) {
      bt_split_child(node, i);
      if (key == node->keys[i])
        return;
      if (key > node->keys[i])
        ++i;
    }
    node = node->children[i];
  }
  uint32_t i = node->count;
  while (i > 0u && key < node->keys[i - 1u])
    --i;
  if (i > 0u && key == node->keys[i - 1u])
    return;
  for (uint32_t j = node->count; j > i; --j)
    node->keys[j] = node->keys[j - 1u];
  node->keys[i] = key;
  node->count += 1u;
}

bt_node *bt_insert(bt_node *root, int32_t key) {
  if (root == NULL) {
    root = bt_node_new(1u);
    if (root == NULL)
      return NULL;
    root->keys[0] = key;
    root->count = 1u;
    return root;
  }
  if (root->count == 5u) {
    bt_node *new_root = bt_node_new(0u);
    if (new_root == NULL)
      return root;
    new_root->children[0] = root;
    bt_split_child(new_root, 0u);
    bt_insert_nonfull(new_root, key);
    return new_root;
  }
  bt_insert_nonfull(root, key);
  return root;
}

int bt_contains_iterative(const bt_node *node, int32_t key) {
  while (node != NULL) {
    uint32_t i = 0u;
    while (i < node->count && key > node->keys[i])
      ++i;
    if (i < node->count && key == node->keys[i])
      return 1;
    if (node->leaf)
      return 0;
    node = node->children[i];
  }
  return 0;
}

uint32_t bt_height(const bt_node *node) {
  uint32_t h = 0u;
  while (node != NULL) {
    h += 1u;
    node = node->leaf ? NULL : node->children[0];
  }
  return h;
}

void bt_free(bt_node *node) {
  if (node == NULL)
    return;
  if (!node->leaf) {
    for (uint32_t i = 0u; i <= node->count; ++i)
      bt_free(node->children[i]);
  }
  free(node);
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;
  if (argv[0][0])
    seed += (uint32_t)(unsigned char)argv[0][0];

  bt_node *root = NULL;
  for (uint32_t i = 0u; i < 64u; ++i) {
    int32_t key = (int32_t)((i * 37u + seed) % 101u);
    root = bt_insert(root, key);
  }

  int hits = 0;
  for (int32_t k = 0; k < 101; k += 5)
    hits += bt_contains_iterative(root, k);

  uint32_t h = bt_height(root);
  uint32_t result = (uint32_t)hits + h + (root != NULL ? root->count : 0u);
  bt_free(root);
  return (int)(result & 0x7fu) + (argv[0][0] == 0);
}
