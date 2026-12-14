#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

// Odd values enter at the front, even values at the back; pops alternate ends.

#define DEQUE_CAPACITY 64u

struct deque_node {
  uint32_t value;
  struct deque_node *prev;
  struct deque_node *next;
};

struct linked_deque {
  struct deque_node *front;
  struct deque_node *back;
};

uint32_t deque_ring_mask(const uint32_t *values, size_t count) {
  uint32_t slots[DEQUE_CAPACITY] = {0};
  size_t head = 0, size = 0;
  uint32_t hash = 0;
  for (size_t i = 0; i < count && size < DEQUE_CAPACITY; ++i, ++size) {
    if (values[i] & 1u) {
      head = (head - 1u) & (DEQUE_CAPACITY - 1u);
      slots[head] = values[i];
    } else {
      slots[(head + size) & (DEQUE_CAPACITY - 1u)] = values[i];
    }
  }
  while (size > 0) {
    hash = hash * 31u + slots[head];
    head = (head + 1u) & (DEQUE_CAPACITY - 1u);
    if (--size > 0)
      hash = hash * 37u + slots[(head + --size) & (DEQUE_CAPACITY - 1u)];
  }
  return hash;
}

uint32_t deque_ring_branch(const uint32_t *values, size_t count) {
  uint32_t slots[DEQUE_CAPACITY] = {0};
  size_t head = 0, tail = 0, size = 0;
  uint32_t hash = 0;
  for (size_t i = 0; i < count && size < DEQUE_CAPACITY; ++i, ++size) {
    if (values[i] & 1u) {
      head = head == 0 ? DEQUE_CAPACITY - 1u : head - 1u;
      slots[head] = values[i];
    } else {
      slots[tail] = values[i];
      tail = tail == DEQUE_CAPACITY - 1u ? 0 : tail + 1u;
    }
  }
  while (size > 0) {
    hash = hash * 31u + slots[head];
    head = head == DEQUE_CAPACITY - 1u ? 0 : head + 1u;
    if (--size > 0) {
      tail = tail == 0 ? DEQUE_CAPACITY - 1u : tail - 1u;
      hash = hash * 37u + slots[tail];
      --size;
    }
  }
  return hash;
}

uint32_t deque_ring_modulo(const uint32_t *values, size_t count,
                           size_t capacity) {
  uint32_t slots[DEQUE_CAPACITY] = {0};
  size_t head = 0, size = 0;
  uint32_t hash = 0;
  if (capacity == 0 || capacity > DEQUE_CAPACITY)
    return 0;
  for (size_t i = 0; i < count && size < capacity; ++i, ++size) {
    if (values[i] & 1u) {
      head = (head + capacity - 1u) % capacity;
      slots[head] = values[i];
    } else {
      slots[(head + size) % capacity] = values[i];
    }
  }
  while (size > 0) {
    hash = hash * 31u + slots[head];
    head = (head + 1u) % capacity;
    if (--size > 0)
      hash = hash * 37u + slots[(head + --size) % capacity];
  }
  return hash;
}

int linked_push_front(struct linked_deque *deque, uint32_t value) {
  struct deque_node *node = malloc(sizeof(*node));
  if (node == NULL)
    return 0;
  node->value = value;
  node->prev = NULL;
  node->next = deque->front;
  if (deque->front != NULL)
    deque->front->prev = node;
  else
    deque->back = node;
  deque->front = node;
  return 1;
}

int linked_push_back(struct linked_deque *deque, uint32_t value) {
  struct deque_node *node = malloc(sizeof(*node));
  if (node == NULL)
    return 0;
  node->value = value;
  node->prev = deque->back;
  node->next = NULL;
  if (deque->back != NULL)
    deque->back->next = node;
  else
    deque->front = node;
  deque->back = node;
  return 1;
}

// Both pop functions require a non-empty deque.
uint32_t linked_pop_front(struct linked_deque *deque) {
  struct deque_node *node = deque->front;
  uint32_t value = node->value;
  deque->front = node->next;
  if (deque->front != NULL)
    deque->front->prev = NULL;
  else
    deque->back = NULL;
  free(node);
  return value;
}

uint32_t linked_pop_back(struct linked_deque *deque) {
  struct deque_node *node = deque->back;
  uint32_t value = node->value;
  deque->back = node->prev;
  if (deque->back != NULL)
    deque->back->next = NULL;
  else
    deque->front = NULL;
  free(node);
  return value;
}

uint32_t deque_linked_nodes(const uint32_t *values, size_t count) {
  struct linked_deque deque = {NULL, NULL};
  uint32_t hash = 0;
  for (size_t i = 0; i < count; ++i) {
    int pushed = (values[i] & 1u) ? linked_push_front(&deque, values[i])
                                  : linked_push_back(&deque, values[i]);
    if (!pushed)
      break;
  }
  while (deque.front != NULL) {
    hash = hash * 31u + linked_pop_front(&deque);
    if (deque.back != NULL)
      hash = hash * 37u + linked_pop_back(&deque);
  }
  return hash;
}

int main(int argc, char **argv) {
  uint32_t values[48];
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];
  for (size_t i = 0; i < 48; ++i)
    values[i] = seed + ((uint32_t)(i * 7u) ^ (uint32_t)(i >> 1));
  size_t capacity = 48u + ((size_t)argc & 15u);
  uint32_t result = deque_ring_mask(values, 48) +
                    deque_ring_branch(values + 1, 47) +
                    deque_ring_modulo(values + 2, 46, capacity) +
                    deque_linked_nodes(values + 3, 45);
  return (int)(result & 0x7fu) + (argv[0][0] == 0);
}