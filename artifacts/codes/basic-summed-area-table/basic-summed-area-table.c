#include <stddef.h>
#include <stdint.h>

// Variants contrast inclusion-exclusion vs two-pass build, padded border,
// pointer walk, unrolling, branchless bounds, window max, and 2D suffix sum.
static size_t clamp_branchless(size_t v, size_t hi) {
  size_t over = v > hi ? 1u : 0u;
  return v + (0u - over) * (v - hi);
}

static uint32_t checksum_table(const uint32_t *tab, size_t count) {
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < count; ++i) {
    h ^= tab[i];
    h *= 16777619u;
  }
  return h;
}

uint32_t sat_build_naive_row_major(const uint32_t *grid, size_t rows,
                                   size_t cols) {
  uint32_t sat[256];
  for (size_t r = 0; r < rows; ++r) {
    for (size_t c = 0; c < cols; ++c) {
      uint32_t val = grid[r * cols + c];
      uint32_t up = r > 0u ? sat[(r - 1u) * cols + c] : 0u;
      uint32_t left = c > 0u ? sat[r * cols + (c - 1u)] : 0u;
      uint32_t diag = (r > 0u && c > 0u) ? sat[(r - 1u) * cols + (c - 1u)] : 0u;
      sat[r * cols + c] = val + up + left - diag;
    }
  }
  return checksum_table(sat, rows * cols);
}

uint32_t sat_build_two_pass_row_col(const uint32_t *grid, size_t rows,
                                    size_t cols) {
  uint32_t sat[256];
  for (size_t r = 0; r < rows; ++r) {
    uint32_t acc = 0u;
    size_t base = r * cols;
    for (size_t c = 0; c < cols; ++c) {
      acc += grid[base + c];
      sat[base + c] = acc;
    }
  }
  for (size_t r = 1u; r < rows; ++r) {
    size_t prev = (r - 1u) * cols;
    size_t curr = r * cols;
    for (size_t c = 0; c < cols; ++c)
      sat[curr + c] += sat[prev + c];
  }
  return checksum_table(sat, rows * cols);
}

uint32_t sat_build_two_pass_col_row(const uint32_t *grid, size_t rows,
                                    size_t cols) {
  uint32_t sat[256];
  for (size_t c = 0; c < cols; ++c) {
    uint32_t acc = 0u;
    for (size_t r = 0; r < rows; ++r) {
      acc += grid[r * cols + c];
      sat[r * cols + c] = acc;
    }
  }
  for (size_t r = 0; r < rows; ++r) {
    size_t base = r * cols;
    for (size_t c = 1u; c < cols; ++c)
      sat[base + c] += sat[base + c - 1u];
  }
  return checksum_table(sat, rows * cols);
}

uint32_t sat_build_padded_border(const uint32_t *grid, size_t rows,
                                 size_t cols) {
  uint32_t sat[17 * 17];
  size_t stride = cols + 1u;
  for (size_t c = 0; c <= cols; ++c)
    sat[c] = 0u;
  for (size_t r = 0; r < rows; ++r) {
    size_t prev = r * stride;
    size_t curr = (r + 1u) * stride;
    sat[curr] = 0u;
    for (size_t c = 0; c < cols; ++c) {
      sat[curr + c + 1u] = grid[r * cols + c] + sat[prev + c + 1u] +
                           sat[curr + c] - sat[prev + c];
    }
  }
  return sat[rows * stride + cols] ^ checksum_table(sat, (rows + 1u) * stride);
}

uint32_t sat_build_inplace_pointer(const uint32_t *grid, size_t rows,
                                   size_t cols) {
  uint32_t sat[256];
  size_t total = rows * cols;
  for (size_t i = 0; i < total; ++i)
    sat[i] = grid[i];
  for (size_t r = 0; r < rows; ++r) {
    uint32_t *p = sat + r * cols + 1u;
    uint32_t *end = sat + (r + 1u) * cols;
    while (p < end) {
      *p += *(p - 1u);
      ++p;
    }
  }
  for (size_t r = 1u; r < rows; ++r) {
    const uint32_t *up = sat + (r - 1u) * cols;
    uint32_t *curr = sat + r * cols;
    uint32_t *end = curr + cols;
    while (curr < end) {
      *curr += *up;
      ++curr;
      ++up;
    }
  }
  return checksum_table(sat, total);
}

