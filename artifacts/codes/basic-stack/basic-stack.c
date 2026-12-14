#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

// The same LIFO order is kept by an index, a pointer, heap links, or call frames.
enum { STACK_CAPACITY = 64 };

typedef struct Node {
  uint32_t value;
  struct Node *next;
} Node;

uint32_t index_stack_drain(const uint32_t *values, size_t count) {
  uint32_t items[STACK_CAPACITY];
  size_t size = 0;
  for (size_t i = 0; i < count && size < STACK_CAPACITY; ++i)
    items[size++] = values[i];

  uint32_t result = 0;
  while (size > 0)
    result = result * 31u + items[--size];
  return result;
}

uint32_t pointer_stack_drain(const uint32_t *values, size_t count) {
  uint32_t items[STACK_CAPACITY];
  uint32_t *top = items;
  const uint32_t *limit = items + STACK_CAPACITY;
  for (size_t i = 0; i < count && top != limit; ++i)
    *top++ = values[i];

  uint32_t result = 0;
  while (top != items)
    result = result * 31u + *--top;
  return result;
}

int linked_stack_push(Node **top, uint32_t value) {
  Node *node = malloc(sizeof *node);
  if (node == NULL)
    return 0;
  node->value = value;
  node->next = *top;
  *top = node;
  return 1;
}

// The stack must not be empty.
uint32_t linked_stack_pop(Node **top) {
  Node *node = *top;
  uint32_t value = node->value;
  *top = node->next;
  free(node);
  return value;
}

uint32_t linked_stack_drain(const uint32_t *values, size_t count) {
  Node *top = NULL;
  int complete = 1;
  for (size_t i = 0; complete && i < count; ++i)
    complete = linked_stack_push(&top, values[i]);

  uint32_t result = 0;
  while (top != NULL)
    result = result * 31u + linked_stack_pop(&top);
  return complete ? result : 0u;
}

uint32_t call_stack_drain(const uint32_t *values, size_t count) {
  if (count == 0)
    return 0;
  uint32_t above = call_stack_drain(values + 1, count - 1);
  return above * 31u + values[0];
}

int main(int argc, char **argv) {
  uint32_t values[STACK_CAPACITY];
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];
  for (size_t i = 0; i < STACK_CAPACITY; ++i)
    values[i] = (uint32_t)i * 7u + seed;

  uint32_t result = index_stack_drain(values, STACK_CAPACITY) +
                    pointer_stack_drain(values, STACK_CAPACITY - 3) +
                    linked_stack_drain(values, STACK_CAPACITY - 7) +
                    call_stack_drain(values, STACK_CAPACITY - 12);
  return (int)(result & 0x7fu) + (argv[0][0] == 0);
}