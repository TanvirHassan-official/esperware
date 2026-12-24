#include <stddef.h>
#include <stdint.h>

// Variants contrast probe arithmetic, clamping, loop vs recursion, and fallback.
size_t interp_search_u64_probe(const int32_t *arr, size_t count, int32_t target) {
  if (count == 0)
    return 0;
  size_t lo = 0;
  size_t hi = count - 1;
  while (lo <= hi && target >= arr[lo] && target <= arr[hi]) {
    if (arr[lo] == arr[hi])
      return (arr[lo] == target) ? lo : count;
    uint64_t num = (uint64_t)((int64_t)target - (int64_t)arr[lo]);
    uint64_t den = (uint64_t)((int64_t)arr[hi] - (int64_t)arr[lo]);
    size_t pos = lo + (size_t)((num * (uint64_t)(hi - lo)) / den);
    if (arr[pos] == target)
      return pos;
    if (arr[pos] < target)
      lo = pos + 1;
    else if (pos > lo)
      hi = pos - 1;
    else
      break;
  }
  return count;
}

size_t interp_search_fixed_q16(const int32_t *arr, size_t count, int32_t target) {
  if (count == 0)
    return 0;
  size_t lo = 0;
  size_t hi = count - 1;
  while (lo <= hi && target >= arr[lo] && target <= arr[hi]) {
    if (arr[lo] == arr[hi])
      return (arr[lo] == target) ? lo : count;
    uint64_t num = (uint64_t)((int64_t)target - (int64_t)arr[lo]);
    uint64_t den = (uint64_t)((int64_t)arr[hi] - (int64_t)arr[lo]);
    uint64_t frac_q16 = (num << 16) / den;
    size_t pos = lo + (size_t)(((uint64_t)(hi - lo) * frac_q16) >> 16);
    if (arr[pos] == target)
      return pos;
    if (arr[pos] < target)
      lo = pos + 1;
    else if (pos > lo)
      hi = pos - 1;
    else
      break;
  }
  return count;
}

size_t interp_search_clamped_mid(const int32_t *arr, size_t count, int32_t target) {
  if (count == 0)
    return 0;
  size_t lo = 0;
  size_t hi = count - 1;
  while (lo <= hi && target >= arr[lo] && target <= arr[hi]) {
    if (arr[lo] == arr[hi])
      return (arr[lo] == target) ? lo : count;
    uint64_t num = (uint64_t)((int64_t)target - (int64_t)arr[lo]);
    uint64_t den = (uint64_t)((int64_t)arr[hi] - (int64_t)arr[lo]);
    size_t est = lo + (size_t)((num * (uint64_t)(hi - lo)) / den);
    size_t mid = lo + (hi - lo) / 2;
    size_t pos = (est * 3 + mid) / 4;
    if (arr[pos] == target)
      return pos;
    if (arr[pos] < target)
      lo = pos + 1;
    else if (pos > lo)
      hi = pos - 1;
    else
      break;
  }
  return count;
}

size_t interp_search_linear_fallback(const int32_t *arr, size_t count, int32_t target,
                                     size_t threshold) {
  if (count == 0)
    return 0;
  size_t lo = 0;
  size_t hi = count - 1;
  while (lo <= hi && (hi - lo) > threshold && target >= arr[lo] && target <= arr[hi]) {
    if (arr[lo] == arr[hi])
      return (arr[lo] == target) ? lo : count;
    uint64_t num = (uint64_t)((int64_t)target - (int64_t)arr[lo]);
    uint64_t den = (uint64_t)((int64_t)arr[hi] - (int64_t)arr[lo]);
    size_t pos = lo + (size_t)((num * (uint64_t)(hi - lo)) / den);
    if (arr[pos] == target)
      return pos;
    if (arr[pos] < target)
      lo = pos + 1;
    else if (pos > lo)
      hi = pos - 1;
    else
      return count;
  }
  for (size_t i = lo; i <= hi; ++i) {
    if (arr[i] == target)
      return i;
  }
  return count;
}

