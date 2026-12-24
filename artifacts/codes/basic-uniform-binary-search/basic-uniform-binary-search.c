#include <stddef.h>
#include <stdint.h>

// Contrasts delta-table loads, ALU halving, clamping, and branchless updates.
size_t uniform_search_delta_table(const int32_t *values, size_t count,
                                  int32_t target) {
  if (count == 0)
    return count;
  size_t delta[64];
  size_t dlen = 0;
  size_t half = (count + 1u) >> 1;
  while (half > 0 && dlen < 64u) {
    delta[dlen++] = half;
    if (half == 1u)
      break;
    half = (half + 1u) >> 1;
  }
  if (dlen == 0)
    return count;
  size_t i = delta[0] - 1u;
  for (size_t k = 1u; k < dlen; ++k) {
    int32_t v = values[i];
    if (v == target)
      return i;
    size_t d = delta[k];
    if (v < target)
      i = d <= count - 1u - i ? i + d : count - 1u;
    else
      i = d <= i ? i - d : 0u;
  }
  return values[i] == target ? i : count;
}

size_t uniform_search_halving_step(const int32_t *values, size_t count,
                                   int32_t target) {
  if (count == 0)
    return count;
  size_t step = (count + 1u) >> 1;
  size_t i = step - 1u;
  while (step > 0) {
    int32_t v = values[i];
    if (v == target)
      return i;
    if (step == 1u)
      break;
    step = (step + 1u) >> 1;
    if (v < target)
      i = step <= count - 1u - i ? i + step : count - 1u;
    else
      i = step <= i ? i - step : 0u;
  }
  return count;
}

size_t uniform_search_precomputed_table(const int32_t *values, size_t count,
                                        const size_t *delta, size_t delta_len,
                                        int32_t target) {
  if (count == 0 || delta_len == 0)
    return count;
  size_t i = delta[0] - 1u;
  if (i >= count)
    i = count - 1u;
  for (size_t k = 1u; k < delta_len; ++k) {
    int32_t v = values[i];
    if (v == target)
      return i;
    size_t d = delta[k];
    if (v < target)
      i = d <= count - 1u - i ? i + d : count - 1u;
    else
      i = d <= i ? i - d : 0u;
  }
  return values[i] == target ? i : count;
}

size_t uniform_search_branchless_delta(const int32_t *values, size_t count,
                                       const size_t *delta, size_t delta_len,
                                       int32_t target) {
  if (count == 0 || delta_len == 0)
    return count;
  size_t i = delta[0] - 1u;
  if (i >= count)
    i = count - 1u;
  for (size_t k = 1u; k < delta_len; ++k) {
    size_t d = delta[k];
    int32_t v = values[i];
    size_t up = d <= count - 1u - i ? i + d : count - 1u;
    size_t down = d <= i ? i - d : 0u;
    i = v < target ? up : down;
  }
  return values[i] == target ? i : count;
}

size_t uniform_search_branchless_halving(const int32_t *values, size_t count,
                                         int32_t target) {
  if (count == 0)
    return count;
  size_t step = 1u;
  while (step < count)
    step <<= 1;
  size_t i = 0;
  while (step > 0) {
    size_t probe = i + step;
    if (probe < count && values[probe] < target)
      i = probe;
    step >>= 1;
  }
  if (values[i] < target && i + 1u < count)
    ++i;
  return values[i] == target ? i : count;
}

size_t uniform_search_power_of_two(const int32_t *values, size_t count,
                                   int32_t target) {
  // Assumes count == 2^k - 1 so steps stay inside [0, count - 1].
  if (count == 0)
    return count;
  size_t i = count >> 1;
  size_t step = (count + 1u) >> 2;
  while (step > 0) {
    int32_t v = values[i];
    if (v == target)
      return i;
    i = v < target ? i + step : i - step;
    step >>= 1;
  }
  return values[i] == target ? i : count;
}

size_t uniform_search_clamped_index(const int32_t *values, size_t count,
                                    int32_t target) {
  if (count == 0)
    return count;
  size_t step = 1u;
  while (step <= count)
    step <<= 1;
  size_t i = (step >> 1) - 1u;
  size_t d = step >> 2;
  while (d > 0) {
    size_t idx = i < count ? i : count - 1u;
    int32_t v = values[idx];
    if (v == target)
      return idx;
    i = v < target ? i + d : (d <= i ? i - d : 0u);
    d >>= 1;
  }
  size_t final_idx = i < count ? i : count - 1u;
  return values[final_idx] == target ? final_idx : count;
}

