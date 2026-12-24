#include <stddef.h>
#include <stdint.h>

#define CAPACITY 64u
#define NIL UINT32_MAX

// Free lists differ in link form, initialization, reuse order, and fit search.
union Block {
  union Block *next;
  uint32_t value;
};

struct IndexList {
  uint32_t next[CAPACITY];
  uint32_t head;
};

struct LazyPool {
  union Block blocks[CAPACITY];
  union Block *free_head;
  size_t used;
};

struct FifoList {
  uint32_t next[CAPACITY];
  uint32_t head;
  uint32_t tail;
};

struct Span {
  uint32_t offset;
  uint32_t size;
  struct Span *next;
};

union Block *pointer_list_link(union Block *blocks, size_t count) {
  union Block *head = NULL;
  while (count > 0) {
    --count;
    blocks[count].next = head;
    head = &blocks[count];
  }
  return head;
}

union Block *pointer_list_pop(union Block **head) {
  union Block *block = *head;
  if (block != NULL)
    *head = block->next;
  return block;
}

void pointer_list_push(union Block **head, union Block *block) {
  block->next = *head;
  *head = block;
}

void index_list_link(struct IndexList *list) {
  for (uint32_t i = 0; i < CAPACITY; ++i)
    list->next[i] = i + 1u < CAPACITY ? i + 1u : NIL;
  list->head = 0;
}

uint32_t index_list_pop(struct IndexList *list) {
  uint32_t slot = list->head;
  if (slot != NIL)
    list->head = list->next[slot];
  return slot;
}

void index_list_push(struct IndexList *list, uint32_t slot) {
  list->next[slot] = list->head;
  list->head = slot;
}

union Block *lazy_pool_alloc(struct LazyPool *pool) {
  if (pool->free_head != NULL)
    return pointer_list_pop(&pool->free_head);
  if (pool->used < CAPACITY)
    return &pool->blocks[pool->used++];
  return NULL;
}

void fifo_list_push(struct FifoList *list, uint32_t slot) {
  list->next[slot] = NIL;
  if (list->tail == NIL)
    list->head = slot;
  else
    list->next[list->tail] = slot;
  list->tail = slot;
}

uint32_t fifo_list_pop(struct FifoList *list) {
  uint32_t slot = list->head;
  if (slot != NIL) {
    list->head = list->next[slot];
    if (list->head == NIL)
      list->tail = NIL;
  }
  return slot;
}

void address_ordered_coalescing_insert(struct Span **head, struct Span *span) {
  struct Span *prev = NULL;
  struct Span *next = *head;
  while (next != NULL && next->offset < span->offset) {
    prev = next;
    next = next->next;
  }
  span->next = next;
  if (next != NULL && span->offset + span->size == next->offset) {
    span->size += next->size;
    span->next = next->next;
  }
  if (prev != NULL && prev->offset + prev->size == span->offset) {
    prev->size += span->size;
    prev->next = span->next;
  } else if (prev != NULL) {
    prev->next = span;
  } else {
    *head = span;
  }
}

uint32_t span_carve_front(struct Span **link, uint32_t size) {
  struct Span *span = *link;
  uint32_t offset = span->offset;
  span->offset += size;
  span->size -= size;
  if (span->size == 0)
    *link = span->next;
  return offset;
}

uint32_t first_fit_take(struct Span **head, uint32_t size) {
  for (struct Span **link = head; *link != NULL; link = &(*link)->next) {
    if ((*link)->size >= size)
      return span_carve_front(link, size);
  }
  return NIL;
}

uint32_t best_fit_take(struct Span **head, uint32_t size) {
  struct Span **best = NULL;
  for (struct Span **link = head; *link != NULL; link = &(*link)->next) {
    if ((*link)->size >= size &&
        (best == NULL || (*link)->size < (*best)->size))
      best = link;
  }
  return best != NULL ? span_carve_front(best, size) : NIL;
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];
  uint32_t result = 0;

  union Block blocks[CAPACITY];
  union Block *head = pointer_list_link(blocks, CAPACITY);
  union Block *live[CAPACITY];
  for (uint32_t i = 0; i < CAPACITY; ++i) {
    live[i] = pointer_list_pop(&head);
    if (live[i] != NULL)
      live[i]->value = seed + i;
  }
  for (uint32_t i = seed % 3u; i < CAPACITY; i += 3u) {
    if (live[i] != NULL) {
      result += live[i]->value;
      pointer_list_push(&head, live[i]);
    }
  }
  union Block *reused = pointer_list_pop(&head);
  if (reused != NULL)
    result += (uint32_t)(reused - blocks);

  struct IndexList indices;
  index_list_link(&indices);
  uint32_t taken[32];
  for (uint32_t i = 0; i < 32u; ++i)
    taken[i] = index_list_pop(&indices);
  for (uint32_t i = 0; i < 32u; i += seed % 5u + 2u)
    index_list_push(&indices, taken[i]);
  result += index_list_pop(&indices);

  struct LazyPool pool;
  pool.free_head = NULL;
  pool.used = 0;
  union Block *lazy[16];
  for (uint32_t i = 0; i < 16u; ++i)
    lazy[i] = lazy_pool_alloc(&pool);
  if (lazy[seed % 16u] != NULL)
    pointer_list_push(&pool.free_head, lazy[seed % 16u]);
  union Block *recycled = lazy_pool_alloc(&pool);
  union Block *fresh = lazy_pool_alloc(&pool);
  if (recycled != NULL && fresh != NULL)
    result += (uint32_t)(recycled - pool.blocks) +
              (uint32_t)(fresh - pool.blocks);

  struct FifoList fifo;
  fifo.head = NIL;
  fifo.tail = NIL;
  for (uint32_t i = 0; i < 16u; ++i)
    fifo_list_push(&fifo, (i * 7u + seed) % CAPACITY);
  result += fifo_list_pop(&fifo);
  result += fifo_list_pop(&fifo);

  struct Span spans[8];
  struct Span *free_spans = NULL;
  for (uint32_t i = 0; i < 8u; ++i) {
    uint32_t slot = (i * 3u) % 8u;
    spans[slot].offset = slot * 16u;
    spans[slot].size =
        (slot + seed) % 3u == 0 ? 16u : 4u + (seed + slot * 5u) % 8u;
    address_ordered_coalescing_insert(&free_spans, &spans[slot]);
  }
  result += first_fit_take(&free_spans, 3u + seed % 6u);
  result += best_fit_take(&free_spans, 2u + seed % 5u);
  for (const struct Span *span = free_spans; span != NULL; span = span->next)
    result += span->offset ^ span->size;

  return (int)(result & 0x7fu) + (argv[0][0] == 0);
}