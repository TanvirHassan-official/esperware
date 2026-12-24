#include <stddef.h>
#include <stdint.h>

// Brute-force search variants differing in traversal, bounds checks, and branching.
size_t find_first_index(const int32_t *values, size_t count, int32_t target) {
  for (size_t i = 0; i < count; ++i) {
    if (values[i] == target)
      return i;
  }
  return count;
}

size_t find_last_index(const int32_t *values, size_t count, int32_t target) {
  size_t i = count;
  while (i > 0) {
    --i;
    if (values[i] == target)
      return i;
  }
  return count;
}

size_t find_pointer_walk(const int32_t *values, size_t count, int32_t target) {
  const int32_t *end = values + count;
  for (const int32_t *p = values; p != end; ++p) {
    if (*p == target)
      return (size_t)(p - values);
  }
  return count;
}

size_t find_sentinel(const int32_t *values, size_t count, int32_t target) {
  if (count == 0 || count > 64)
    return count;
  int32_t buf[65];
  for (size_t i = 0; i < count; ++i)
    buf[i] = values[i];
  buf[count] = target;
  size_t i = 0;
  while (buf[i] != target)
    ++i;
  return i;
}

size_t find_unrolled4(const int32_t *values, size_t count, int32_t target) {
  size_t i = 0;
  for (; i + 4 <= count; i += 4) {
    if (values[i] == target)
      return i;
    if (values[i + 1] == target)
      return i + 1;
    if (values[i + 2] == target)
      return i + 2;
    if (values[i + 3] == target)
      return i + 3;
  }
  for (; i < count; ++i) {
    if (values[i] == target)
      return i;
  }
  return count;
}

size_t find_branchless_last(const int32_t *values, size_t count, int32_t target) {
  size_t found = count;
  for (size_t i = 0; i < count; ++i) {
    size_t mask = (size_t)0 - (size_t)(values[i] == target);
    found = (i & mask) | (found & ~mask);
  }
  return found;
}

uint32_t count_matches_branch(const int32_t *values, size_t count, int32_t target) {
  uint32_t hits = 0;
  for (size_t i = 0; i < count; ++i) {
    if (values[i] == target)
      ++hits;
  }
  return hits;
}

uint32_t count_matches_branchless(const int32_t *values, size_t count, int32_t target) {
  uint32_t hits = 0;
  for (size_t i = 0; i < count; ++i)
    hits += (uint32_t)(values[i] == target);
  return hits;
}

size_t find_min_index(const int32_t *values, size_t count) {
  if (count == 0)
    return 0;
  size_t best = 0;
  int32_t best_val = values[0];
  for (size_t i = 1; i < count; ++i) {
    if (values[i] < best_val) {
      best_val = values[i];
      best = i;
    }
  }
  return best;
}

uint32_t find_pair_sum_nested(const int32_t *values, size_t count, int64_t target) {
  uint32_t pairs = 0;
  for (size_t i = 0; i < count; ++i) {
    for (size_t j = i + 1; j < count; ++j) {
      if ((int64_t)values[i] + (int64_t)values[j] == target)
        ++pairs;
    }
  }
  return pairs;
}

int64_t find_subarray_max_sum(const int32_t *values, size_t count) {
  if (count == 0)
    return 0;
  int64_t best = values[0];
  for (size_t i = 0; i < count; ++i) {
    int64_t running = 0;
    for (size_t j = i; j < count; ++j) {
      running += values[j];
      if (running > best)
        best = running;
    }
  }
  return best;
}

size_t find_pattern_naive(const int32_t *text, size_t text_len,
                          const int32_t *pat, size_t pat_len) {
  if (pat_len == 0)
    return 0;
  if (pat_len > text_len)
    return text_len;
  for (size_t i = 0; i <= text_len - pat_len; ++i) {
    size_t j = 0;
    while (j < pat_len && text[i + j] == pat[j])
      ++j;
    if (j == pat_len)
      return i;
  }
  return text_len;
}

uint32_t find_grid_target(const int32_t *grid, size_t rows, size_t cols,
                          int32_t target) {
  for (size_t r = 0; r < rows; ++r) {
    size_t base = r * cols;
    for (size_t c = 0; c < cols; ++c) {
      if (grid[base + c] == target)
        return (uint32_t)((r << 8u) | (c & 0xffu));
    }
  }
  return 0xffffu;
}

int main(int argc, char **argv) {
  int32_t values[64];
  for (size_t i = 0; i < 64; ++i) {
    int32_t v = (int32_t)((i * 7u + (size_t)(unsigned)argc * 3u) % 23u) - 11;
    values[i] = v;
  }
  int32_t pat[3] = {values[19], values[20], values[21]};
  int32_t target = values[(size_t)(unsigned)argc & 31u];
  uint32_t acc = 0;
  acc ^= (uint32_t)find_first_index(values, 64, target);
  acc += (uint32_t)find_last_index(values, 64, target) * 3u;
  acc ^= (uint32_t)find_pointer_walk(values, 64, target) * 5u;
  acc += (uint32_t)find_sentinel(values, 64, target) * 7u;
  acc ^= (uint32_t)find_unrolled4(values, 64, target) * 11u;
  acc += (uint32_t)find_branchless_last(values, 64, target) * 13u;
  acc ^= count_matches_branch(values, 64, target) * 17u;
  acc += count_matches_branchless(values, 64, target) * 19u;
  acc ^= (uint32_t)find_min_index(values, 64) * 23u;
  acc += find_pair_sum_nested(values, 64, (int64_t)target) * 29u;
  acc ^= (uint32_t)(uint64_t)find_subarray_max_sum(values, 32);
  acc += (uint32_t)find_pattern_naive(values, 64, pat, 3) * 31u;
  acc ^= find_grid_target(values, 8, 8, target);
  return (int)((acc + (uint32_t)(unsigned char)argv[0][0]) & 0x7fu);
}