size_t interp_search_binary_fallback(const int32_t *arr, size_t count, int32_t target) {
  if (count == 0)
    return 0;
  size_t lo = 0;
  size_t hi = count - 1;
  unsigned iter = 0;
  while (lo <= hi && target >= arr[lo] && target <= arr[hi]) {
    if (arr[lo] == arr[hi])
      return (arr[lo] == target) ? lo : count;
    size_t pos = lo + (hi - lo) / 2;
    if ((iter & 1u) == 0u) {
      uint64_t num = (uint64_t)((int64_t)target - (int64_t)arr[lo]);
      uint64_t den = (uint64_t)((int64_t)arr[hi] - (int64_t)arr[lo]);
      pos = lo + (size_t)((num * (uint64_t)(hi - lo)) / den);
    }
    ++iter;
    if (arr[pos] == target)
      return pos;
    if (arr[pos] < target)
      lo = pos + 1;
    else if (pos > lo)
      hi = pos - 1;
    else
      break;
  }
  return count;
}

size_t interp_search_recursive(const int32_t *arr, size_t count, size_t lo, size_t hi,
                               int32_t target) {
  if (count == 0 || lo > hi || target < arr[lo] || target > arr[hi])
    return count;
  if (arr[lo] == arr[hi])
    return (arr[lo] == target) ? lo : count;
  uint64_t num = (uint64_t)((int64_t)target - (int64_t)arr[lo]);
  uint64_t den = (uint64_t)((int64_t)arr[hi] - (int64_t)arr[lo]);
  size_t pos = lo + (size_t)((num * (uint64_t)(hi - lo)) / den);
  if (arr[pos] == target)
    return pos;
  if (arr[pos] < target)
    return interp_search_recursive(arr, count, pos + 1, hi, target);
  if (pos > lo)
    return interp_search_recursive(arr, count, lo, pos - 1, target);
  return count;
}

size_t interp_search_lower_bound(const int32_t *arr, size_t count, int32_t target) {
  if (count == 0)
    return 0;
  size_t lo = 0;
  size_t hi = count - 1;
  while (lo < hi && target > arr[lo] && target <= arr[hi]) {
    if (arr[lo] == arr[hi])
      return lo;
    uint64_t num = (uint64_t)((int64_t)target - (int64_t)arr[lo]);
    uint64_t den = (uint64_t)((int64_t)arr[hi] - (int64_t)arr[lo]);
    size_t pos = lo + (size_t)((num * (uint64_t)(hi - lo)) / den);
    if (arr[pos] < target)
      lo = pos + 1;
    else if (pos < hi)
      hi = pos;
    else if (arr[hi - 1] < target)
      return hi;
    else
      --hi;
  }
  return (target <= arr[lo]) ? lo : count;
}

size_t interp_search_two_segment(const int32_t *arr, size_t count, int32_t target) {
  if (count == 0)
    return 0;
  size_t lo = 0;
  size_t hi = count - 1;
  while (lo <= hi && target >= arr[lo] && target <= arr[hi]) {
    if (arr[lo] == arr[hi])
      return (arr[lo] == target) ? lo : count;
    size_t mid = lo + (hi - lo) / 2;
    size_t seg_lo = (target > arr[mid]) ? mid : lo;
    size_t seg_hi = (target > arr[mid]) ? hi : mid;
    if (arr[seg_lo] == arr[seg_hi])
      return (arr[seg_lo] == target) ? seg_lo : count;
    uint64_t num = (uint64_t)((int64_t)target - (int64_t)arr[seg_lo]);
    uint64_t den = (uint64_t)((int64_t)arr[seg_hi] - (int64_t)arr[seg_lo]);
    size_t pos = seg_lo + (size_t)((num * (uint64_t)(seg_hi - seg_lo)) / den);
    if (arr[pos] == target)
      return pos;
    if (arr[pos] < target)
      lo = pos + 1;
    else if (pos > lo)
      hi = pos - 1;
    else
      break;
  }
  return count;
}

