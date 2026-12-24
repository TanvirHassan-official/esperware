#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

struct node {
  uint32_t value;
  struct node *next;
};

// The list handle is the tail, so tail->next is the head.
int list_append(struct node **tail, uint32_t value) {
  struct node *node = malloc(sizeof(*node));
  if (node == NULL)
    return 0;
  node->value = value;
  if (*tail == NULL) {
    node->next = node;
  } else {
    node->next = (*tail)->next;
    (*tail)->next = node;
  }
  *tail = node;
  return 1;
}

void link_sentinel_ring(struct node *nodes, size_t count, uint32_t seed) {
  for (size_t i = 0; i < count; ++i) {
    nodes[i].value = seed + (uint32_t)i;
    nodes[i].next = i + 1 < count ? &nodes[i + 1] : &nodes[0];
  }
}

uint32_t sum_do_while(const struct node *tail) {
  if (tail == NULL)
    return 0;
  const struct node *head = tail->next;
  const struct node *node = head;
  uint32_t sum = 0;
  do {
    sum += node->value;
    node = node->next;
  } while (node != head);
  return sum;
}

uint32_t sum_until_sentinel(const struct node *sentinel) {
  uint32_t sum = 0;
  for (const struct node *node = sentinel->next; node != sentinel;
       node = node->next)
    sum += node->value;
  return sum;
}

uint32_t sum_recursive(const struct node *node, const struct node *head) {
  if (node->next == head)
    return node->value;
  return node->value + sum_recursive(node->next, head);
}

size_t index_of_early_exit(const struct node *tail, uint32_t value) {
  if (tail == NULL)
    return 0;
  const struct node *node = tail->next;
  size_t index = 0;
  do {
    if (node->value == value)
      return index;
    node = node->next;
    ++index;
  } while (node != tail->next);
  return index;
}

uint32_t value_after_steps_walk(const struct node *tail, size_t steps) {
  if (tail == NULL)
    return 0;
  const struct node *node = tail->next;
  for (size_t i = 0; i < steps; ++i)
    node = node->next;
  return node->value;
}

uint32_t value_after_steps_modulo(const struct node *tail, size_t steps) {
  if (tail == NULL)
    return 0;
  size_t length = 1;
  for (const struct node *node = tail->next; node != tail; node = node->next)
    ++length;
  const struct node *node = tail->next;
  for (size_t i = 0; i < steps % length; ++i)
    node = node->next;
  return node->value;
}

int remove_first_match(struct node **tail, uint32_t value) {
  if (*tail == NULL)
    return 0;
  struct node *previous = *tail;
  do {
    struct node *current = previous->next;
    if (current->value == value) {
      if (current == previous) {
        *tail = NULL;
      } else {
        previous->next = current->next;
        if (current == *tail)
          *tail = previous;
      }
      free(current);
      return 1;
    }
    previous = current;
  } while (previous != *tail);
  return 0;
}

uint32_t josephus_survivor(struct node **tail, size_t step) {
  if (*tail == NULL || step == 0)
    return 0;
  struct node *previous = *tail;
  while (previous->next != previous) {
    for (size_t i = 1; i < step; ++i)
      previous = previous->next;
    struct node *removed = previous->next;
    previous->next = removed->next;
    free(removed);
  }
  *tail = previous;
  return previous->value;
}

void list_destroy(struct node *tail) {
  if (tail == NULL)
    return;
  struct node *node = tail->next;
  tail->next = NULL;
  while (node != NULL) {
    struct node *next = node->next;
    free(node);
    node = next;
  }
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];
  struct node *tail = NULL;
  for (uint32_t i = 0; i < 64u; ++i) {
    if (!list_append(&tail, seed + i * 7u)) {
      list_destroy(tail);
      return 1;
    }
  }

  struct node ring[17];
  link_sentinel_ring(ring, 17, seed);

  uint32_t result = sum_do_while(tail);
  result += sum_until_sentinel(&ring[0]);
  result += sum_recursive(tail->next, tail->next);
  result += (uint32_t)index_of_early_exit(tail, seed + 140u);
  result += value_after_steps_walk(tail, (size_t)seed);
  result += value_after_steps_modulo(tail, (size_t)seed * 3u);
  result += (uint32_t)remove_first_match(&tail, seed);
  result += (uint32_t)remove_first_match(&tail, seed + 441u);
  result += sum_do_while(tail);
  result += josephus_survivor(&tail, 2u + (size_t)(seed & 3u));

  list_destroy(tail);
  return (int)(result & 0x7fu) + (argv[0][0] == 0);
}