uint32_t sat_build_unroll4_horiz(const uint32_t *grid, size_t rows,
                                 size_t cols) {
  uint32_t sat[256];
  for (size_t r = 0; r < rows; ++r) {
    size_t base = r * cols;
    uint32_t acc = 0u;
    size_t c = 0;
    for (; c + 3u < cols; c += 4u) {
      uint32_t a = acc + grid[base + c];
      uint32_t b = a + grid[base + c + 1u];
      uint32_t d = b + grid[base + c + 2u];
      uint32_t e = d + grid[base + c + 3u];
      sat[base + c] = a;
      sat[base + c + 1u] = b;
      sat[base + c + 2u] = d;
      sat[base + c + 3u] = e;
      acc = e;
    }
    for (; c < cols; ++c) {
      acc += grid[base + c];
      sat[base + c] = acc;
    }
  }
  for (size_t r = 1u; r < rows; ++r) {
    size_t prev = (r - 1u) * cols;
    size_t curr = r * cols;
    for (size_t c = 0; c < cols; ++c)
      sat[curr + c] += sat[prev + c];
  }
  return checksum_table(sat, rows * cols);
}

uint32_t sat_query_inclusion_exclusion(const uint32_t *grid, size_t rows,
                                       size_t cols) {
  uint32_t sat[17 * 17];
  size_t stride = cols + 1u;
  for (size_t c = 0; c <= cols; ++c)
    sat[c] = 0u;
  for (size_t r = 0; r < rows; ++r) {
    sat[(r + 1u) * stride] = 0u;
    for (size_t c = 0; c < cols; ++c) {
      sat[(r + 1u) * stride + c + 1u] =
          grid[r * cols + c] + sat[r * stride + c + 1u] +
          sat[(r + 1u) * stride + c] - sat[r * stride + c];
    }
  }
  uint32_t total = 0u;
  for (size_t r0 = 0; r0 < rows; r0 += 2u) {
    for (size_t c0 = 0; c0 < cols; c0 += 2u) {
      size_t r1 = r0 + 3u <= rows ? r0 + 3u : rows;
      size_t c1 = c0 + 3u <= cols ? c0 + 3u : cols;
      uint32_t rect = sat[r1 * stride + c1] - sat[r0 * stride + c1] -
                      sat[r1 * stride + c0] + sat[r0 * stride + c0];
      total += rect;
    }
  }
  return total;
}

uint32_t sat_query_branchless_bounds(const uint32_t *grid, size_t rows,
                                     size_t cols) {
  uint32_t sat[17 * 17];
  size_t stride = cols + 1u;
  for (size_t c = 0; c <= cols; ++c)
    sat[c] = 0u;
  for (size_t r = 0; r < rows; ++r) {
    sat[(r + 1u) * stride] = 0u;
    for (size_t c = 0; c < cols; ++c) {
      sat[(r + 1u) * stride + c + 1u] =
          grid[r * cols + c] + sat[r * stride + c + 1u] +
          sat[(r + 1u) * stride + c] - sat[r * stride + c];
    }
  }
  uint32_t acc = 0u;
  for (size_t i = 0; i < rows; ++i) {
    size_t r0 = clamp_branchless(i, rows);
    size_t c0 = clamp_branchless((i * 3u) & 7u, cols);
    size_t r1 = clamp_branchless(r0 + 4u, rows);
    size_t c1 = clamp_branchless(c0 + 5u, cols);
    acc ^= sat[r1 * stride + c1] - sat[r0 * stride + c1] -
           sat[r1 * stride + c0] + sat[r0 * stride + c0];
  }
  return acc;
}