size_t interp_search_unsigned_keys(const uint32_t *arr, size_t count, uint32_t target) {
  if (count == 0)
    return 0;
  size_t lo = 0;
  size_t hi = count - 1;
  while (lo <= hi && target >= arr[lo] && target <= arr[hi]) {
    if (arr[lo] == arr[hi])
      return (arr[lo] == target) ? lo : count;
    uint64_t num = (uint64_t)(target - arr[lo]);
    uint64_t den = (uint64_t)(arr[hi] - arr[lo]);
    size_t pos = lo + (size_t)((num * (uint64_t)(hi - lo)) / den);
    if (arr[pos] == target)
      return pos;
    if (arr[pos] < target)
      lo = pos + 1;
    else if (pos > lo)
      hi = pos - 1;
    else
      break;
  }
  return count;
}

size_t interp_search_branchless_update(const int32_t *arr, size_t count, int32_t target) {
  if (count == 0)
    return 0;
  size_t lo = 0;
  size_t hi = count - 1;
  while (lo <= hi && target >= arr[lo] && target <= arr[hi]) {
    if (arr[lo] == arr[hi])
      return (arr[lo] == target) ? lo : count;
    uint64_t num = (uint64_t)((int64_t)target - (int64_t)arr[lo]);
    uint64_t den = (uint64_t)((int64_t)arr[hi] - (int64_t)arr[lo]);
    size_t pos = lo + (size_t)((num * (uint64_t)(hi - lo)) / den);
    if (arr[pos] == target)
      return pos;
    int32_t go_right = arr[pos] < target;
    if (!go_right && pos == lo)
      break;
    lo = go_right ? (pos + 1) : lo;
    hi = go_right ? hi : (pos - 1);
  }
  return count;
}

unsigned interp_search_step_count(const int32_t *arr, size_t count, int32_t target) {
  if (count == 0)
    return 0;
  size_t lo = 0;
  size_t hi = count - 1;
  unsigned steps = 0;
  while (lo <= hi && target >= arr[lo] && target <= arr[hi]) {
    ++steps;
    if (arr[lo] == arr[hi])
      break;
    uint64_t num = (uint64_t)((int64_t)target - (int64_t)arr[lo]);
    uint64_t den = (uint64_t)((int64_t)arr[hi] - (int64_t)arr[lo]);
    size_t pos = lo + (size_t)((num * (uint64_t)(hi - lo)) / den);
    if (arr[pos] == target)
      return steps;
    if (arr[pos] < target)
      lo = pos + 1;
    else if (pos > lo)
      hi = pos - 1;
    else
      break;
  }
  return steps;
}

int main(int argc, char **argv) {
  enum { N = 64 };
  int32_t sorted[N];
  uint32_t usorted[N];
  uint32_t seed = (uint32_t)argc;
  if (argv[0][0])
    seed += (uint32_t)(unsigned char)argv[0][0];

  int32_t cur = (int32_t)(seed & 15u);
  for (size_t i = 0; i < N; ++i) {
    cur += (int32_t)((i + seed) % 3u) + 2;
    sorted[i] = cur;
    usorted[i] = (uint32_t)(cur + 100);
  }

  int32_t target = sorted[(seed * 7u + 13u) & (N - 1u)];
  int32_t miss_target = sorted[(seed * 5u + 3u) & (N - 1u)] + 1;
  uint32_t utarget = usorted[(seed * 7u + 13u) & (N - 1u)];

  uint64_t acc = 0;
  acc += interp_search_u64_probe(sorted, N, target);
  acc += interp_search_fixed_q16(sorted, N, target);
  acc += interp_search_clamped_mid(sorted, N, target);
  acc += interp_search_linear_fallback(sorted, N, target, 6u);
  acc += interp_search_binary_fallback(sorted, N, target);
  acc += interp_search_recursive(sorted, N, 0, N - 1, target);
  acc += interp_search_lower_bound(sorted, N, miss_target);
  acc += interp_search_two_segment(sorted, N, target);
  acc += interp_search_unsigned_keys(usorted, N, utarget);
  acc += interp_search_branchless_update(sorted, N, target);
  acc += interp_search_step_count(sorted, N, target);

  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
