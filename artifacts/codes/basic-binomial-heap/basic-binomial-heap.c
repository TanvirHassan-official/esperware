#include <stdint.h>
#include <stdlib.h>

// Binomial heaps represent a forest of degree-ordered trees merged like binary addition.
typedef struct bh_node {
  int32_t key;
  uint32_t degree;
  struct bh_node *child;
  struct bh_node *sibling;
} bh_node;

static bh_node *bh_node_new(int32_t key) {
  bh_node *node = malloc(sizeof *node);
  if (node == NULL)
    return NULL;
  node->key = key;
  node->degree = 0u;
  node->child = NULL;
  node->sibling = NULL;
  return node;
}

static void bh_link(bh_node *sub, bh_node *parent) {
  sub->sibling = parent->child;
  parent->child = sub;
  parent->degree += 1u;
}

static bh_node *bh_merge_roots(bh_node *a, bh_node *b) {
  bh_node dummy;
  dummy.sibling = NULL;
  bh_node *tail = &dummy;
  while (a != NULL && b != NULL) {
    if (a->degree <= b->degree) {
      tail->sibling = a;
      a = a->sibling;
    } else {
      tail->sibling = b;
      b = b->sibling;
    }
    tail = tail->sibling;
  }
  tail->sibling = a != NULL ? a : b;
  return dummy.sibling;
}

bh_node *bh_union(bh_node *a, bh_node *b) {
  bh_node *head = bh_merge_roots(a, b);
  if (head == NULL)
    return NULL;
  bh_node *prev = NULL;
  bh_node *cur = head;
  bh_node *next = cur->sibling;
  while (next != NULL) {
    if (cur->degree != next->degree ||
        (next->sibling != NULL && next->sibling->degree == cur->degree)) {
      prev = cur;
      cur = next;
    } else if (cur->key <= next->key) {
      cur->sibling = next->sibling;
      bh_link(next, cur);
    } else {
      if (prev == NULL)
        head = next;
      else
        prev->sibling = next;
      bh_link(cur, next);
      cur = next;
    }
    next = cur->sibling;
  }
  return head;
}

bh_node *bh_insert(bh_node *head, int32_t key) {
  bh_node *node = bh_node_new(key);
  if (node == NULL)
    return head;
  return bh_union(head, node);
}

static bh_node *bh_reverse_siblings(bh_node *node) {
  bh_node *prev = NULL;
  while (node != NULL) {
    bh_node *next = node->sibling;
    node->sibling = prev;
    prev = node;
    node = next;
  }
  return prev;
}

bh_node *bh_extract_min(bh_node *head, int32_t *out_min) {
  if (head == NULL)
    return NULL;
  bh_node *min_prev = NULL;
  bh_node *min_node = head;
  bh_node *prev = head;
  for (bh_node *cur = head->sibling; cur != NULL; cur = cur->sibling) {
    if (cur->key < min_node->key) {
      min_node = cur;
      min_prev = prev;
    }
    prev = cur;
  }
  if (min_prev == NULL)
    head = min_node->sibling;
  else
    min_prev->sibling = min_node->sibling;
  *out_min = min_node->key;
  bh_node *rev_children = bh_reverse_siblings(min_node->child);
  free(min_node);
  return bh_union(head, rev_children);
}

void bh_free(bh_node *node) {
  if (node == NULL)
    return;
  bh_free(node->child);
  bh_free(node->sibling);
  free(node);
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;
  if (argv[0][0])
    seed += (uint32_t)(unsigned char)argv[0][0];

  bh_node *h1 = NULL;
  bh_node *h2 = NULL;
  for (uint32_t i = 0u; i < 32u; ++i) {
    h1 = bh_insert(h1, (int32_t)((i * 37u + seed) % 101u));
    h2 = bh_insert(h2, (int32_t)((i * 23u + seed * 5u) % 101u));
  }

  bh_node *merged = bh_union(h1, h2);
  int32_t sum = 0;
  for (uint32_t i = 0u; i < 8u; ++i) {
    int32_t val = 0;
    merged = bh_extract_min(merged, &val);
    sum += val;
  }

  uint32_t root_deg = merged != NULL ? merged->degree : 0u;
  uint32_t result = (uint32_t)sum + root_deg;
  bh_free(merged);
  return (int)(result & 0x7fu) + (argv[0][0] == 0);
}
