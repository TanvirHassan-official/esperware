#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

// Each search returns the 1-based position before reordering, or 0 on a miss.
typedef struct Node {
  uint32_t key;
  uint32_t hits;
  struct Node *next;
} Node;

int list_push_front(Node **head, uint32_t key) {
  Node *node = malloc(sizeof(*node));
  if (node == NULL)
    return 0;
  node->key = key;
  node->hits = 0;
  node->next = *head;
  *head = node;
  return 1;
}

void list_free(Node *head) {
  while (head != NULL) {
    Node *next = head->next;
    free(head);
    head = next;
  }
}

size_t list_find_move_to_front(Node **head, uint32_t key) {
  size_t position = 1;
  for (Node **link = head; *link != NULL; link = &(*link)->next) {
    Node *node = *link;
    if (node->key == key) {
      *link = node->next;
      node->next = *head;
      *head = node;
      return position;
    }
    ++position;
  }
  return 0;
}

size_t list_find_transpose(Node **head, uint32_t key) {
  Node **previous_link = NULL;
  size_t position = 1;
  for (Node **link = head; *link != NULL; link = &(*link)->next) {
    Node *node = *link;
    if (node->key == key) {
      if (previous_link != NULL) {
        Node *previous = *previous_link;
        previous->next = node->next;
        node->next = previous;
        *previous_link = node;
      }
      return position;
    }
    previous_link = link;
    ++position;
  }
  return 0;
}

size_t list_find_frequency_count(Node **head, uint32_t key) {
  size_t position = 1;
  for (Node **link = head; *link != NULL; link = &(*link)->next) {
    Node *node = *link;
    if (node->key == key) {
      ++node->hits;
      *link = node->next;
      Node **spot = head;
      while (*spot != NULL && (*spot)->hits >= node->hits)
        spot = &(*spot)->next;
      node->next = *spot;
      *spot = node;
      return position;
    }
    ++position;
  }
  return 0;
}

size_t array_find_move_to_front(uint32_t *keys, size_t count, uint32_t key) {
  for (size_t i = 0; i < count; ++i) {
    if (keys[i] == key) {
      for (size_t j = i; j > 0; --j)
        keys[j] = keys[j - 1];
      keys[0] = key;
      return i + 1;
    }
  }
  return 0;
}

size_t array_find_transpose(uint32_t *keys, size_t count, uint32_t key) {
  for (size_t i = 0; i < count; ++i) {
    if (keys[i] == key) {
      if (i > 0) {
        keys[i] = keys[i - 1];
        keys[i - 1] = key;
      }
      return i + 1;
    }
  }
  return 0;
}

int main(int argc, char **argv) {
  Node *front_list = NULL;
  Node *transpose_list = NULL;
  Node *frequency_list = NULL;
  uint32_t front_array[16];
  uint32_t transpose_array[16];
  for (size_t i = 0; i < 16; ++i) {
    uint32_t key = (uint32_t)i + (uint32_t)argc;
    front_array[i] = key;
    transpose_array[i] = key;
    if (!list_push_front(&front_list, key) ||
        !list_push_front(&transpose_list, key) ||
        !list_push_front(&frequency_list, key)) {
      list_free(front_list);
      list_free(transpose_list);
      list_free(frequency_list);
      return 1;
    }
  }

  uint64_t total = 0;
  size_t seed = argv[0][0] != '\0';
  for (size_t i = 0; i < 64; ++i) {
    uint32_t query = (uint32_t)((i * i + seed) % 20u) + (uint32_t)argc;
    total += list_find_move_to_front(&front_list, query);
    total += list_find_transpose(&transpose_list, query);
    total += list_find_frequency_count(&frequency_list, query);
    total += array_find_move_to_front(front_array, 16, query);
    total += array_find_transpose(transpose_array, 16, query);
  }
  total += front_list->key + transpose_list->key + frequency_list->key;
  total += front_array[0] + transpose_array[0];

  list_free(front_list);
  list_free(transpose_list);
  list_free(frequency_list);
  return (int)(total & 0x7fu) + (argv[0][0] == 0);
}