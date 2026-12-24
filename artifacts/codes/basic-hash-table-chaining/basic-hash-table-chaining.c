#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#define BUCKET_COUNT 16u

typedef struct Node {
  uint32_t key;
  uint32_t value;
  struct Node *next;
} Node;

typedef struct {
  Node *buckets[BUCKET_COUNT];
} HashTable;

// Variants contrast bucket selection, chain insertion, lookup, and removal.
size_t bucket_modulo_prime(uint32_t key) {
  const uint32_t prime_count = 13u;
  uint32_t remainder = key % prime_count;
  return (size_t)remainder;
}

size_t bucket_power_of_two_mask(uint32_t key) {
  const uint32_t mask = BUCKET_COUNT - 1u;
  uint32_t low_bits = key & mask;
  return (size_t)low_bits;
}

size_t bucket_multiply_shift(uint32_t key) {
  const uint32_t multiplier = UINT32_C(2654435769);
  uint32_t product = (uint32_t)(key * multiplier);
  return (size_t)(product >> 28);
}

Node *node_create(uint32_t key, uint32_t value, Node *next) {
  Node *node = malloc(sizeof(*node));
  if (node == NULL)
    return NULL;
  node->key = key;
  node->value = value;
  node->next = next;
  return node;
}

int insert_front(HashTable *table, uint32_t key, uint32_t value) {
  size_t bucket = bucket_multiply_shift(key);
  Node *node = node_create(key, value, table->buckets[bucket]);
  if (node == NULL)
    return 0;
  table->buckets[bucket] = node;
  return 1;
}

int upsert_tail(HashTable *table, uint32_t key, uint32_t value) {
  Node **link = &table->buckets[bucket_multiply_shift(key)];
  while (*link != NULL) {
    if ((*link)->key == key) {
      (*link)->value = value;
      return 1;
    }
    link = &(*link)->next;
  }
  *link = node_create(key, value, NULL);
  return *link != NULL;
}

uint32_t find_iterative(const HashTable *table, uint32_t key,
                        uint32_t missing) {
  const Node *node = table->buckets[bucket_multiply_shift(key)];
  while (node != NULL) {
    if (node->key == key)
      return node->value;
    node = node->next;
  }
  return missing;
}

uint32_t find_chain_recursive(const Node *node, uint32_t key,
                              uint32_t missing) {
  if (node == NULL)
    return missing;
  if (node->key == key)
    return node->value;
  return find_chain_recursive(node->next, key, missing);
}

uint32_t find_move_to_front(HashTable *table, uint32_t key, uint32_t missing) {
  Node **head = &table->buckets[bucket_multiply_shift(key)];
  for (Node **link = head; *link != NULL; link = &(*link)->next) {
    Node *node = *link;
    if (node->key == key) {
      *link = node->next;
      node->next = *head;
      *head = node;
      return node->value;
    }
  }
  return missing;
}

int remove_by_link(HashTable *table, uint32_t key) {
  Node **link = &table->buckets[bucket_multiply_shift(key)];
  while (*link != NULL) {
    Node *node = *link;
    if (node->key == key) {
      *link = node->next;
      free(node);
      return 1;
    }
    link = &node->next;
  }
  return 0;
}

uint32_t longest_chain_length(const HashTable *table) {
  uint32_t longest = 0;
  for (size_t i = 0; i < BUCKET_COUNT; ++i) {
    uint32_t length = 0;
    for (const Node *node = table->buckets[i]; node != NULL; node = node->next)
      ++length;
    if (length > longest)
      longest = length;
  }
  return longest;
}

void table_destroy(HashTable *table) {
  for (size_t i = 0; i < BUCKET_COUNT; ++i) {
    Node *node = table->buckets[i];
    while (node != NULL) {
      Node *next = node->next;
      free(node);
      node = next;
    }
    table->buckets[i] = NULL;
  }
}

int main(int argc, char **argv) {
  HashTable table = {{NULL}};
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];

  for (uint32_t i = 0; i < 64u; ++i) {
    uint32_t key = seed + i * 7u;
    int inserted = (i & 1u) != 0u ? insert_front(&table, key, i + seed)
                                  : upsert_tail(&table, key, i ^ seed);
    if (!inserted) {
      table_destroy(&table);
      return 1;
    }
  }

  if (!upsert_tail(&table, seed, seed * 3u)) {
    table_destroy(&table);
    return 1;
  }

  uint32_t probe = seed + (uint32_t)argc * 14u;
  size_t probe_bucket = bucket_multiply_shift(probe);
  uint32_t result = (uint32_t)bucket_modulo_prime(probe);
  result += (uint32_t)bucket_power_of_two_mask(probe);
  result += find_iterative(&table, seed, 1u);
  result += find_chain_recursive(table.buckets[probe_bucket], probe, 2u);
  result += find_move_to_front(&table, seed + 21u, 3u);
  result += (uint32_t)remove_by_link(&table, probe);
  result += find_iterative(&table, probe, 5u);
  result += longest_chain_length(&table);

  table_destroy(&table);
  return (int)(result & 0x7fu) + (argv[0][0] == 0);
}