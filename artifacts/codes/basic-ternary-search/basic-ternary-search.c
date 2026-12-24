#include <stddef.h>
#include <stdint.h>

// Variants contrast lookup/unimodal, loop/recursion, branching, and layout.
size_t ternary_search_iterative(const int32_t *values, size_t count,
                                int32_t target) {
  size_t lo = 0, hi = count;
  while (lo < hi) {
    size_t third = (hi - lo) / 3;
    size_t m1 = lo + third;
    size_t m2 = hi - third - 1;
    if (values[m1] == target)
      return m1;
    if (values[m2] == target)
      return m2;
    if (target < values[m1])
      hi = m1;
    else if (target > values[m2])
      lo = m2 + 1;
    else {
      lo = m1 + 1;
      hi = m2;
    }
  }
  return count;
}

size_t ternary_search_recursive(const int32_t *values, size_t lo, size_t hi,
                                size_t count, int32_t target) {
  if (lo >= hi)
    return count;
  size_t third = (hi - lo) / 3;
  size_t m1 = lo + third;
  size_t m2 = hi - third - 1;
  if (values[m1] == target)
    return m1;
  if (values[m2] == target)
    return m2;
  if (target < values[m1])
    return ternary_search_recursive(values, lo, m1, count, target);
  if (target > values[m2])
    return ternary_search_recursive(values, m2 + 1, hi, count, target);
  return ternary_search_recursive(values, m1 + 1, m2, count, target);
}

size_t ternary_search_pointer_walk(const int32_t *values, size_t count,
                                   int32_t target) {
  const int32_t *lo = values;
  const int32_t *hi = values + count;
  while (lo < hi) {
    size_t third = (size_t)(hi - lo) / 3;
    const int32_t *m1 = lo + third;
    const int32_t *m2 = hi - third - 1;
    if (*m1 == target)
      return (size_t)(m1 - values);
    if (*m2 == target)
      return (size_t)(m2 - values);
    if (target < *m1)
      hi = m1;
    else if (target > *m2)
      lo = m2 + 1;
    else {
      lo = m1 + 1;
      hi = m2;
    }
  }
  return count;
}

size_t ternary_search_descending(const int32_t *values, size_t count,
                                 int32_t target) {
  size_t lo = 0, hi = count;
  while (lo < hi) {
    size_t third = (hi - lo) / 3;
    size_t m1 = lo + third;
    size_t m2 = hi - third - 1;
    if (values[m1] == target)
      return m1;
    if (values[m2] == target)
      return m2;
    if (target > values[m1])
      hi = m1;
    else if (target < values[m2])
      lo = m2 + 1;
    else {
      lo = m1 + 1;
      hi = m2;
    }
  }
  return count;
}

size_t ternary_search_lower_bound(const int32_t *values, size_t count,
                                  int32_t target) {
  size_t lo = 0, hi = count;
  while (lo < hi) {
    size_t third = (hi - lo) / 3;
    size_t m1 = lo + third;
    size_t m2 = hi - third - 1;
    if (values[m1] >= target)
      hi = m1;
    else if (values[m2] >= target) {
      lo = m1 + 1;
      hi = m2;
    } else
      lo = m2 + 1;
  }
  return lo;
}

size_t ternary_search_unimodal_min_idx(const int32_t *values, size_t count) {
  if (count == 0)
    return 0;
  size_t lo = 0, hi = count - 1;
  while (hi - lo >= 3) {
    size_t third = (hi - lo) / 3;
    size_t m1 = lo + third;
    size_t m2 = hi - third;
    if (values[m1] > values[m2])
      lo = m1;
    else
      hi = m2;
  }
  size_t best = lo;
  for (size_t i = lo + 1; i <= hi; ++i) {
    if (values[i] < values[best])
      best = i;
  }
  return best;
}

size_t ternary_search_unimodal_max_idx(const int32_t *values, size_t count) {
  if (count == 0)
    return 0;
  size_t lo = 0, hi = count - 1;
  while (hi - lo >= 3) {
    size_t third = (hi - lo) / 3;
    size_t m1 = lo + third;
    size_t m2 = hi - third;
    if (values[m1] < values[m2])
      lo = m1;
    else
      hi = m2;
  }
  size_t best = lo;
  for (size_t i = lo + 1; i <= hi; ++i) {
    if (values[i] > values[best])
      best = i;
  }
  return best;
}

int64_t ternary_search_quadratic_min(int64_t lo, int64_t hi, int64_t coeff_a,
                                     int64_t coeff_b) {
  while (hi - lo >= 3) {
    int64_t third = (hi - lo) / 3;
    int64_t m1 = lo + third;
    int64_t m2 = hi - third;
    int64_t f1 = coeff_a * m1 * m1 + coeff_b * m1;
    int64_t f2 = coeff_a * m2 * m2 + coeff_b * m2;
    if (f1 > f2)
      lo = m1;
    else
      hi = m2;
  }
  int64_t best_x = lo;
  int64_t best_f = coeff_a * lo * lo + coeff_b * lo;
  for (int64_t x = lo + 1; x <= hi; ++x) {
    int64_t fx = coeff_a * x * x + coeff_b * x;
    if (fx < best_f) {
      best_f = fx;
      best_x = x;
    }
  }
  return best_x;
}

