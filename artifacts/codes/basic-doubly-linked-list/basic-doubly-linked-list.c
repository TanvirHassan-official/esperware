#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

typedef struct Node {
  uint32_t value;
  struct Node *prev;
  struct Node *next;
} Node;

typedef struct {
  Node *head;
  Node *tail;
} List;

// Null-terminated lists branch at the ends; circular sentinel lists do not.
Node *node_create(uint32_t value) {
  Node *node = malloc(sizeof *node);
  if (node == NULL)
    return NULL;
  node->value = value;
  node->prev = NULL;
  node->next = NULL;
  return node;
}

int list_push_front(List *list, uint32_t value) {
  Node *node = node_create(value);
  if (node == NULL)
    return 0;
  node->next = list->head;
  if (list->head != NULL)
    list->head->prev = node;
  else
    list->tail = node;
  list->head = node;
  return 1;
}

int list_push_back(List *list, uint32_t value) {
  Node *node = node_create(value);
  if (node == NULL)
    return 0;
  node->prev = list->tail;
  if (list->tail != NULL)
    list->tail->next = node;
  else
    list->head = node;
  list->tail = node;
  return 1;
}

int list_insert_sorted(List *list, uint32_t value) {
  Node *node = node_create(value);
  if (node == NULL)
    return 0;
  Node *at = list->head;
  while (at != NULL && at->value < value)
    at = at->next;
  node->next = at;
  node->prev = at != NULL ? at->prev : list->tail;
  if (node->prev != NULL)
    node->prev->next = node;
  else
    list->head = node;
  if (at != NULL)
    at->prev = node;
  else
    list->tail = node;
  return 1;
}

Node *list_find(const List *list, uint32_t value) {
  for (Node *node = list->head; node != NULL; node = node->next) {
    if (node->value == value)
      return node;
  }
  return NULL;
}

void list_erase(List *list, Node *node) {
  if (node == NULL)
    return;
  if (node->prev != NULL)
    node->prev->next = node->next;
  else
    list->head = node->next;
  if (node->next != NULL)
    node->next->prev = node->prev;
  else
    list->tail = node->prev;
  free(node);
}

void list_reverse(List *list) {
  Node *node = list->head;
  while (node != NULL) {
    Node *next = node->next;
    node->next = node->prev;
    node->prev = next;
    node = next;
  }
  Node *old_head = list->head;
  list->head = list->tail;
  list->tail = old_head;
}

uint32_t list_hash_forward(const List *list) {
  uint32_t hash = 0;
  for (const Node *node = list->head; node != NULL; node = node->next)
    hash = hash * 31u + node->value;
  return hash;
}

uint32_t list_hash_backward(const List *list) {
  uint32_t hash = 0;
  for (const Node *node = list->tail; node != NULL; node = node->prev)
    hash = hash * 31u + node->value;
  return hash;
}

uint32_t list_count_mirrored_pairs(const List *list) {
  uint32_t matches = 0;
  const Node *left = list->head;
  const Node *right = list->tail;
  while (left != right) {
    matches += left->value == right->value;
    if (left->next == right)
      break;
    left = left->next;
    right = right->prev;
  }
  return matches;
}

void list_destroy(List *list) {
  Node *node = list->head;
  while (node != NULL) {
    Node *next = node->next;
    free(node);
    node = next;
  }
  list->head = NULL;
  list->tail = NULL;
}

void ring_init(Node *sentinel) {
  sentinel->value = 0;
  sentinel->prev = sentinel;
  sentinel->next = sentinel;
}

void ring_insert_before(Node *position, Node *node) {
  node->prev = position->prev;
  node->next = position;
  position->prev->next = node;
  position->prev = node;
}

void ring_unlink(Node *node) {
  node->prev->next = node->next;
  node->next->prev = node->prev;
}

uint32_t ring_hash(const Node *sentinel) {
  uint32_t hash = 0;
  for (const Node *node = sentinel->next; node != sentinel; node = node->next)
    hash = hash * 31u + node->value;
  return hash;
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];
  List list = {NULL, NULL};
  List sorted = {NULL, NULL};
  Node sentinel;
  Node slots[16];
  ring_init(&sentinel);

  for (uint32_t i = 0; i < 16u; ++i) {
    uint32_t value = (i * 7u + seed) % 23u;
    int pushed = (i & 1u) != 0u ? list_push_front(&list, value)
                                : list_push_back(&list, value);
    if (!pushed || !list_insert_sorted(&sorted, value)) {
      list_destroy(&list);
      list_destroy(&sorted);
      return 1;
    }
    slots[i].value = value;
    ring_insert_before(&sentinel, &slots[i]);
  }

  list_erase(&list, list_find(&list, seed % 23u));
  list_reverse(&list);
  ring_unlink(&slots[seed % 16u]);

  uint32_t result = list_hash_forward(&list);
  result ^= list_hash_backward(&list) >> 3;
  result += list_count_mirrored_pairs(&list);
  result ^= list_hash_forward(&sorted);
  result += ring_hash(&sentinel);

  list_destroy(&list);
  list_destroy(&sorted);
  return (int)(result & 0x7fu) + (argv[0][0] == 0);
}