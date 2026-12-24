#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

typedef struct Pair {
  uint32_t key;
  uint32_t value;
} Pair;

typedef struct Node {
  Pair pair;
  struct Node *next;
} Node;

bool list_push_front(Node **head, uint32_t key, uint32_t value) {
  Node *node = malloc(sizeof *node);
  if (node == NULL)
    return false;
  node->pair.key = key;
  node->pair.value = value;
  node->next = *head;
  *head = node;
  return true;
}

// Requires ascending keys; an equal key is placed before older bindings.
bool list_insert_sorted(Node **head, uint32_t key, uint32_t value) {
  Node **link = head;
  while (*link != NULL && (*link)->pair.key < key)
    link = &(*link)->next;
  return list_push_front(link, key, value);
}

bool list_upsert(Node **head, uint32_t key, uint32_t value) {
  for (Node *node = *head; node != NULL; node = node->next) {
    if (node->pair.key == key) {
      node->pair.value = value;
      return true;
    }
  }
  return list_push_front(head, key, value);
}

uint32_t list_lookup_iterative(const Node *node, uint32_t key,
                               uint32_t fallback) {
  for (; node != NULL; node = node->next) {
    if (node->pair.key == key)
      return node->pair.value;
  }
  return fallback;
}

uint32_t list_lookup_tail_recursive(const Node *node, uint32_t key,
                                    uint32_t fallback) {
  if (node == NULL)
    return fallback;
  if (node->pair.key == key)
    return node->pair.value;
  return list_lookup_tail_recursive(node->next, key, fallback);
}

uint32_t list_sum_matches_recursive(const Node *node, uint32_t key) {
  if (node == NULL)
    return 0;
  uint32_t rest = list_sum_matches_recursive(node->next, key);
  return node->pair.key == key ? node->pair.value + rest : rest;
}

uint32_t list_lookup_sorted(const Node *node, uint32_t key,
                            uint32_t fallback) {
  while (node != NULL && node->pair.key < key)
    node = node->next;
  if (node != NULL && node->pair.key == key)
    return node->pair.value;
  return fallback;
}

uint32_t list_lookup_move_to_front(Node **head, uint32_t key,
                                   uint32_t fallback) {
  for (Node **link = head; *link != NULL; link = &(*link)->next) {
    Node *node = *link;
    if (node->pair.key == key) {
      *link = node->next;
      node->next = *head;
      *head = node;
      return node->pair.value;
    }
  }
  return fallback;
}

bool list_remove_first(Node **head, uint32_t key) {
  for (Node **link = head; *link != NULL; link = &(*link)->next) {
    Node *node = *link;
    if (node->pair.key == key) {
      *link = node->next;
      free(node);
      return true;
    }
  }
  return false;
}

uint32_t array_lookup_first(const Pair *pairs, size_t count, uint32_t key,
                            uint32_t fallback) {
  for (size_t i = 0; i < count; ++i) {
    if (pairs[i].key == key)
      return pairs[i].value;
  }
  return fallback;
}

uint32_t array_lookup_latest(const Pair *pairs, size_t count, uint32_t key,
                             uint32_t fallback) {
  while (count > 0) {
    --count;
    if (pairs[count].key == key)
      return pairs[count].value;
  }
  return fallback;
}

uint32_t array_lookup_full_scan_select(const Pair *pairs, size_t count,
                                       uint32_t key, uint32_t fallback) {
  uint32_t result = fallback;
  for (size_t i = 0; i < count; ++i) {
    uint32_t mask = 0u - (uint32_t)(pairs[i].key == key);
    result = (pairs[i].value & mask) | (result & ~mask);
  }
  return result;
}

void list_free(Node *node) {
  while (node != NULL) {
    Node *next = node->next;
    free(node);
    node = next;
  }
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];
  Pair pairs[64];
  Node *recent = NULL;
  Node *sorted = NULL;
  Node *unique = NULL;
  bool ok = true;

  for (size_t i = 0; i < 64 && ok; ++i) {
    pairs[i].key = ((uint32_t)i * 7u + seed) % 23u;
    pairs[i].value = (uint32_t)i * 13u + seed;
    ok = list_push_front(&recent, pairs[i].key, pairs[i].value) &&
         list_insert_sorted(&sorted, pairs[i].key, pairs[i].value) &&
         list_upsert(&unique, pairs[i].key, pairs[i].value);
  }

  uint32_t result = 1;
  if (ok) {
    uint32_t key = seed % 29u;
    result = list_lookup_iterative(recent, key, seed);
    result += list_lookup_tail_recursive(unique, (key + 1u) % 23u, 3u);
    result += list_sum_matches_recursive(recent, key);
    result += list_lookup_sorted(sorted, (key + 2u) % 29u, 5u);
    result += list_lookup_move_to_front(&unique, (key + 3u) % 23u, 7u);
    result += unique->pair.key;
    result += (uint32_t)list_remove_first(&recent, key);
    result += list_lookup_iterative(recent, key, 11u);
    result += array_lookup_first(pairs, 64, key, 13u);
    result += array_lookup_latest(pairs, 64, (key + 4u) % 29u, 17u);
    result += array_lookup_full_scan_select(pairs, 64, (key + 5u) % 29u, 19u);
  }

  list_free(recent);
  list_free(sorted);
  list_free(unique);
  return (int)(result & 0x7fu) + (argv[0][0] == 0);
}