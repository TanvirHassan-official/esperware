#include <stdint.h>
#include <stdlib.h>

// Left-child right-sibling nodes represent arbitrary-degree trees as binary links.
typedef struct lcrs_node {
  int32_t value;
  struct lcrs_node *first_child;
  struct lcrs_node *next_sibling;
} lcrs_node;

static lcrs_node *lcrs_node_new(int32_t value) {
  lcrs_node *node = malloc(sizeof *node);
  if (node == NULL)
    return NULL;
  node->value = value;
  node->first_child = NULL;
  node->next_sibling = NULL;
  return node;
}

lcrs_node *lcrs_add_child(lcrs_node *parent, int32_t value) {
  lcrs_node *child = lcrs_node_new(value);
  if (child == NULL || parent == NULL) {
    free(child);
    return NULL;
  }
  child->next_sibling = parent->first_child;
  parent->first_child = child;
  return child;
}

uint64_t lcrs_sum_recursive(const lcrs_node *node) {
  if (node == NULL)
    return 0u;
  return (uint32_t)node->value + lcrs_sum_recursive(node->first_child) +
         lcrs_sum_recursive(node->next_sibling);
}

uint64_t lcrs_sum_iterative_bfs(const lcrs_node *root) {
  if (root == NULL)
    return 0u;
  const lcrs_node *queue[64];
  uint32_t head = 0u;
  uint32_t tail = 0u;
  queue[tail++] = root;
  uint64_t sum = 0u;
  while (head < tail) {
    const lcrs_node *cur = queue[head++];
    sum += (uint32_t)cur->value;
    for (const lcrs_node *c = cur->first_child; c != NULL && tail < 64u;
         c = c->next_sibling)
      queue[tail++] = c;
  }
  return sum;
}

uint32_t lcrs_max_degree(const lcrs_node *node) {
  if (node == NULL)
    return 0u;
  uint32_t deg = 0u;
  for (const lcrs_node *c = node->first_child; c != NULL; c = c->next_sibling)
    deg += 1u;
  uint32_t child_max = lcrs_max_degree(node->first_child);
  uint32_t sib_max = lcrs_max_degree(node->next_sibling);
  if (child_max > deg)
    deg = child_max;
  return sib_max > deg ? sib_max : deg;
}

uint32_t lcrs_height(const lcrs_node *node) {
  if (node == NULL)
    return 0u;
  uint32_t child_h = 1u + lcrs_height(node->first_child);
  uint32_t sib_h = lcrs_height(node->next_sibling);
  return child_h > sib_h ? child_h : sib_h;
}

void lcrs_free(lcrs_node *node) {
  if (node == NULL)
    return;
  lcrs_free(node->first_child);
  lcrs_free(node->next_sibling);
  free(node);
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;
  if (argv[0][0])
    seed += (uint32_t)(unsigned char)argv[0][0];

  lcrs_node *root = lcrs_node_new((int32_t)(seed & 0xffu));
  lcrs_node *pool[32];
  uint32_t count = 0u;
  if (root != NULL)
    pool[count++] = root;

  for (uint32_t i = 1u; i < 32u && count > 0u; ++i) {
    lcrs_node *parent = pool[(i * 7u + seed) % count];
    lcrs_node *child = lcrs_add_child(parent, (int32_t)(i + (seed & 0x1fu)));
    if (child != NULL)
      pool[count++] = child;
  }

  uint64_t rec = lcrs_sum_recursive(root);
  uint64_t bfs = lcrs_sum_iterative_bfs(root);
  uint32_t deg = lcrs_max_degree(root);
  uint32_t h = lcrs_height(root);
  uint64_t result = rec + bfs + deg + h;

  lcrs_free(root);
  return (int)(result & 0x7fu) + (argv[0][0] == 0);
}
