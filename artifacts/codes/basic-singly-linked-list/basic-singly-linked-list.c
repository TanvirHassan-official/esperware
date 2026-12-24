#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

typedef struct Node {
  uint32_t value;
  struct Node *next;
} Node;

bool list_push_front(Node **head, uint32_t value) {
  Node *node = malloc(sizeof *node);
  if (node == NULL)
    return false;
  node->value = value;
  node->next = *head;
  *head = node;
  return true;
}

bool list_push_back(Node **head, uint32_t value) {
  Node **link = head;
  while (*link != NULL)
    link = &(*link)->next;
  return list_push_front(link, value);
}

bool list_insert_sorted(Node **head, uint32_t value) {
  Node **link = head;
  while (*link != NULL && (*link)->value < value)
    link = &(*link)->next;
  return list_push_front(link, value);
}

uint64_t list_sum_iterative(const Node *head) {
  uint64_t sum = 0;
  for (const Node *node = head; node != NULL; node = node->next)
    sum += node->value;
  return sum;
}

uint64_t list_sum_recursive(const Node *head) {
  if (head == NULL)
    return 0;
  return head->value + list_sum_recursive(head->next);
}

size_t list_length_tail_recursive(const Node *head, size_t length) {
  if (head == NULL)
    return length;
  return list_length_tail_recursive(head->next, length + 1);
}

size_t list_find_index(const Node *head, uint32_t value) {
  size_t index = 0;
  while (head != NULL && head->value != value) {
    head = head->next;
    ++index;
  }
  return index;
}

uint32_t list_middle_two_pointer(const Node *head) {
  const Node *slow = head;
  const Node *fast = head;
  while (fast != NULL && fast->next != NULL) {
    slow = slow->next;
    fast = fast->next->next;
  }
  return slow != NULL ? slow->value : 0u;
}

bool list_remove_with_previous(Node **head, uint32_t value) {
  Node *previous = NULL;
  Node *node = *head;
  while (node != NULL && node->value != value) {
    previous = node;
    node = node->next;
  }
  if (node == NULL)
    return false;
  if (previous == NULL)
    *head = node->next;
  else
    previous->next = node->next;
  free(node);
  return true;
}

bool list_remove_with_link(Node **head, uint32_t value) {
  Node **link = head;
  while (*link != NULL && (*link)->value != value)
    link = &(*link)->next;
  if (*link == NULL)
    return false;
  Node *removed = *link;
  *link = removed->next;
  free(removed);
  return true;
}

Node *list_reverse_iterative(Node *head) {
  Node *previous = NULL;
  while (head != NULL) {
    Node *next = head->next;
    head->next = previous;
    previous = head;
    head = next;
  }
  return previous;
}

Node *list_reverse_recursive(Node *head) {
  if (head == NULL || head->next == NULL)
    return head;
  Node *reversed = list_reverse_recursive(head->next);
  head->next->next = head;
  head->next = NULL;
  return reversed;
}

void list_free(Node *head) {
  while (head != NULL) {
    Node *next = head->next;
    free(head);
    head = next;
  }
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];
  Node *stack_order = NULL;
  Node *queue_order = NULL;
  Node *sorted = NULL;
  bool ok = true;
  for (uint32_t i = 0; ok && i < 64u; ++i) {
    uint32_t value = (i * 37u + seed) % 101u;
    ok = list_push_front(&stack_order, value) &&
         list_push_back(&queue_order, value) &&
         list_insert_sorted(&sorted, value);
  }

  uint64_t total = 0;
  if (ok) {
    uint32_t target = (20u * 37u + seed) % 101u;
    total += list_find_index(stack_order, target);
    total += list_remove_with_previous(&stack_order, target);
    total += list_remove_with_link(&queue_order, target);
    stack_order = list_reverse_iterative(stack_order);
    queue_order = list_reverse_recursive(queue_order);
    total += list_sum_iterative(stack_order);
    total += list_sum_recursive(queue_order);
    total += list_length_tail_recursive(queue_order, 0);
    total += list_middle_two_pointer(sorted);
    total += list_find_index(queue_order, target);
  }

  list_free(stack_order);
  list_free(queue_order);
  list_free(sorted);
  return (int)(total & 0x7fu) + (argv[0][0] == 0);
}