size_t ternary_search_branchless_narrow(const int32_t *values, size_t count,
                                        int32_t target) {
  size_t lo = 0, hi = count;
  while (lo < hi) {
    size_t third = (hi - lo) / 3;
    size_t m1 = lo + third;
    size_t m2 = hi - third - 1;
    int32_t v1 = values[m1];
    int32_t v2 = values[m2];
    if (v1 == target)
      return m1;
    if (v2 == target)
      return m2;
    size_t left = (size_t)(target < v1);
    size_t right = (size_t)(target > v2);
    size_t next_lo = right ? (m2 + 1) : (left ? lo : (m1 + 1));
    size_t next_hi = left ? m1 : (right ? hi : m2);
    lo = next_lo;
    hi = next_hi;
  }
  return count;
}

size_t ternary_search_hybrid_linear(const int32_t *values, size_t count,
                                    int32_t target) {
  size_t lo = 0, hi = count;
  while (hi - lo > 6) {
    size_t third = (hi - lo) / 3;
    size_t m1 = lo + third;
    size_t m2 = hi - third - 1;
    if (values[m1] == target)
      return m1;
    if (values[m2] == target)
      return m2;
    if (target < values[m1])
      hi = m1;
    else if (target > values[m2])
      lo = m2 + 1;
    else {
      lo = m1 + 1;
      hi = m2;
    }
  }
  for (size_t i = lo; i < hi; ++i) {
    if (values[i] == target)
      return i;
  }
  return count;
}

size_t ternary_search_strided_col(const int32_t *matrix, size_t rows,
                                  size_t cols, size_t col, int32_t target) {
  if (col >= cols)
    return rows;
  size_t lo = 0, hi = rows;
  while (lo < hi) {
    size_t third = (hi - lo) / 3;
    size_t m1 = lo + third;
    size_t m2 = hi - third - 1;
    int32_t v1 = matrix[m1 * cols + col];
    int32_t v2 = matrix[m2 * cols + col];
    if (v1 == target)
      return m1;
    if (v2 == target)
      return m2;
    if (target < v1)
      hi = m1;
    else if (target > v2)
      lo = m2 + 1;
    else {
      lo = m1 + 1;
      hi = m2;
    }
  }
  return rows;
}

size_t ternary_search_count_probes(const int32_t *values, size_t count,
                                   int32_t target) {
  size_t lo = 0, hi = count;
  size_t probes = 0;
  while (lo < hi) {
    size_t third = (hi - lo) / 3;
    size_t m1 = lo + third;
    size_t m2 = hi - third - 1;
    ++probes;
    if (values[m1] == target)
      return probes;
    ++probes;
    if (values[m2] == target)
      return probes;
    if (target < values[m1])
      hi = m1;
    else if (target > values[m2])
      lo = m2 + 1;
    else {
      lo = m1 + 1;
      hi = m2;
    }
  }
  return probes;
}

int main(int argc, char **argv) {
  enum { N = 48, ROWS = 12, COLS = 4 };
  int32_t asc[N];
  int32_t desc[N];
  int32_t valley[N];
  int32_t peak[N];
  int32_t mat[ROWS * COLS];
  int32_t seed = (int32_t)((unsigned)argc & 0x3fu);
  int32_t center = (seed % 30) + 8;
  for (size_t i = 0; i < N; ++i) {
    int32_t v = seed + (int32_t)(i * 2) + (int32_t)(i / 3);
    asc[i] = v;
    desc[N - 1 - i] = v;
    int32_t d = (int32_t)i - center;
    valley[i] = d * d + seed;
    peak[i] = 2000 - d * d + seed;
  }
  for (size_t r = 0; r < ROWS; ++r) {
    for (size_t c = 0; c < COLS; ++c)
      mat[r * COLS + c] = seed + (int32_t)(r * 6 + c);
  }
  size_t pick =
      ((size_t)(unsigned)argc * 5u + (size_t)(unsigned char)argv[0][0]) % N;
  int32_t target = asc[pick];
  int32_t mtarget = mat[(pick % ROWS) * COLS + 1];
  size_t acc = 0;
  acc += ternary_search_iterative(asc, N, target);
  acc += ternary_search_recursive(asc, 0, N, N, target);
  acc += ternary_search_pointer_walk(asc, N, target);
  acc += ternary_search_descending(desc, N, target);
  acc += ternary_search_lower_bound(asc, N, target + 1);
  acc += ternary_search_unimodal_min_idx(valley, N);
  acc += ternary_search_unimodal_max_idx(peak, N);
  acc += (size_t)(uint64_t)ternary_search_quadratic_min(-100, 100, 3,
                                                        -6 * center);
  acc += ternary_search_branchless_narrow(asc, N, target);
  acc += ternary_search_hybrid_linear(asc, N, target);
  acc += ternary_search_strided_col(mat, ROWS, COLS, 1, mtarget);
  acc += ternary_search_count_probes(asc, N, target + 2);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