uint32_t sat_max_square_sum(const uint32_t *grid, size_t rows, size_t cols,
                            size_t side) {
  uint32_t sat[17 * 17];
  size_t stride = cols + 1u;
  for (size_t c = 0; c <= cols; ++c)
    sat[c] = 0u;
  for (size_t r = 0; r < rows; ++r) {
    sat[(r + 1u) * stride] = 0u;
    for (size_t c = 0; c < cols; ++c) {
      sat[(r + 1u) * stride + c + 1u] =
          grid[r * cols + c] + sat[r * stride + c + 1u] +
          sat[(r + 1u) * stride + c] - sat[r * stride + c];
    }
  }
  uint32_t best = 0u;
  for (size_t r = 0; r + side <= rows; ++r) {
    for (size_t c = 0; c + side <= cols; ++c) {
      size_t r1 = r + side;
      size_t c1 = c + side;
      uint32_t sum = sat[r1 * stride + c1] - sat[r * stride + c1] -
                     sat[r1 * stride + c] + sat[r * stride + c];
      if (sum > best)
        best = sum;
    }
  }
  return best;
}

uint32_t sat_mean_exceed_count(const uint32_t *grid, size_t rows, size_t cols,
                               uint32_t thresh) {
  uint32_t sat[17 * 17];
  size_t stride = cols + 1u;
  for (size_t c = 0; c <= cols; ++c)
    sat[c] = 0u;
  for (size_t r = 0; r < rows; ++r) {
    sat[(r + 1u) * stride] = 0u;
    for (size_t c = 0; c < cols; ++c) {
      sat[(r + 1u) * stride + c + 1u] =
          grid[r * cols + c] + sat[r * stride + c + 1u] +
          sat[(r + 1u) * stride + c] - sat[r * stride + c];
    }
  }
  uint32_t hits = 0u;
  for (size_t r = 0; r + 2u <= rows; ++r) {
    for (size_t c = 0; c + 3u <= cols; ++c) {
      uint32_t sum = sat[(r + 2u) * stride + (c + 3u)] -
                     sat[r * stride + (c + 3u)] -
                     sat[(r + 2u) * stride + c] + sat[r * stride + c];
      if (sum > thresh * 6u)
        ++hits;
    }
  }
  return hits;
}

uint32_t sat_suffix_2d_table(const uint32_t *grid, size_t rows, size_t cols) {
  uint32_t suf[17 * 17];
  size_t stride = cols + 1u;
  for (size_t c = 0; c <= cols; ++c)
    suf[rows * stride + c] = 0u;
  for (size_t r = rows; r > 0u; --r) {
    suf[(r - 1u) * stride + cols] = 0u;
    for (size_t c = cols; c > 0u; --c) {
      suf[(r - 1u) * stride + (c - 1u)] =
          grid[(r - 1u) * cols + (c - 1u)] + suf[r * stride + (c - 1u)] +
          suf[(r - 1u) * stride + c] - suf[r * stride + c];
    }
  }
  return suf[0] ^ checksum_table(suf, (rows + 1u) * stride);
}

int main(int argc, char **argv) {
  uint32_t grid[12 * 12];
  uint32_t seed = (uint32_t)argc * 37u + (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 144u; ++i) {
    seed = seed * 1103515245u + 12345u;
    grid[i] = (seed >> 16u) & 63u;
  }
  uint32_t acc = 0u;
  acc += sat_build_naive_row_major(grid, 12u, 12u);
  acc += sat_build_two_pass_row_col(grid, 12u, 12u);
  acc += sat_build_two_pass_col_row(grid, 12u, 12u);
  acc += sat_build_padded_border(grid, 12u, 12u);
  acc += sat_build_inplace_pointer(grid, 12u, 12u);
  acc += sat_build_unroll4_horiz(grid, 12u, 12u);
  acc += sat_query_inclusion_exclusion(grid, 12u, 12u);
  acc += sat_query_branchless_bounds(grid, 12u, 12u);
  acc += sat_max_square_sum(grid, 12u, 12u, 4u);
  acc += sat_mean_exceed_count(grid, 12u, 12u, 30u);
  acc += sat_suffix_2d_table(grid, 12u, 12u);
  return (int)((acc + (uint32_t)(argv[0][0] == 0)) & 0x7fu);
}
