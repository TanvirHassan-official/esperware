#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#define NODE_CAPACITY 8u

// Linked nodes are never empty, and their unused slots are always zero.
struct node {
  struct node *next;
  uint32_t count;
  uint32_t values[NODE_CAPACITY];
};

struct unrolled_list {
  struct node *head;
  struct node *tail;
  size_t size;
};

struct node *node_create(void) {
  struct node *node = calloc(1, sizeof(*node));
  if (node != NULL)
    node->next = NULL;
  return node;
}

int unrolled_push_back(struct unrolled_list *list, uint32_t value) {
  struct node *tail = list->tail;
  if (tail == NULL || tail->count == NODE_CAPACITY) {
    struct node *fresh = node_create();
    if (fresh == NULL)
      return 0;
    if (tail == NULL)
      list->head = fresh;
    else
      tail->next = fresh;
    list->tail = fresh;
    tail = fresh;
  }
  tail->values[tail->count++] = value;
  ++list->size;
  return 1;
}

struct node *node_split_half(struct unrolled_list *list, struct node *left) {
  struct node *right = node_create();
  if (right == NULL)
    return NULL;
  uint32_t half = NODE_CAPACITY / 2u;
  for (uint32_t i = half; i < NODE_CAPACITY; ++i) {
    right->values[i - half] = left->values[i];
    left->values[i] = 0;
  }
  right->count = NODE_CAPACITY - half;
  left->count = half;
  right->next = left->next;
  left->next = right;
  if (list->tail == left)
    list->tail = right;
  return right;
}

int unrolled_insert_shift(struct unrolled_list *list, size_t index,
                          uint32_t value) {
  if (index >= list->size)
    return unrolled_push_back(list, value);
  struct node *node = list->head;
  while (index >= node->count) {
    index -= node->count;
    node = node->next;
  }
  if (node->count == NODE_CAPACITY) {
    struct node *right = node_split_half(list, node);
    if (right == NULL)
      return 0;
    if (index > node->count) {
      index -= node->count;
      node = right;
    }
  }
  for (size_t i = node->count; i > index; --i)
    node->values[i] = node->values[i - 1u];
  node->values[index] = value;
  ++node->count;
  ++list->size;
  return 1;
}

void node_merge_next(struct unrolled_list *list, struct node *node) {
  struct node *next = node->next;
  for (uint32_t i = 0; i < next->count; ++i)
    node->values[node->count + i] = next->values[i];
  node->count += next->count;
  node->next = next->next;
  if (list->tail == next)
    list->tail = node;
  free(next);
}

void node_unlink_empty(struct unrolled_list *list, struct node *previous,
                       struct node *node) {
  if (previous == NULL)
    list->head = node->next;
  else
    previous->next = node->next;
  if (list->tail == node)
    list->tail = previous;
  free(node);
}

int unrolled_erase_merge(struct unrolled_list *list, size_t index) {
  if (index >= list->size)
    return 0;
  struct node *previous = NULL;
  struct node *node = list->head;
  while (index >= node->count) {
    index -= node->count;
    previous = node;
    node = node->next;
  }
  for (size_t i = index + 1u; i < node->count; ++i)
    node->values[i - 1u] = node->values[i];
  node->values[--node->count] = 0;
  --list->size;
  if (node->count == 0)
    node_unlink_empty(list, previous, node);
  else if (node->next != NULL &&
           node->count + node->next->count <= NODE_CAPACITY)
    node_merge_next(list, node);
  return 1;
}

uint32_t unrolled_get_skip_nodes(const struct unrolled_list *list,
                                 size_t index) {
  const struct node *node = list->head;
  while (node != NULL && index >= node->count) {
    index -= node->count;
    node = node->next;
  }
  return node != NULL ? node->values[index] : 0u;
}

size_t unrolled_find_early_exit(const struct unrolled_list *list,
                                uint32_t value) {
  size_t base = 0;
  for (const struct node *node = list->head; node != NULL; node = node->next) {
    for (uint32_t i = 0; i < node->count; ++i) {
      if (node->values[i] == value)
        return base + i;
    }
    base += node->count;
  }
  return list->size;
}

uint64_t unrolled_sum_nested(const struct unrolled_list *list) {
  uint64_t sum = 0;
  for (const struct node *node = list->head; node != NULL; node = node->next) {
    for (uint32_t i = 0; i < node->count; ++i)
      sum += node->values[i];
  }
  return sum;
}

uint64_t unrolled_sum_fixed_width(const struct unrolled_list *list) {
  uint64_t sum = 0;
  for (const struct node *node = list->head; node != NULL; node = node->next) {
    for (uint32_t i = 0; i < NODE_CAPACITY; ++i)
      sum += node->values[i];
  }
  return sum;
}

uint64_t unrolled_sum_flat_cursor(const struct unrolled_list *list) {
  const struct node *node = list->head;
  uint32_t slot = 0;
  uint64_t sum = 0;
  for (size_t i = 0; i < list->size; ++i) {
    if (slot == node->count) {
      node = node->next;
      slot = 0;
    }
    sum += node->values[slot++];
  }
  return sum;
}

void unrolled_free(struct unrolled_list *list) {
  struct node *node = list->head;
  while (node != NULL) {
    struct node *next = node->next;
    free(node);
    node = next;
  }
  list->head = NULL;
  list->tail = NULL;
  list->size = 0;
}

int main(int argc, char **argv) {
  struct unrolled_list list = {NULL, NULL, 0};
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];
  for (uint32_t i = 0; i < 64u; ++i) {
    if (!unrolled_push_back(&list, i * 7u + (uint32_t)argc)) {
      unrolled_free(&list);
      return 1;
    }
  }
  for (uint32_t i = 0; i < 16u; ++i) {
    size_t index = (seed + i * 11u) % (list.size + 1u);
    if (!unrolled_insert_shift(&list, index, seed + i)) {
      unrolled_free(&list);
      return 1;
    }
  }
  uint64_t erased = 0;
  for (uint32_t i = 0; i < 48u; ++i)
    erased += (uint32_t)unrolled_erase_merge(&list,
                                             (seed + i * 5u) % list.size);

  uint64_t result = erased;
  result += unrolled_get_skip_nodes(&list, seed % list.size);
  result += unrolled_find_early_exit(&list, seed);
  result += unrolled_sum_nested(&list);
  result += unrolled_sum_fixed_width(&list) * 3u;
  result += unrolled_sum_flat_cursor(&list) * 5u;
  unrolled_free(&list);
  return (int)(result & 0x7fu) + (argv[0][0] == 0);
}