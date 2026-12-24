#include <stddef.h>
#include <stdint.h>

// Variants contrast loop/recursion, index/pointer, branching, bounds, and layout.
size_t fib_search_iterative(const int32_t *values, size_t count,
                            int32_t target) {
  if (count == 0)
    return 0;
  size_t fm2 = 0, fm1 = 1, fm = 1;
  while (fm < count) {
    fm2 = fm1;
    fm1 = fm;
    fm = fm1 + fm2;
  }
  size_t base = 0;
  while (fm > 1 && base < count) {
    size_t rem = count - base;
    size_t span = rem < fm2 ? rem : fm2;
    size_t idx = base + span - 1;
    if (values[idx] < target) {
      fm = fm1;
      fm1 = fm2;
      fm2 = fm - fm1;
      base = idx + 1;
    } else if (values[idx] > target) {
      fm = fm2;
      fm1 = fm1 - fm2;
      fm2 = fm - fm1;
    } else {
      return idx;
    }
  }
  if (fm1 != 0 && base < count && values[base] == target)
    return base;
  return count;
}

size_t fib_search_recursive(const int32_t *values, size_t base, size_t count,
                            size_t fm2, size_t fm1, int32_t target) {
  size_t fm = fm1 + fm2;
  if (base >= count)
    return count;
  if (fm <= 1)
    return (fm1 != 0 && values[base] == target) ? base : count;
  size_t rem = count - base;
  size_t span = rem < fm2 ? rem : fm2;
  size_t idx = base + span - 1;
  if (values[idx] < target)
    return fib_search_recursive(values, idx + 1, count, fm1 - fm2, fm2, target);
  if (values[idx] > target)
    return fib_search_recursive(values, base, count, fm2 - (fm1 - fm2),
                                fm1 - fm2, target);
  return idx;
}

size_t fib_search_pointer_walk(const int32_t *values, size_t count,
                               int32_t target) {
  if (count == 0)
    return 0;
  size_t fm2 = 0, fm1 = 1, fm = 1;
  while (fm < count) {
    fm2 = fm1;
    fm1 = fm;
    fm = fm1 + fm2;
  }
  const int32_t *cur = values;
  const int32_t *end = values + count;
  while (fm > 1 && cur < end) {
    size_t rem = (size_t)(end - cur);
    size_t span = rem < fm2 ? rem : fm2;
    const int32_t *probe = cur + span - 1;
    if (*probe < target) {
      fm = fm1;
      fm1 = fm2;
      fm2 = fm - fm1;
      cur = probe + 1;
    } else if (*probe > target) {
      fm = fm2;
      fm1 = fm1 - fm2;
      fm2 = fm - fm1;
    } else {
      return (size_t)(probe - values);
    }
  }
  if (fm1 != 0 && cur < end && *cur == target)
    return (size_t)(cur - values);
  return count;
}

size_t fib_search_branchless_step(const int32_t *values, size_t count,
                                  int32_t target) {
  if (count == 0)
    return 0;
  size_t fm2 = 0, fm1 = 1, fm = 1;
  while (fm < count) {
    fm2 = fm1;
    fm1 = fm;
    fm = fm1 + fm2;
  }
  size_t base = 0;
  while (fm > 1 && base < count) {
    size_t rem = count - base;
    size_t span = rem < fm2 ? rem : fm2;
    size_t idx = base + span - 1;
    int32_t v = values[idx];
    if (v == target)
      return idx;
    size_t go_right = (size_t)(v < target);
    size_t next_fm = go_right ? fm1 : fm2;
    size_t next_fm1 = go_right ? fm2 : (fm1 - fm2);
    base = go_right ? (idx + 1) : base;
    fm = next_fm;
    fm1 = next_fm1;
    fm2 = fm - fm1;
  }
  if (fm1 != 0 && base < count && values[base] == target)
    return base;
  return count;
}

size_t fib_search_descending(const int32_t *values, size_t count,
                             int32_t target) {
  if (count == 0)
    return 0;
  size_t fm2 = 0, fm1 = 1, fm = 1;
  while (fm < count) {
    fm2 = fm1;
    fm1 = fm;
    fm = fm1 + fm2;
  }
  size_t base = 0;
  while (fm > 1 && base < count) {
    size_t rem = count - base;
    size_t span = rem < fm2 ? rem : fm2;
    size_t idx = base + span - 1;
    if (values[idx] > target) {
      fm = fm1;
      fm1 = fm2;
      fm2 = fm - fm1;
      base = idx + 1;
    } else if (values[idx] < target) {
      fm = fm2;
      fm1 = fm1 - fm2;
      fm2 = fm - fm1;
    } else {
      return idx;
    }
  }
  if (fm1 != 0 && base < count && values[base] == target)
    return base;
  return count;
}

