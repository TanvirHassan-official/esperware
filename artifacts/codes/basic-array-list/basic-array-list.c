#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

typedef struct {
  uint32_t *data;
  size_t size;
  size_t capacity;
} ArrayList;

// Capacity doubles so repeated appends cost amortized constant time.
bool array_list_reserve(ArrayList *list, size_t min_capacity) {
  if (min_capacity <= list->capacity)
    return true;
  size_t capacity = list->capacity != 0 ? list->capacity : 4;
  while (capacity < min_capacity) {
    if (capacity > SIZE_MAX / (2 * sizeof *list->data))
      return false;
    capacity *= 2;
  }
  uint32_t *data = realloc(list->data, capacity * sizeof *data);
  if (data == NULL)
    return false;
  list->data = data;
  list->capacity = capacity;
  return true;
}

bool array_list_push_back(ArrayList *list, uint32_t value) {
  if (list->size == list->capacity &&
      !array_list_reserve(list, list->size + 1))
    return false;
  list->data[list->size++] = value;
  return true;
}

bool array_list_insert_shift(ArrayList *list, size_t index, uint32_t value) {
  if (index > list->size || !array_list_reserve(list, list->size + 1))
    return false;
  for (size_t i = list->size; i > index; --i)
    list->data[i] = list->data[i - 1];
  list->data[index] = value;
  ++list->size;
  return true;
}

uint32_t array_list_remove_ordered(ArrayList *list, size_t index) {
  if (index >= list->size)
    return 0;
  uint32_t removed = list->data[index];
  for (size_t i = index + 1; i < list->size; ++i)
    list->data[i - 1] = list->data[i];
  --list->size;
  return removed;
}

uint32_t array_list_remove_swap_last(ArrayList *list, size_t index) {
  if (index >= list->size)
    return 0;
  uint32_t removed = list->data[index];
  list->data[index] = list->data[--list->size];
  return removed;
}

int main(int argc, char **argv) {
  ArrayList list = {NULL, 0, 0};
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];
  if (!array_list_reserve(&list, (size_t)(seed & 7u) + 1))
    return 1;
  for (uint32_t i = 0; i < 64; ++i) {
    if (!array_list_push_back(&list, seed * (i + 1u))) {
      free(list.data);
      return 1;
    }
  }
  if (!array_list_insert_shift(&list, seed % (list.size + 1), seed ^ 0x55u)) {
    free(list.data);
    return 1;
  }
  uint32_t result = array_list_remove_ordered(&list, seed % list.size);
  result += array_list_remove_swap_last(&list, (seed * 3u) % list.size);
  for (size_t i = 0; i < list.size; ++i)
    result = result * 31u + list.data[i];
  free(list.data);
  return (int)(result & 0x7fu) + (argv[0][0] == 0);
}