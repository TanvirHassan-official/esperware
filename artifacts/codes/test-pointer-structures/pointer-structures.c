#include <stddef.h>
#include <stdint.h>

typedef struct Node {
  int32_t value;
  struct Node *next;
} Node;

typedef struct {
  uint16_t kind;
  uint16_t flags;
  uint32_t payload;
} Record;

uint64_t sum_nodes(const Node *node) {
  uint64_t sum = 0;
  while (node != NULL) {
    sum += (uint32_t)node->value;
    node = node->next;
  }
  return sum;
}

uint64_t sum_records(const Record *records, size_t count) {
  uint64_t sum = 0;
  for (size_t i = 0; i < count; ++i)
    sum += records[i].payload + records[i].kind + records[i].flags;
  return sum;
}

int main(int argc, char **argv) {
  Node third = {(int32_t)argc + 3, NULL};
  Node second = {(int32_t)argc + 2, &third};
  Node first = {(int32_t)argc + 1, &second};
  Record records[] = {{1, 2, 30}, {4, 5, 60}, {7, 8, 90}};
  return (int)((sum_nodes(&first) + sum_records(records, 3) +
                (unsigned char)argv[0][0]) &
               0x7fu);
}