size_t fib_search_lower_bound(const int32_t *values, size_t count,
                              int32_t target) {
  if (count == 0)
    return 0;
  size_t fm2 = 0, fm1 = 1, fm = 1;
  while (fm < count) {
    fm2 = fm1;
    fm1 = fm;
    fm = fm1 + fm2;
  }
  size_t base = 0;
  size_t best = count;
  while (fm > 1 && base < count) {
    size_t rem = count - base;
    size_t span = rem < fm2 ? rem : fm2;
    size_t idx = base + span - 1;
    if (values[idx] < target) {
      fm = fm1;
      fm1 = fm2;
      fm2 = fm - fm1;
      base = idx + 1;
    } else {
      best = idx;
      fm = fm2;
      fm1 = fm1 - fm2;
      fm2 = fm - fm1;
    }
  }
  if (fm1 != 0 && base < count && values[base] >= target)
    best = base;
  return best;
}

size_t fib_search_upper_bound(const int32_t *values, size_t count,
                              int32_t target) {
  if (count == 0)
    return 0;
  size_t fm2 = 0, fm1 = 1, fm = 1;
  while (fm < count) {
    fm2 = fm1;
    fm1 = fm;
    fm = fm1 + fm2;
  }
  size_t base = 0;
  size_t best = count;
  while (fm > 1 && base < count) {
    size_t rem = count - base;
    size_t span = rem < fm2 ? rem : fm2;
    size_t idx = base + span - 1;
    if (values[idx] <= target) {
      fm = fm1;
      fm1 = fm2;
      fm2 = fm - fm1;
      base = idx + 1;
    } else {
      best = idx;
      fm = fm2;
      fm1 = fm1 - fm2;
      fm2 = fm - fm1;
    }
  }
  if (fm1 != 0 && base < count && values[base] > target)
    best = base;
  return best;
}

size_t fib_search_prefix_table(const int32_t *values, size_t count,
                               int32_t target) {
  if (count == 0)
    return 0;
  size_t fibs[64];
  fibs[0] = 0;
  fibs[1] = 1;
  size_t k = 1;
  while (k + 1 < 64 && fibs[k] < count) {
    fibs[k + 1] = fibs[k] + fibs[k - 1];
    ++k;
  }
  size_t base = 0;
  while (k >= 2 && base < count) {
    size_t rem = count - base;
    size_t span = rem < fibs[k - 2] ? rem : fibs[k - 2];
    size_t idx = base + span - 1;
    if (values[idx] < target) {
      base = idx + 1;
      k -= 1;
    } else if (values[idx] > target) {
      k -= 2;
    } else {
      return idx;
    }
  }
  if (k == 1 && base < count && values[base] == target)
    return base;
  return count;
}

size_t fib_search_unrolled_step(const int32_t *values, size_t count,
                                int32_t target) {
  if (count == 0)
    return 0;
  size_t fm2 = 0, fm1 = 1, fm = 1;
  while (fm < count) {
    fm2 = fm1;
    fm1 = fm;
    fm = fm1 + fm2;
  }
  size_t base = 0;
  while (fm > 2 && base < count) {
    for (int step = 0; step < 2 && fm > 1 && base < count; ++step) {
      size_t rem = count - base;
      size_t span = rem < fm2 ? rem : fm2;
      size_t idx = base + span - 1;
      if (values[idx] < target) {
        fm = fm1;
        fm1 = fm2;
        fm2 = fm - fm1;
        base = idx + 1;
      } else if (values[idx] > target) {
        fm = fm2;
        fm1 = fm1 - fm2;
        fm2 = fm - fm1;
      } else {
        return idx;
      }
    }
  }
  if (fm > 1 && base < count && values[base] == target)
    return base;
  if (fm1 != 0 && base < count && values[base] == target)
    return base;
  return count;
}

size_t fib_search_unsigned_u64(const uint64_t *values, size_t count,
                               uint64_t target) {
  if (count == 0)
    return 0;
  size_t fm2 = 0, fm1 = 1, fm = 1;
  while (fm < count) {
    fm2 = fm1;
    fm1 = fm;
    fm = fm1 + fm2;
  }
  size_t base = 0;
  while (fm > 1 && base < count) {
    size_t rem = count - base;
    size_t span = rem < fm2 ? rem : fm2;
    size_t idx = base + span - 1;
    uint64_t v = values[idx];
    if (v < target) {
      fm = fm1;
      fm1 = fm2;
      fm2 = fm - fm1;
      base = idx + 1;
    } else if (v > target) {
      fm = fm2;
      fm1 = fm1 - fm2;
      fm2 = fm - fm1;
    } else {
      return idx;
    }
  }
  if (fm1 != 0 && base < count && values[base] == target)
    return base;
  return count;
}

