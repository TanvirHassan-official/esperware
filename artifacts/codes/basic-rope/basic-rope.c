#include <stdint.h>
#include <stdlib.h>

// Ropes store string slices in leaves and left-subtree weights in internal nodes for O(log n) indexing.
typedef struct rope_node {
  uint32_t weight;
  uint32_t len;
  char data[8];
  struct rope_node *left;
  struct rope_node *right;
} rope_node;

static uint32_t rope_total_len(const rope_node *node) {
  if (node == NULL)
    return 0u;
  if (node->left == NULL && node->right == NULL)
    return node->len;
  return node->weight + rope_total_len(node->right);
}

rope_node *rope_concat(rope_node *left, rope_node *right) {
  rope_node *node = malloc(sizeof *node);
  if (node == NULL) {
    rope_free(right);
    return left;
  }
  node->weight = rope_total_len(left);
  node->len = 0u;
  node->left = left;
  node->right = right;
  return node;
}

rope_node *rope_from_slice(const char *s, uint32_t len) {
  if (len <= 8u) {
    rope_node *leaf = malloc(sizeof *leaf);
    if (leaf == NULL)
      return NULL;
    leaf->weight = len;
    leaf->len = len;
    leaf->left = NULL;
    leaf->right = NULL;
    for (uint32_t i = 0u; i < len; ++i)
      leaf->data[i] = s[i];
    return leaf;
  }
  uint32_t mid = len / 2u;
  rope_node *left = rope_from_slice(s, mid);
  rope_node *right = rope_from_slice(s + mid, len - mid);
  return rope_concat(left, right);
}

char rope_index_iterative(const rope_node *node, uint32_t index) {
  while (node != NULL) {
    if (node->left == NULL && node->right == NULL)
      return index < node->len ? node->data[index] : '\0';
    if (index < node->weight) {
      node = node->left;
    } else {
      index -= node->weight;
      node = node->right;
    }
  }
  return '\0';
}

char rope_index_recursive(const rope_node *node, uint32_t index) {
  if (node == NULL)
    return '\0';
  if (node->left == NULL && node->right == NULL)
    return index < node->len ? node->data[index] : '\0';
  if (index < node->weight)
    return rope_index_recursive(node->left, index);
  return rope_index_recursive(node->right, index - node->weight);
}

uint32_t rope_checksum(const rope_node *node) {
  if (node == NULL)
    return 0u;
  if (node->left == NULL && node->right == NULL) {
    uint32_t sum = 0u;
    for (uint32_t i = 0u; i < node->len; ++i)
      sum += (uint8_t)node->data[i];
    return sum;
  }
  return rope_checksum(node->left) + rope_checksum(node->right);
}

void rope_free(rope_node *node) {
  if (node == NULL)
    return;
  rope_free(node->left);
  rope_free(node->right);
  free(node);
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;
  if (argv[0][0])
    seed += (uint32_t)(unsigned char)argv[0][0];

  char text[48];
  for (uint32_t i = 0u; i < 48u; ++i)
    text[i] = (char)('a' + ((i * 7u + seed) % 26u));

  rope_node *left = rope_from_slice(text, 24u);
  rope_node *right = rope_from_slice(text + 24u, 24u);
  rope_node *root = rope_concat(left, right);

  uint32_t ch1 = (uint8_t)rope_index_iterative(root, seed % 48u);
  uint32_t ch2 = (uint8_t)rope_index_recursive(root, (seed + 19u) % 48u);
  uint32_t sum = rope_checksum(root);
  uint32_t result = ch1 + ch2 + sum;

  rope_free(root);
  return (int)(result & 0x7fu) + (argv[0][0] == 0);
}
