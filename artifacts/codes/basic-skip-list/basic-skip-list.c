#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#define SKIP_MAX_LEVEL 6u

// Searches contrast descent shapes; updates contrast saved slots and in-place unlinking.
struct skip_node {
  uint32_t key;
  size_t height;
  struct skip_node *next[];
};

struct skip_list {
  struct skip_node *head[SKIP_MAX_LEVEL];
};

size_t height_from_key_bits(uint32_t key) {
  uint32_t bits = (key * UINT32_C(2654435761)) >> 16;
  size_t height = 1;
  while (height < SKIP_MAX_LEVEL && (bits & 1u) != 0u) {
    ++height;
    bits >>= 1;
  }
  return height;
}

struct skip_node *node_create(uint32_t key, size_t height) {
  struct skip_node *node =
      malloc(sizeof *node + height * sizeof node->next[0]);
  if (node == NULL)
    return NULL;
  node->key = key;
  node->height = height;
  for (size_t level = 0; level < height; ++level)
    node->next[level] = NULL;
  return node;
}

int insert_with_predecessor_slots(struct skip_list *list, uint32_t key) {
  struct skip_node **slots[SKIP_MAX_LEVEL];
  struct skip_node **links = list->head;
  for (size_t level = SKIP_MAX_LEVEL; level-- > 0;) {
    while (links[level] != NULL && links[level]->key < key)
      links = links[level]->next;
    slots[level] = &links[level];
  }
  if (*slots[0] != NULL && (*slots[0])->key == key)
    return 0;

  struct skip_node *node = node_create(key, height_from_key_bits(key));
  if (node == NULL)
    return -1;
  for (size_t level = 0; level < node->height; ++level) {
    node->next[level] = *slots[level];
    *slots[level] = node;
  }
  return 1;
}

int erase_during_descent(struct skip_list *list, uint32_t key) {
  struct skip_node **links = list->head;
  struct skip_node *victim = NULL;
  for (size_t level = SKIP_MAX_LEVEL; level-- > 0;) {
    while (links[level] != NULL && links[level]->key < key)
      links = links[level]->next;
    if (links[level] != NULL && links[level]->key == key) {
      victim = links[level];
      links[level] = victim->next[level];
    }
  }
  if (victim == NULL)
    return 0;
  free(victim);
  return 1;
}

int contains_iterative_descent(const struct skip_list *list, uint32_t key) {
  struct skip_node *const *links = list->head;
  for (size_t level = SKIP_MAX_LEVEL; level-- > 0;) {
    while (links[level] != NULL && links[level]->key < key)
      links = links[level]->next;
  }
  return links[0] != NULL && links[0]->key == key;
}

int contains_early_exit(const struct skip_list *list, uint32_t key) {
  struct skip_node *const *links = list->head;
  for (size_t level = SKIP_MAX_LEVEL; level-- > 0;) {
    const struct skip_node *next = links[level];
    while (next != NULL && next->key < key) {
      links = next->next;
      next = links[level];
    }
    if (next != NULL && next->key == key)
      return 1;
  }
  return 0;
}

int contains_tail_recursive(struct skip_node *const *links, size_t level,
                            uint32_t key) {
  if (links[level] != NULL && links[level]->key < key)
    return contains_tail_recursive(links[level]->next, level, key);
  if (level == 0)
    return links[0] != NULL && links[0]->key == key;
  return contains_tail_recursive(links, level - 1, key);
}

int contains_bottom_level_scan(const struct skip_list *list, uint32_t key) {
  const struct skip_node *node = list->head[0];
  while (node != NULL && node->key < key)
    node = node->next[0];
  return node != NULL && node->key == key;
}

uint64_t sum_key_range(const struct skip_list *list, uint32_t low,
                       uint32_t high) {
  struct skip_node *const *links = list->head;
  for (size_t level = SKIP_MAX_LEVEL; level-- > 0;) {
    while (links[level] != NULL && links[level]->key < low)
      links = links[level]->next;
  }
  uint64_t sum = 0;
  for (const struct skip_node *node = links[0];
       node != NULL && node->key < high; node = node->next[0])
    sum += node->key;
  return sum;
}

void list_destroy(struct skip_list *list) {
  struct skip_node *node = list->head[0];
  while (node != NULL) {
    struct skip_node *next = node->next[0];
    free(node);
    node = next;
  }
  for (size_t level = 0; level < SKIP_MAX_LEVEL; ++level)
    list->head[level] = NULL;
}

int main(int argc, char **argv) {
  struct skip_list list = {{NULL}};
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];
  uint64_t score = 0;

  for (uint32_t i = 0; i < 64u; ++i) {
    int status = insert_with_predecessor_slots(&list, (i * 37u + seed) % 101u);
    if (status < 0) {
      list_destroy(&list);
      return 1;
    }
    score += (uint64_t)status;
  }

  for (uint32_t i = 0; i < 64u; ++i) {
    uint32_t key = (i * 13u + seed) % 101u;
    score += (uint64_t)contains_iterative_descent(&list, key);
    score += (uint64_t)contains_early_exit(&list, key) * 3u;
    score += (uint64_t)contains_tail_recursive(list.head,
                                               SKIP_MAX_LEVEL - 1u, key) *
             5u;
    score += (uint64_t)contains_bottom_level_scan(&list, key) * 7u;
  }

  for (uint32_t i = 0; i < 16u; ++i)
    score += (uint64_t)erase_during_descent(&list, (i * 11u + seed) % 101u);

  score += sum_key_range(&list, seed % 31u, 50u + seed % 47u);
  list_destroy(&list);
  return (int)(score & 0x7fu) + (argv[0][0] == 0);
}