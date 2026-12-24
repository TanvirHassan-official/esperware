#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

// Each link stores prev XOR next, so a walk must carry the previous node.
typedef struct Node {
  uint32_t value;
  uintptr_t link;
} Node;

typedef struct {
  Node *head;
  Node *tail;
} XorList;

uintptr_t xor_addresses(const Node *first, const Node *second) {
  return (uintptr_t)first ^ (uintptr_t)second;
}

Node *xor_neighbor(const Node *node, const Node *from) {
  return (Node *)(node->link ^ (uintptr_t)from);
}

int list_push_front(XorList *list, uint32_t value) {
  Node *node = malloc(sizeof *node);
  if (node == NULL)
    return 0;
  node->value = value;
  node->link = xor_addresses(NULL, list->head);
  if (list->head != NULL)
    list->head->link ^= xor_addresses(NULL, node);
  else
    list->tail = node;
  list->head = node;
  return 1;
}

int list_push_back(XorList *list, uint32_t value) {
  Node *node = malloc(sizeof *node);
  if (node == NULL)
    return 0;
  node->value = value;
  node->link = xor_addresses(list->tail, NULL);
  if (list->tail != NULL)
    list->tail->link ^= xor_addresses(NULL, node);
  else
    list->head = node;
  list->tail = node;
  return 1;
}

uint32_t hash_forward(const XorList *list) {
  uint32_t hash = 0;
  const Node *previous = NULL;
  const Node *current = list->head;
  while (current != NULL) {
    hash = hash * 31u + current->value;
    const Node *next = xor_neighbor(current, previous);
    previous = current;
    current = next;
  }
  return hash;
}

uint32_t hash_backward(const XorList *list) {
  uint32_t hash = 0;
  const Node *following = NULL;
  const Node *current = list->tail;
  while (current != NULL) {
    hash = hash * 31u + current->value;
    const Node *previous = xor_neighbor(current, following);
    following = current;
    current = previous;
  }
  return hash;
}

uint32_t fold_from_both_ends(const XorList *list) {
  uint32_t total = 0;
  const Node *left = list->head, *left_from = NULL;
  const Node *right = list->tail, *right_from = NULL;
  while (left != NULL) {
    if (left == right)
      return total + left->value;
    total += left->value ^ right->value;
    const Node *left_next = xor_neighbor(left, left_from);
    if (left_next == right)
      break;
    const Node *right_next = xor_neighbor(right, right_from);
    left_from = left;
    left = left_next;
    right_from = right;
    right = right_next;
  }
  return total;
}

int insert_after_index(XorList *list, size_t index, uint32_t value) {
  Node *previous = NULL;
  Node *current = list->head;
  for (size_t i = 0; current != NULL && i < index; ++i) {
    Node *next = xor_neighbor(current, previous);
    previous = current;
    current = next;
  }
  if (current == NULL)
    return 0;
  Node *node = malloc(sizeof *node);
  if (node == NULL)
    return 0;
  Node *next = xor_neighbor(current, previous);
  node->value = value;
  node->link = xor_addresses(current, next);
  current->link ^= xor_addresses(next, node);
  if (next != NULL)
    next->link ^= xor_addresses(current, node);
  else
    list->tail = node;
  return 1;
}

int remove_first_match(XorList *list, uint32_t value) {
  Node *previous = NULL;
  Node *current = list->head;
  while (current != NULL) {
    Node *next = xor_neighbor(current, previous);
    if (current->value == value) {
      if (previous != NULL)
        previous->link ^= xor_addresses(current, next);
      else
        list->head = next;
      if (next != NULL)
        next->link ^= xor_addresses(current, previous);
      else
        list->tail = previous;
      free(current);
      return 1;
    }
    previous = current;
    current = next;
  }
  return 0;
}

// Links are symmetric, so swapping the ends reverses the whole list.
uint32_t reverse_by_swapping_ends(XorList *list) {
  Node *old_head = list->head;
  list->head = list->tail;
  list->tail = old_head;
  return list->head != NULL ? list->head->value : 0u;
}

uint32_t destroy_list(XorList *list) {
  uint32_t count = 0;
  uintptr_t previous_address = 0;
  Node *current = list->head;
  while (current != NULL) {
    Node *next = (Node *)(current->link ^ previous_address);
    previous_address = (uintptr_t)current;
    free(current);
    current = next;
    ++count;
  }
  list->head = NULL;
  list->tail = NULL;
  return count;
}

int main(int argc, char **argv) {
  XorList list = {NULL, NULL};
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];
  for (uint32_t i = 0; i < 64u; ++i) {
    uint32_t value = (i * 13u + seed) & 0xffu;
    int pushed = (i & 1u) != 0u ? list_push_front(&list, value)
                                : list_push_back(&list, value);
    if (!pushed) {
      destroy_list(&list);
      return 1;
    }
  }
  if (!insert_after_index(&list, (size_t)(seed % 64u), seed)) {
    destroy_list(&list);
    return 1;
  }
  uint32_t result = (uint32_t)remove_first_match(&list, seed & 0xffu);
  result += hash_forward(&list);
  result ^= hash_backward(&list);
  result += fold_from_both_ends(&list);
  result += reverse_by_swapping_ends(&list);
  result ^= hash_forward(&list);
  result += destroy_list(&list);
  return (int)(result & 0x7fu) + (argv[0][0] == 0);
}