size_t uniform_search_pointer_delta(const int32_t *values, size_t count,
                                    const size_t *delta, size_t delta_len,
                                    int32_t target) {
  if (count == 0 || delta_len == 0)
    return count;
  const int32_t *last = values + (count - 1u);
  const int32_t *p = values + (delta[0] - 1u);
  if (p > last)
    p = last;
  for (size_t k = 1u; k < delta_len; ++k) {
    int32_t v = *p;
    if (v == target)
      return (size_t)(p - values);
    size_t d = delta[k];
    if (v < target)
      p = d <= (size_t)(last - p) ? p + d : last;
    else
      p = d <= (size_t)(p - values) ? p - d : values;
  }
  return *p == target ? (size_t)(p - values) : count;
}

size_t uniform_search_lower_bound(const int32_t *values, size_t count,
                                  int32_t target) {
  if (count == 0)
    return 0;
  size_t step = 1u;
  while (step < count)
    step <<= 1;
  size_t pos = 0;
  while (step > 0) {
    size_t next = pos + step;
    if (next <= count && values[next - 1u] < target)
      pos = next;
    step >>= 1;
  }
  return pos;
}

size_t uniform_search_upper_bound(const int32_t *values, size_t count,
                                  int32_t target) {
  if (count == 0)
    return 0;
  size_t step = 1u;
  while (step < count)
    step <<= 1;
  size_t pos = 0;
  while (step > 0) {
    size_t next = pos + step;
    if (next <= count && values[next - 1u] <= target)
      pos = next;
    step >>= 1;
  }
  return pos;
}

size_t uniform_search_descending(const int32_t *values, size_t count,
                                 const size_t *delta, size_t delta_len,
                                 int32_t target) {
  if (count == 0 || delta_len == 0)
    return count;
  size_t i = delta[0] - 1u;
  if (i >= count)
    i = count - 1u;
  for (size_t k = 1u; k < delta_len; ++k) {
    int32_t v = values[i];
    if (v == target)
      return i;
    size_t d = delta[k];
    if (v > target)
      i = d <= count - 1u - i ? i + d : count - 1u;
    else
      i = d <= i ? i - d : 0u;
  }
  return values[i] == target ? i : count;
}

size_t uniform_search_unsigned_keys(const uint32_t *values, size_t count,
                                    const size_t *delta, size_t delta_len,
                                    uint32_t target) {
  if (count == 0 || delta_len == 0)
    return count;
  size_t i = delta[0] - 1u;
  if (i >= count)
    i = count - 1u;
  for (size_t k = 1u; k < delta_len; ++k) {
    uint32_t v = values[i];
    if (v == target)
      return i;
    size_t d = delta[k];
    if (v < target)
      i = d <= count - 1u - i ? i + d : count - 1u;
    else
      i = d <= i ? i - d : 0u;
  }
  return values[i] == target ? i : count;
}

int main(int argc, char **argv) {
  enum { N = 63 };
  int32_t asc[N];
  int32_t desc[N];
  uint32_t uasc[N];
  size_t delta[8];
  size_t dlen = 0;

  size_t half = (N + 1u) >> 1;
  while (half > 0 && dlen < 8u) {
    delta[dlen++] = half;
    if (half == 1u)
      break;
    half = (half + 1u) >> 1;
  }

  int32_t base = (int32_t)((unsigned)argc & 0x1fu);
  for (size_t i = 0; i < N; ++i) {
    int32_t v = base + (int32_t)(i * 2u);
    asc[i] = v;
    desc[N - 1u - i] = v;
    uasc[i] = (uint32_t)v;
  }

  int32_t target = asc[(size_t)argc % N];
  uint32_t utarget = uasc[((size_t)argc + 5u) % N];

  size_t acc = 0;
  acc += uniform_search_delta_table(asc, N, target);
  acc += uniform_search_halving_step(asc, N, target);
  acc += uniform_search_precomputed_table(asc, N, delta, dlen, target);
  acc += uniform_search_branchless_delta(asc, N, delta, dlen, target);
  acc += uniform_search_branchless_halving(asc, N, target);
  acc += uniform_search_power_of_two(asc, N, target);
  acc += uniform_search_clamped_index(asc, N, target);
  acc += uniform_search_pointer_delta(asc, N, delta, dlen, target);
  acc += uniform_search_lower_bound(asc, N, target);
  acc += uniform_search_upper_bound(asc, N, target);
  acc += uniform_search_descending(desc, N, delta, dlen, target);
  acc += uniform_search_unsigned_keys(uasc, N, delta, dlen, utarget);

  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
