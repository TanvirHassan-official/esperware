#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

enum { RING_SLOTS = 7, MASKED_SLOTS = 8, SHIFT_SLOTS = 8 };

struct node {
  uint32_t value;
  struct node *next;
};

struct linked_fifo {
  struct node *head;
  struct node *tail;
};

// Same FIFO order, different storage: shifted array, wrapped indices, nodes.
uint32_t shifting_queue(const uint32_t *values, size_t count) {
  uint32_t items[SHIFT_SLOTS] = {0};
  size_t size = 0;
  uint32_t order = 0;
  for (size_t i = 0; i < count; ++i) {
    if (size == SHIFT_SLOTS) {
      order = order * 31u + items[0];
      for (size_t j = 1; j < SHIFT_SLOTS; ++j)
        items[j - 1] = items[j];
      --size;
    }
    items[size++] = values[i];
  }
  for (size_t i = 0; i < size; ++i)
    order = order * 31u + items[i];
  return order;
}

uint32_t modulo_ring_queue(const uint32_t *values, size_t count) {
  uint32_t items[RING_SLOTS] = {0};
  size_t head = 0;
  size_t size = 0;
  uint32_t order = 0;
  for (size_t i = 0; i < count; ++i) {
    if (size == RING_SLOTS) {
      order = order * 31u + items[head];
      head = (head + 1u) % RING_SLOTS;
      --size;
    }
    items[(head + size) % RING_SLOTS] = values[i];
    ++size;
  }
  for (; size > 0; --size, head = (head + 1u) % RING_SLOTS)
    order = order * 31u + items[head];
  return order;
}

uint32_t masked_ring_queue(const uint32_t *values, size_t count) {
  uint32_t items[MASKED_SLOTS] = {0};
  uint32_t head = 0;
  uint32_t tail = 0;
  uint32_t order = 0;
  for (size_t i = 0; i < count; ++i) {
    // Counters run freely; unsigned tail - head stays equal to the size.
    if (tail - head == MASKED_SLOTS)
      order = order * 31u + items[head++ & (MASKED_SLOTS - 1u)];
    items[tail++ & (MASKED_SLOTS - 1u)] = values[i];
  }
  while (head != tail)
    order = order * 31u + items[head++ & (MASKED_SLOTS - 1u)];
  return order;
}

static int linked_enqueue(struct linked_fifo *queue, uint32_t value) {
  struct node *item = malloc(sizeof *item);
  if (item == NULL)
    return 0;
  item->value = value;
  item->next = NULL;
  if (queue->tail != NULL)
    queue->tail->next = item;
  else
    queue->head = item;
  queue->tail = item;
  return 1;
}

static uint32_t linked_dequeue(struct linked_fifo *queue) {
  struct node *item = queue->head;
  uint32_t value = item->value;
  queue->head = item->next;
  if (queue->head == NULL)
    queue->tail = NULL;
  free(item);
  return value;
}

uint32_t linked_queue(const uint32_t *values, size_t count) {
  struct linked_fifo queue = {NULL, NULL};
  uint32_t order = 0;
  for (size_t i = 0; i < count; ++i) {
    if (!linked_enqueue(&queue, values[i]))
      break;
  }
  while (queue.head != NULL)
    order = order * 31u + linked_dequeue(&queue);
  return order;
}

int main(int argc, char **argv) {
  uint32_t values[64];
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];
  for (size_t i = 0; i < 64; ++i)
    values[i] = seed * 17u + (uint32_t)i * 13u;
  uint32_t result = shifting_queue(values, 64);
  result ^= modulo_ring_queue(values + 1, 63);
  result ^= masked_ring_queue(values + 2, 62);
  result ^= linked_queue(values + 3, 61);
  return (int)((result + (argv[0][0] == 0)) & 0x7fu);
}