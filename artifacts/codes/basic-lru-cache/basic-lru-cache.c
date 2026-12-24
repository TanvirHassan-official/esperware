#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#define CAPACITY 4u
#define KEY_RANGE 8u
#define EMPTY_KEY UINT32_MAX

// One eviction policy with recency kept as stamps, order, links, or bits.
struct IndexNode {
  uint32_t key;
  uint8_t prev;
  uint8_t next;
};

struct ListNode {
  uint32_t key;
  struct ListNode *prev;
  struct ListNode *next;
};

struct List {
  struct ListNode *head;
  struct ListNode *tail;
  size_t size;
};

uint32_t lru_timestamp_scan(const uint32_t *keys, size_t count) {
  uint32_t slots[CAPACITY] = {0};
  size_t stamps[CAPACITY] = {0};
  uint32_t trace = 0;
  for (size_t i = 0; i < count; ++i) {
    size_t victim = 0;
    size_t way = 0;
    for (; way < CAPACITY; ++way) {
      if (stamps[way] != 0 && slots[way] == keys[i])
        break;
      if (stamps[way] < stamps[victim])
        victim = way;
    }
    uint32_t code = 1;
    if (way == CAPACITY) {
      way = victim;
      code = stamps[way] != 0 ? slots[way] + 2u : 0u;
      slots[way] = keys[i];
    }
    stamps[way] = i + 1u;
    trace = trace * 31u + code;
  }
  return trace;
}

uint32_t lru_shift_array(const uint32_t *keys, size_t count) {
  uint32_t slots[CAPACITY] = {0};
  size_t used = 0;
  uint32_t trace = 0;
  for (size_t i = 0; i < count; ++i) {
    size_t pos = 0;
    while (pos < used && slots[pos] != keys[i])
      ++pos;
    uint32_t code = 1;
    if (pos == used) {
      if (used < CAPACITY) {
        code = 0;
        ++used;
      } else {
        pos = CAPACITY - 1u;
        code = slots[pos] + 2u;
      }
    }
    for (; pos > 0; --pos)
      slots[pos] = slots[pos - 1u];
    slots[0] = keys[i];
    trace = trace * 31u + code;
  }
  return trace;
}

// Node CAPACITY is the sentinel: its next is newest and its prev is oldest.
void index_ring_init(struct IndexNode *nodes) {
  for (size_t i = 0; i <= CAPACITY; ++i) {
    nodes[i].key = EMPTY_KEY;
    nodes[i].prev = (uint8_t)((i + CAPACITY) % (CAPACITY + 1u));
    nodes[i].next = (uint8_t)((i + 1u) % (CAPACITY + 1u));
  }
}

void index_move_to_front(struct IndexNode *nodes, uint8_t at) {
  nodes[nodes[at].prev].next = nodes[at].next;
  nodes[nodes[at].next].prev = nodes[at].prev;
  nodes[at].prev = (uint8_t)CAPACITY;
  nodes[at].next = nodes[CAPACITY].next;
  nodes[nodes[at].next].prev = at;
  nodes[CAPACITY].next = at;
}

uint32_t lru_index_list(const uint32_t *keys, size_t count) {
  struct IndexNode nodes[CAPACITY + 1u];
  index_ring_init(nodes);
  uint32_t trace = 0;
  for (size_t i = 0; i < count; ++i) {
    uint8_t at = nodes[CAPACITY].next;
    while (at != CAPACITY && nodes[at].key != keys[i])
      at = nodes[at].next;
    uint32_t code = 1;
    if (at == CAPACITY) {
      at = nodes[CAPACITY].prev;
      code = nodes[at].key != EMPTY_KEY ? nodes[at].key + 2u : 0u;
      nodes[at].key = keys[i];
    }
    index_move_to_front(nodes, at);
    trace = trace * 31u + code;
  }
  return trace;
}

