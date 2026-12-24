#include <stdint.h>
#include <stdlib.h>

// Bitwise radix trees compress shared bit prefixes into single nodes and split only on mismatch.
typedef struct rx_node {
  uint32_t prefix;
  uint8_t len;
  uint8_t has_val;
  struct rx_node *child[2];
} rx_node;

static uint8_t rx_bit(uint32_t key, uint8_t pos) {
  return (uint8_t)((key >> (31u - pos)) & 1u);
}

static uint8_t rx_lcp(uint32_t a, uint32_t b, uint8_t max_len) {
  uint32_t diff = a ^ b;
  uint8_t k = 0u;
  while (k < max_len && ((diff >> (31u - k)) & 1u) == 0u)
    k += 1u;
  return k;
}

static rx_node *rx_node_new(uint32_t prefix, uint8_t len, uint8_t has_val) {
  rx_node *node = malloc(sizeof *node);
  if (node == NULL)
    return NULL;
  node->prefix = prefix;
  node->len = len;
  node->has_val = has_val;
  node->child[0] = NULL;
  node->child[1] = NULL;
  return node;
}

rx_node *rx_insert(rx_node *node, uint32_t key) {
  if (node == NULL)
    return rx_node_new(key, 32u, 1u);
  uint8_t lcp = rx_lcp(node->prefix, key, node->len);
  if (lcp < node->len) {
    rx_node *branch = rx_node_new(key, lcp, 0u);
    rx_node *leaf = rx_node_new(key, 32u, 1u);
    if (branch == NULL || leaf == NULL) {
      free(branch);
      free(leaf);
      return node;
    }
    uint8_t old_bit = rx_bit(node->prefix, lcp);
    branch->child[old_bit] = node;
    branch->child[old_bit ^ 1u] = leaf;
    return branch;
  }
  if (node->len == 32u) {
    node->has_val = 1u;
    return node;
  }
  uint8_t b = rx_bit(key, node->len);
  node->child[b] = rx_insert(node->child[b], key);
  return node;
}

int rx_contains_iterative(const rx_node *node, uint32_t key) {
  while (node != NULL) {
    if (rx_lcp(node->prefix, key, node->len) < node->len)
      return 0;
    if (node->len == 32u)
      return node->has_val != 0u;
    node = node->child[rx_bit(key, node->len)];
  }
  return 0;
}

uint32_t rx_count_nodes(const rx_node *node) {
  if (node == NULL)
    return 0u;
  return 1u + rx_count_nodes(node->child[0]) + rx_count_nodes(node->child[1]);
}

void rx_free(rx_node *node) {
  if (node == NULL)
    return;
  rx_free(node->child[0]);
  rx_free(node->child[1]);
  free(node);
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;
  if (argv[0][0])
    seed += (uint32_t)(unsigned char)argv[0][0];

  rx_node *root = NULL;
  for (uint32_t i = 0u; i < 48u; ++i) {
    uint32_t key = (i * 0x01010101u) ^ (seed * 0x9e3779b1u);
    root = rx_insert(root, key);
  }

  int hits = 0;
  for (uint32_t i = 0u; i < 48u; i += 3u) {
    uint32_t key = (i * 0x01010101u) ^ (seed * 0x9e3779b1u);
    hits += rx_contains_iterative(root, key);
  }

  uint32_t nodes = rx_count_nodes(root);
  uint32_t result = (uint32_t)hits + nodes;
  rx_free(root);
  return (int)(result & 0x7fu) + (argv[0][0] == 0);
}
