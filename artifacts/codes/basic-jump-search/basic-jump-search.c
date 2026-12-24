#include <stddef.h>
#include <stdint.h>

// Variants contrast step size, block-end checks, recursive vs iterative, and scan direction.
size_t jump_block_size_sqrt(size_t count) {
  size_t step = 0;
  while ((step + 1) * (step + 1) <= count)
    ++step;
  return step > 0 ? step : 1;
}

size_t jump_search_fixed_step(const int32_t *arr, size_t count, size_t step, int32_t target) {
  if (count == 0)
    return 0;
  size_t stride = step > 0 ? step : 1;
  size_t prev = 0;
  size_t end = stride < count ? stride : count;
  while (arr[end - 1] < target) {
    prev = end;
    if (prev >= count)
      return count;
    end = (prev + stride < count) ? (prev + stride) : count;
  }
  while (prev < end) {
    if (arr[prev] == target)
      return prev;
    ++prev;
  }
  return count;
}

size_t jump_search_sqrt_step(const int32_t *arr, size_t count, int32_t target) {
  size_t step = jump_block_size_sqrt(count);
  return jump_search_fixed_step(arr, count, step, target);
}

size_t jump_search_power2_step(const int32_t *arr, size_t count, unsigned shift, int32_t target) {
  if (count == 0)
    return 0;
  size_t step = (size_t)1 << (shift & 5u);
  size_t prev = 0;
  size_t end = step < count ? step : count;
  while (arr[end - 1] < target) {
    prev = end;
    if (prev >= count)
      return count;
    end = (prev + step < count) ? (prev + step) : count;
  }
  for (size_t i = prev; i < end; ++i) {
    if (arr[i] == target)
      return i;
  }
  return count;
}

size_t jump_search_pointer_walk(const int32_t *arr, size_t count, size_t step, int32_t target) {
  if (count == 0)
    return 0;
  size_t stride = step > 0 ? step : 1;
  const int32_t *limit = arr + count;
  const int32_t *prev = arr;
  const int32_t *end = (size_t)(limit - arr) > stride ? arr + stride : limit;
  while (end[-1] < target) {
    prev = end;
    if (prev == limit)
      return count;
    end = (size_t)(limit - prev) > stride ? prev + stride : limit;
  }
  for (const int32_t *p = prev; p != end; ++p) {
    if (*p == target)
      return (size_t)(p - arr);
  }
  return count;
}

size_t jump_search_reverse_block(const int32_t *arr, size_t count, size_t step, int32_t target) {
  if (count == 0)
    return 0;
  size_t stride = step > 0 ? step : 1;
  size_t prev = 0;
  size_t end = stride < count ? stride : count;
  while (arr[end - 1] < target) {
    prev = end;
    if (prev >= count)
      return count;
    end = (prev + stride < count) ? (prev + stride) : count;
  }
  size_t i = end;
  while (i > prev) {
    --i;
    if (arr[i] == target)
      return i;
  }
  return count;
}

size_t jump_search_two_level(const int32_t *arr, size_t count, size_t base_step, int32_t target) {
  if (count == 0)
    return 0;
  size_t s1 = base_step > 0 ? base_step : 1;
  size_t s2 = s1 * s1;
  size_t prev = 0;
  size_t end = s2 < count ? s2 : count;
  while (arr[end - 1] < target) {
    prev = end;
    if (prev >= count)
      return count;
    end = (prev + s2 < count) ? (prev + s2) : count;
  }
  size_t sub_end = (prev + s1 < end) ? (prev + s1) : end;
  while (arr[sub_end - 1] < target) {
    prev = sub_end;
    if (prev >= end)
      return count;
    sub_end = (prev + s1 < end) ? (prev + s1) : end;
  }
  for (size_t i = prev; i < sub_end; ++i) {
    if (arr[i] == target)
      return i;
  }
  return count;
}

size_t jump_search_branchless_block(const int32_t *arr, size_t count, size_t step,
                                    int32_t target) {
  if (count == 0)
    return 0;
  size_t stride = step > 0 ? step : 1;
  size_t prev = 0;
  for (size_t i = stride; i < count; i += stride)
    prev = (arr[i - 1] < target) ? i : prev;
  size_t end = (prev + stride < count) ? (prev + stride) : count;
  for (size_t i = prev; i < end; ++i) {
    if (arr[i] == target)
      return i;
  }
  return count;
}

size_t jump_search_recursive(const int32_t *arr, size_t count, size_t prev, size_t step,
                             int32_t target) {
  if (prev >= count)
    return count;
  size_t stride = step > 0 ? step : 1;
  size_t end = (prev + stride < count) ? (prev + stride) : count;
  if (arr[end - 1] < target)
    return jump_search_recursive(arr, count, end, stride, target);
  for (size_t i = prev; i < end; ++i) {
    if (arr[i] == target)
      return i;
  }
  return count;
}

size_t jump_search_lower_bound(const int32_t *arr, size_t count, size_t step, int32_t target) {
  if (count == 0)
    return 0;
  size_t stride = step > 0 ? step : 1;
  size_t prev = 0;
  size_t end = stride < count ? stride : count;
  while (arr[end - 1] < target) {
    prev = end;
    if (prev >= count)
      return count;
    end = (prev + stride < count) ? (prev + stride) : count;
  }
  while (prev < end && arr[prev] < target)
    ++prev;
  return prev;
}

size_t jump_search_gallop_step(const int32_t *arr, size_t count, int32_t target) {
  if (count == 0)
    return 0;
  if (arr[0] >= target)
    return (arr[0] == target) ? 0 : count;
  size_t prev = 0;
  size_t bound = 1;
  while (bound < count && arr[bound] < target) {
    prev = bound;
    bound *= 2;
  }
  size_t end = bound < count ? bound + 1 : count;
  for (size_t i = prev; i < end; ++i) {
    if (arr[i] == target)
      return i;
  }
  return count;
}

int main(int argc, char **argv) {
  enum { N = 64 };
  int32_t sorted[N];
  uint32_t seed = (uint32_t)argc;
  if (argv[0][0])
    seed += (uint32_t)(unsigned char)argv[0][0];

  int32_t cur = (int32_t)(seed & 7u);
  for (size_t i = 0; i < N; ++i) {
    cur += (int32_t)((i + seed) % 3u) + 1;
    sorted[i] = cur;
  }

  int32_t target = sorted[(seed * 5u + 9u) & (N - 1u)];
  int32_t miss_target = sorted[(seed * 3u + 4u) & (N - 1u)] + 1;
  size_t step = (seed & 3u) + 4u;

  uint64_t acc = 0;
  acc += jump_block_size_sqrt(N);
  acc += jump_search_fixed_step(sorted, N, step, target);
  acc += jump_search_sqrt_step(sorted, N, target);
  acc += jump_search_power2_step(sorted, N, (unsigned)(seed & 3u), target);
  acc += jump_search_pointer_walk(sorted, N, step, target);
  acc += jump_search_reverse_block(sorted, N, step, target);
  acc += jump_search_two_level(sorted, N, 3u, target);
  acc += jump_search_branchless_block(sorted, N, step, target);
  acc += jump_search_recursive(sorted, N, 0, step, target);
  acc += jump_search_lower_bound(sorted, N, step, miss_target);
  acc += jump_search_gallop_step(sorted, N, target);

  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
