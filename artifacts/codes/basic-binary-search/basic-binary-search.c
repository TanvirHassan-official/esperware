#include <stddef.h>
#include <stdint.h>

// Contrasts interval representations, pointer walks, branchless steps, and recursion.
size_t search_closed_interval(const int32_t *values, size_t count,
                              int32_t target) {
  if (count == 0)
    return count;
  size_t lo = 0;
  size_t hi = count - 1u;
  while (lo <= hi) {
    size_t mid = lo + ((hi - lo) >> 1);
    int32_t v = values[mid];
    if (v == target)
      return mid;
    if (v < target) {
      lo = mid + 1u;
    } else {
      if (mid == 0)
        return count;
      hi = mid - 1u;
    }
  }
  return count;
}

size_t search_half_open_lower_bound(const int32_t *values, size_t count,
                                    int32_t target) {
  size_t lo = 0;
  size_t hi = count;
  while (lo < hi) {
    size_t mid = lo + ((hi - lo) >> 1);
    if (values[mid] < target)
      lo = mid + 1u;
    else
      hi = mid;
  }
  return lo;
}

size_t search_half_open_upper_bound(const int32_t *values, size_t count,
                                    int32_t target) {
  size_t lo = 0;
  size_t hi = count;
  while (lo < hi) {
    size_t mid = lo + ((hi - lo) >> 1);
    if (values[mid] <= target)
      lo = mid + 1u;
    else
      hi = mid;
  }
  return lo;
}

size_t search_pointer_interval(const int32_t *values, size_t count,
                               int32_t target) {
  const int32_t *lo = values;
  const int32_t *hi = values + count;
  while (lo < hi) {
    const int32_t *mid = lo + ((size_t)(hi - lo) >> 1);
    if (*mid < target)
      lo = mid + 1;
    else
      hi = mid;
  }
  if (lo != values + count && *lo == target)
    return (size_t)(lo - values);
  return count;
}

size_t search_deferred_equality(const int32_t *values, size_t count,
                                int32_t target) {
  if (count == 0)
    return count;
  size_t lo = 0;
  size_t hi = count - 1u;
  while (lo < hi) {
    size_t mid = lo + ((hi - lo) >> 1);
    if (values[mid] < target)
      lo = mid + 1u;
    else
      hi = mid;
  }
  return values[lo] == target ? lo : count;
}

size_t search_branchless_index(const int32_t *values, size_t count,
                               int32_t target) {
  size_t base = 0;
  size_t len = count;
  while (len > 1u) {
    size_t half = len >> 1;
    size_t probe = base + half;
    base = values[probe] < target ? probe : base;
    len -= half;
  }
  if (count > 0 && values[base] < target && base + 1u < count)
    base += 1u;
  return (count > 0 && values[base] == target) ? base : count;
}

size_t search_branchless_pointer(const int32_t *values, size_t count,
                                 int32_t target) {
  if (count == 0)
    return count;
  const int32_t *base = values;
  size_t len = count;
  while (len > 1u) {
    size_t half = len >> 1;
    base += base[half] < target ? half : 0u;
    len -= half;
  }
  if (*base < target && (size_t)(base - values) + 1u < count)
    ++base;
  return *base == target ? (size_t)(base - values) : count;
}

size_t search_recursive_range(const int32_t *values, size_t lo, size_t hi,
                              int32_t target, size_t miss) {
  if (lo >= hi)
    return miss;
  size_t mid = lo + ((hi - lo) >> 1);
  int32_t v = values[mid];
  if (v == target)
    return mid;
  if (v < target)
    return search_recursive_range(values, mid + 1u, hi, target, miss);
  return search_recursive_range(values, lo, mid, target, miss);
}

size_t search_hybrid_linear_tail(const int32_t *values, size_t count,
                                 int32_t target) {
  size_t lo = 0;
  size_t hi = count;
  while (hi - lo > 8u) {
    size_t mid = lo + ((hi - lo) >> 1);
    if (values[mid] < target)
      lo = mid + 1u;
    else
      hi = mid;
  }
  for (size_t i = lo; i < hi; ++i) {
    if (values[i] == target)
      return i;
  }
  return count;
}

size_t search_descending_order(const int32_t *values, size_t count,
                               int32_t target) {
  size_t lo = 0;
  size_t hi = count;
  while (lo < hi) {
    size_t mid = lo + ((hi - lo) >> 1);
    if (values[mid] > target)
      lo = mid + 1u;
    else
      hi = mid;
  }
  if (lo < count && values[lo] == target)
    return lo;
  return count;
}

size_t search_unsigned_keys(const uint32_t *values, size_t count,
                            uint32_t target) {
  size_t lo = 0;
  size_t hi = count;
  while (lo < hi) {
    size_t mid = lo + ((hi - lo) >> 1);
    if (values[mid] < target)
      lo = mid + 1u;
    else
      hi = mid;
  }
  if (lo < count && values[lo] == target)
    return lo;
  return count;
}

size_t search_equal_range_count(const int32_t *values, size_t count,
                                int32_t target) {
  size_t lo = 0;
  size_t hi = count;
  while (lo < hi) {
    size_t mid = lo + ((hi - lo) >> 1);
    if (values[mid] < target)
      lo = mid + 1u;
    else
      hi = mid;
  }
  size_t first = lo;
  hi = count;
  while (lo < hi) {
    size_t mid = lo + ((hi - lo) >> 1);
    if (values[mid] <= target)
      lo = mid + 1u;
    else
      hi = mid;
  }
  return lo - first;
}

int main(int argc, char **argv) {
  enum { N = 64 };
  int32_t asc[N];
  int32_t desc[N];
  uint32_t uasc[N];
  int32_t base = (int32_t)((unsigned)argc & 0x0fu);

  for (size_t i = 0; i < N; ++i) {
    int32_t v = base + (int32_t)((i >> 1) * 3u);
    asc[i] = v;
    desc[N - 1u - i] = v;
    uasc[i] = (uint32_t)v;
  }

  int32_t target = asc[(size_t)argc % N];
  int32_t miss = asc[N - 1u] + 5;
  uint32_t utarget = uasc[((size_t)argc + 7u) % N];

  size_t acc = 0;
  acc += search_closed_interval(asc, N, target);
  acc += search_half_open_lower_bound(asc, N, target);
  acc += search_half_open_upper_bound(asc, N, target);
  acc += search_pointer_interval(asc, N, target);
  acc += search_deferred_equality(asc, N, miss);
  acc += search_branchless_index(asc, N, target);
  acc += search_branchless_pointer(asc, N, target);
  acc += search_recursive_range(asc, 0, N, target, N);
  acc += search_hybrid_linear_tail(asc, N, target);
  acc += search_descending_order(desc, N, target);
  acc += search_unsigned_keys(uasc, N, utarget);
  acc += search_equal_range_count(asc, N, target);

  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