uint32_t lru_direct_map(const uint32_t *keys, size_t count) {
  struct IndexNode nodes[CAPACITY + 1u];
  uint8_t node_of[KEY_RANGE];
  index_ring_init(nodes);
  for (size_t k = 0; k < KEY_RANGE; ++k)
    node_of[k] = (uint8_t)CAPACITY;
  uint32_t trace = 0;
  for (size_t i = 0; i < count; ++i) {
    uint32_t key = keys[i] % KEY_RANGE;
    uint8_t at = node_of[key];
    uint32_t code = 1;
    if (at == CAPACITY) {
      at = nodes[CAPACITY].prev;
      code = 0;
      if (nodes[at].key != EMPTY_KEY) {
        code = nodes[at].key + 2u;
        node_of[nodes[at].key] = (uint8_t)CAPACITY;
      }
      nodes[at].key = key;
      node_of[key] = at;
    }
    index_move_to_front(nodes, at);
    trace = trace * 31u + code;
  }
  return trace;
}

struct ListNode *list_find(const struct List *list, uint32_t key) {
  struct ListNode *node = list->head;
  while (node != NULL && node->key != key)
    node = node->next;
  return node;
}

void list_unlink(struct List *list, struct ListNode *node) {
  if (node->prev != NULL)
    node->prev->next = node->next;
  else
    list->head = node->next;
  if (node->next != NULL)
    node->next->prev = node->prev;
  else
    list->tail = node->prev;
  --list->size;
}

void list_push_front(struct List *list, struct ListNode *node) {
  node->prev = NULL;
  node->next = list->head;
  if (list->head != NULL)
    list->head->prev = node;
  else
    list->tail = node;
  list->head = node;
  ++list->size;
}

void list_free(struct List *list) {
  struct ListNode *node = list->head;
  while (node != NULL) {
    struct ListNode *next = node->next;
    free(node);
    node = next;
  }
}

uint32_t lru_heap_list(const uint32_t *keys, size_t count) {
  struct List list = {NULL, NULL, 0};
  uint32_t trace = 0;
  for (size_t i = 0; i < count; ++i) {
    struct ListNode *node = list_find(&list, keys[i]);
    uint32_t code = 1;
    if (node != NULL) {
      list_unlink(&list, node);
    } else if (list.size == CAPACITY) {
      node = list.tail;
      code = node->key + 2u;
      list_unlink(&list, node);
    } else {
      node = malloc(sizeof *node);
      if (node == NULL)
        break;
      code = 0;
    }
    node->key = keys[i];
    list_push_front(&list, node);
    trace = trace * 31u + code;
  }
  list_free(&list);
  return trace;
}

// Bit c of rows[r] means way r was used more recently than way c.
uint32_t lru_age_matrix(const uint32_t *keys, size_t count) {
  uint32_t slots[CAPACITY] = {EMPTY_KEY, EMPTY_KEY, EMPTY_KEY, EMPTY_KEY};
  uint32_t rows[CAPACITY] = {0};
  uint32_t trace = 0;
  for (size_t i = 0; i < count; ++i) {
    size_t hit = CAPACITY;
    size_t oldest = 0;
    for (size_t w = CAPACITY; w-- > 0;) {
      hit = slots[w] == keys[i] ? w : hit;
      oldest = rows[w] == 0 ? w : oldest;
    }
    size_t way = hit < CAPACITY ? hit : oldest;
    uint32_t evicted = slots[way] != EMPTY_KEY ? slots[way] + 2u : 0u;
    uint32_t code = hit < CAPACITY ? 1u : evicted;
    slots[way] = keys[i];
    rows[way] = (1u << CAPACITY) - 1u;
    for (size_t w = 0; w < CAPACITY; ++w)
      rows[w] &= ~(1u << way);
    trace = trace * 31u + code;
  }
  return trace;
}

int main(int argc, char **argv) {
  uint32_t keys[64];
  size_t seed = (size_t)argc + (unsigned char)argv[0][0];
  for (size_t i = 0; i < 64; ++i)
    keys[i] = (uint32_t)((i * 5u + i / 3u + seed) % KEY_RANGE);
  uint32_t result = lru_timestamp_scan(keys, 64) +
                    lru_shift_array(keys, 64) * 3u +
                    lru_index_list(keys, 64) * 5u +
                    lru_direct_map(keys, 64) * 7u +
                    lru_heap_list(keys, 64) * 11u +
                    lru_age_matrix(keys, 64) * 13u;
  return (int)(result & 0x7fu) + (argv[0][0] == 0);
}