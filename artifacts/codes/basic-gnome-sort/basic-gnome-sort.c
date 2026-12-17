#include <stddef.h>
#include <stdint.h>

// One-position stepping, contrasted by cursor form, control flow, and selects.
size_t gnome_sort_index_step(int32_t *values, size_t count) {
  size_t position = 0;
  size_t steps = 0;
  while (position < count) {
    if (position == 0 || values[position - 1] <= values[position]) {
      ++position;
    } else {
      int32_t saved = values[position];
      values[position] = values[position - 1];
      values[position - 1] = saved;
      --position;
    }
    ++steps;
  }
  return steps;
}

size_t gnome_sort_teleport(int32_t *values, size_t count) {
  size_t position = 1;
  size_t next = 2;
  size_t jumps = 0;
  while (position < count) {
    if (values[position - 1] <= values[position]) {
      position = next++;
      ++jumps;
    } else {
      int32_t saved = values[position];
      values[position] = values[position - 1];
      values[position - 1] = saved;
      if (--position == 0)
        position = next++;
    }
  }
  return jumps;
}

size_t gnome_sort_pointer_walk(int32_t *values, size_t count) {
  int32_t *cursor = values;
  int32_t *end = values + count;
  size_t swaps = 0;
  while (cursor != end) {
    if (cursor == values || cursor[-1] <= *cursor) {
      ++cursor;
    } else {
      int32_t saved = *cursor;
      *cursor = cursor[-1];
      cursor[-1] = saved;
      --cursor;
      ++swaps;
    }
  }
  return swaps;
}

size_t gnome_sort_tail_recursive(int32_t *values, size_t count,
                                 size_t position, size_t retreats) {
  if (position >= count)
    return retreats;
  if (position == 0 || values[position - 1] <= values[position])
    return gnome_sort_tail_recursive(values, count, position + 1, retreats);
  int32_t saved = values[position];
  values[position] = values[position - 1];
  values[position - 1] = saved;
  return gnome_sort_tail_recursive(values, count, position - 1, retreats + 1);
}

size_t gnome_sort_branchless_step(int32_t *values, size_t count) {
  size_t position = 1;
  size_t comparisons = 0;
  while (position < count) {
    int32_t left = values[position - 1];
    int32_t right = values[position];
    int out_of_order = left > right;
    values[position - 1] = out_of_order ? right : left;
    values[position] = out_of_order ? left : right;
    position = out_of_order ? position - (size_t)(position > 1) : position + 1;
    ++comparisons;
  }
  return comparisons;
}

int main(int argc, char **argv) {
  int32_t indexed[64];
  int32_t teleported[64];
  int32_t walked[64];
  int32_t recursed[64];
  int32_t selected[64];
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];
  for (size_t i = 0; i < 64; ++i) {
    int32_t value = (int32_t)(((uint32_t)i * 37u + seed) % 101u) - 50;
    indexed[i] = value;
    teleported[i] = value;
    walked[i] = value;
    recursed[i] = value;
    selected[i] = value;
  }
  size_t stats = gnome_sort_index_step(indexed, 64);
  stats += gnome_sort_teleport(teleported, 64) * 3u;
  stats += gnome_sort_pointer_walk(walked, 64) * 5u;
  stats += gnome_sort_tail_recursive(recursed, 64, 0, 0) * 7u;
  stats += gnome_sort_branchless_step(selected, 64) * 11u;

  uint32_t hash = (uint32_t)stats;
  for (size_t i = 0; i < 64; ++i) {
    hash = hash * 31u + (uint32_t)indexed[i];
    hash = hash * 31u + (uint32_t)teleported[i];
    hash = hash * 31u + (uint32_t)walked[i];
    hash = hash * 31u + (uint32_t)recursed[i];
    hash = hash * 31u + (uint32_t)selected[i];
  }
  return (int)(hash & 0x7fu) + (argv[0][0] == 0);
}