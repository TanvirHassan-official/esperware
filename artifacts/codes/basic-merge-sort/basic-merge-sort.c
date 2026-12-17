#include <stddef.h>
#include <stdint.h>

struct list_node {
  int32_t value;
  struct list_node *next;
};

void merge_runs_branching(const int32_t *source, size_t left, size_t middle,
                          size_t right, int32_t *target) {
  size_t i = left;
  size_t j = middle;
  size_t out = left;
  while (i < middle && j < right) {
    if (source[j] < source[i])
      target[out++] = source[j++];
    else
      target[out++] = source[i++];
  }
  while (i < middle)
    target[out++] = source[i++];
  while (j < right)
    target[out++] = source[j++];
}

size_t merge_runs_branchless(const int32_t *source, size_t left, size_t middle,
                             size_t right, int32_t *target) {
  size_t i = left;
  size_t j = middle;
  size_t out = left;
  size_t right_taken = 0;
  while (i < middle && j < right) {
    int32_t first = source[i];
    int32_t second = source[j];
    size_t take_right = (size_t)(second < first);
    target[out++] = take_right ? second : first;
    i += 1u - take_right;
    j += take_right;
    right_taken += take_right;
  }
  while (i < middle)
    target[out++] = source[i++];
  while (j < right)
    target[out++] = source[j++];
  return right_taken;
}

size_t merge_sort_top_down(int32_t *values, int32_t *scratch, size_t left,
                           size_t right) {
  if (right - left < 2)
    return 0;
  size_t middle = left + (right - left) / 2;
  size_t merges = 1;
  merges += merge_sort_top_down(values, scratch, left, middle);
  merges += merge_sort_top_down(values, scratch, middle, right);
  merge_runs_branching(values, left, middle, right, scratch);
  for (size_t i = left; i < right; ++i)
    values[i] = scratch[i];
  return merges;
}

int32_t *merge_sort_bottom_up(int32_t *values, int32_t *scratch, size_t count) {
  int32_t *source = values;
  int32_t *target = scratch;
  for (size_t width = 1; width < count; width *= 2) {
    for (size_t left = 0; left < count; left += 2 * width) {
      size_t middle = count - left > width ? left + width : count;
      size_t right = count - middle > width ? middle + width : count;
      merge_runs_branching(source, left, middle, right, target);
    }
    int32_t *held = source;
    source = target;
    target = held;
  }
  return source;
}

struct list_node *merge_lists(struct list_node *first,
                              struct list_node *second) {
  struct list_node *head = NULL;
  struct list_node **tail = &head;
  while (first != NULL && second != NULL) {
    struct list_node **lower =
        second->value < first->value ? &second : &first;
    *tail = *lower;
    tail = &(*lower)->next;
    *lower = (*lower)->next;
  }
  *tail = first != NULL ? first : second;
  return head;
}

struct list_node *merge_sort_list(struct list_node *head) {
  if (head == NULL || head->next == NULL)
    return head;
  struct list_node *slow = head;
  struct list_node *fast = head->next;
  while (fast != NULL && fast->next != NULL) {
    slow = slow->next;
    fast = fast->next->next;
  }
  struct list_node *second = slow->next;
  slow->next = NULL;
  return merge_lists(merge_sort_list(head), merge_sort_list(second));
}

int main(int argc, char **argv) {
  int32_t recursive[64];
  int32_t iterative[64];
  int32_t scratch[64];
  int32_t spare[64];
  struct list_node nodes[64];
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];
  for (size_t i = 0; i < 64; ++i) {
    uint32_t mixed = (uint32_t)i * 37u + seed;
    recursive[i] = (int32_t)(mixed % 101u) - 50;
    iterative[i] = (int32_t)(mixed % 89u) - 44;
    nodes[i].value = (int32_t)(mixed % 97u) - 48;
    nodes[i].next = i + 1 < 64 ? &nodes[i + 1] : NULL;
  }

  size_t merges = merge_sort_top_down(recursive, scratch, 0, 64);
  const int32_t *sorted = merge_sort_bottom_up(iterative, spare, 64);

  int32_t joined[128];
  int32_t merged[128];
  for (size_t i = 0; i < 64; ++i) {
    joined[i] = recursive[i];
    joined[i + 64] = sorted[i];
  }
  size_t right_taken = merge_runs_branchless(joined, 0, 64, 128, merged);

  uint32_t digest = (uint32_t)(merges + right_taken);
  for (size_t i = 0; i < 128; ++i)
    digest = digest * 31u + (uint32_t)merged[i];
  for (const struct list_node *node = merge_sort_list(&nodes[0]); node != NULL;
       node = node->next)
    digest = digest * 31u + (uint32_t)node->value;
  return (int)(digest & 0x7fu) + (argv[0][0] == 0);
}