#include <stddef.h>
#include <stdint.h>

enum { INPUT_COUNT = 64, SHELF_SLOTS = 128 };

struct shelf {
  uint32_t values[SHELF_SLOTS];
  uint8_t used[SHELF_SLOTS];
};

size_t spread_with_gaps(struct shelf *shelf, const uint32_t *sorted,
                        size_t count) {
  for (size_t i = 0; i < SHELF_SLOTS; ++i)
    shelf->used[i] = 0;
  for (size_t i = 0; i < count; ++i) {
    shelf->values[2 * i] = sorted[i];
    shelf->used[2 * i] = 1;
  }
  return 2 * count;
}

size_t find_position_skipping_gaps(const struct shelf *shelf, size_t span,
                                   uint32_t key) {
  size_t low = 0;
  size_t high = span;
  while (low < high) {
    size_t middle = low + (high - low) / 2;
    size_t probe = middle;
    while (probe < high && !shelf->used[probe])
      ++probe;
    if (probe < high && shelf->values[probe] <= key)
      low = probe + 1;
    else
      high = middle;
  }
  return low;
}

size_t insert_shifting_to_gap(struct shelf *shelf, size_t position,
                              uint32_t key) {
  size_t gap = position;
  // The rebalance schedule guarantees a free slot at or after position.
  while (shelf->used[gap])
    ++gap;
  for (size_t i = gap; i > position; --i)
    shelf->values[i] = shelf->values[i - 1];
  shelf->values[position] = key;
  shelf->used[gap] = 1;
  return gap + 1;
}

size_t collect_occupied_branchless(const struct shelf *shelf,
                                   uint32_t packed[SHELF_SLOTS]) {
  size_t count = 0;
  for (size_t i = 0; i < SHELF_SLOTS; ++i) {
    packed[count] = shelf->values[i];
    count += shelf->used[i];
  }
  return count;
}

size_t library_sort(uint32_t *values, size_t count) {
  struct shelf shelf = {0};
  uint32_t packed[SHELF_SLOTS] = {0};
  size_t span = 0;
  size_t rebalance_at = 1;
  for (size_t i = 0; i < count && i < INPUT_COUNT; ++i) {
    if (i == rebalance_at) {
      size_t held = collect_occupied_branchless(&shelf, packed);
      span = spread_with_gaps(&shelf, packed, held);
      rebalance_at *= 2;
    }
    size_t position = find_position_skipping_gaps(&shelf, span, values[i]);
    size_t end = insert_shifting_to_gap(&shelf, position, values[i]);
    if (end > span)
      span = end;
  }
  size_t total = collect_occupied_branchless(&shelf, packed);
  for (size_t i = 0; i < total; ++i)
    values[i] = packed[i];
  return total;
}

int main(int argc, char **argv) {
  uint32_t values[INPUT_COUNT];
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];
  for (size_t i = 0; i < INPUT_COUNT; ++i)
    values[i] = ((uint32_t)i * 37u + seed * 11u) % 101u;

  size_t sorted_count = library_sort(values, INPUT_COUNT);

  struct shelf shelf = {0};
  size_t span = spread_with_gaps(&shelf, values, sorted_count);
  uint32_t key = seed % 101u;
  size_t position = find_position_skipping_gaps(&shelf, span, key);
  size_t end = insert_shifting_to_gap(&shelf, position, key);

  uint32_t packed[SHELF_SLOTS] = {0};
  size_t total = collect_occupied_branchless(&shelf, packed);
  uint32_t mix = 0;
  for (size_t i = 0; i < total; ++i)
    mix = mix * 31u + packed[i];

  return (int)((mix + (uint32_t)(position + end + total)) & 0x7fu) +
         (argv[0][0] == 0);
}