size_t fib_search_strided_col(const int32_t *matrix, size_t rows, size_t cols,
                              size_t col, int32_t target) {
  if (rows == 0 || col >= cols)
    return rows;
  size_t fm2 = 0, fm1 = 1, fm = 1;
  while (fm < rows) {
    fm2 = fm1;
    fm1 = fm;
    fm = fm1 + fm2;
  }
  size_t base = 0;
  while (fm > 1 && base < rows) {
    size_t rem = rows - base;
    size_t span = rem < fm2 ? rem : fm2;
    size_t idx = base + span - 1;
    int32_t v = matrix[idx * cols + col];
    if (v < target) {
      fm = fm1;
      fm1 = fm2;
      fm2 = fm - fm1;
      base = idx + 1;
    } else if (v > target) {
      fm = fm2;
      fm1 = fm1 - fm2;
      fm2 = fm - fm1;
    } else {
      return idx;
    }
  }
  if (fm1 != 0 && base < rows && matrix[base * cols + col] == target)
    return base;
  return rows;
}

size_t fib_search_count_probes(const int32_t *values, size_t count,
                               int32_t target) {
  if (count == 0)
    return 0;
  size_t fm2 = 0, fm1 = 1, fm = 1;
  while (fm < count) {
    fm2 = fm1;
    fm1 = fm;
    fm = fm1 + fm2;
  }
  size_t base = 0;
  size_t probes = 0;
  while (fm > 1 && base < count) {
    size_t rem = count - base;
    size_t span = rem < fm2 ? rem : fm2;
    size_t idx = base + span - 1;
    ++probes;
    if (values[idx] < target) {
      fm = fm1;
      fm1 = fm2;
      fm2 = fm - fm1;
      base = idx + 1;
    } else if (values[idx] > target) {
      fm = fm2;
      fm1 = fm1 - fm2;
      fm2 = fm - fm1;
    } else {
      return probes;
    }
  }
  if (fm1 != 0 && base < count)
    ++probes;
  return probes;
}

int main(int argc, char **argv) {
  enum { N = 48, ROWS = 12, COLS = 4 };
  int32_t asc[N];
  int32_t desc[N];
  uint64_t wide[N];
  int32_t mat[ROWS * COLS];
  int32_t seed = (int32_t)((unsigned)argc & 0xffu);
  for (size_t i = 0; i < N; ++i) {
    int32_t v = seed + (int32_t)(i * 3) + (int32_t)(i / 4);
    asc[i] = v;
    desc[N - 1 - i] = v;
    wide[i] = (uint64_t)(uint32_t)v * 17u + (uint64_t)i;
  }
  for (size_t r = 0; r < ROWS; ++r) {
    for (size_t c = 0; c < COLS; ++c)
      mat[r * COLS + c] = seed + (int32_t)(r * 5 + c);
  }
  size_t fm2 = 0, fm1 = 1, fm = 1;
  while (fm < N) {
    fm2 = fm1;
    fm1 = fm;
    fm = fm1 + fm2;
  }
  size_t pick = ((size_t)(unsigned)argc * 7u + (size_t)(unsigned char)argv[0][0]) % N;
  int32_t target = asc[pick];
  uint64_t wtarget = wide[pick];
  int32_t mtarget = mat[((pick % ROWS) * COLS) + 2];
  size_t acc = 0;
  acc += fib_search_iterative(asc, N, target);
  acc += fib_search_recursive(asc, 0, N, fm2, fm1, target);
  acc += fib_search_pointer_walk(asc, N, target);
  acc += fib_search_branchless_step(asc, N, target);
  acc += fib_search_descending(desc, N, target);
  acc += fib_search_lower_bound(asc, N, target + 1);
  acc += fib_search_upper_bound(asc, N, target);
  acc += fib_search_prefix_table(asc, N, target);
  acc += fib_search_unrolled_step(asc, N, target);
  acc += fib_search_unsigned_u64(wide, N, wtarget);
  acc += fib_search_strided_col(mat, ROWS, COLS, 2, mtarget);
  acc += fib_search_count_probes(asc, N, target + 2);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
