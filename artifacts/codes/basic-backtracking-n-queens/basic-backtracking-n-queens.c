#include <stddef.h>
#include <stdint.h>

// N-Queens backtracking variants contrasting conflict checks, bitmasks, and stacks.
static uint32_t nq_array_scan_go(uint32_t row, uint32_t n, uint32_t *cols) {
  if (row == n)
    return 1u;
  uint32_t total = 0;
  for (uint32_t c = 0; c < n; ++c) {
    uint32_t ok = 1u;
    for (uint32_t r = 0; r < row; ++r) {
      uint32_t pc = cols[r];
      uint32_t dc = pc > c ? pc - c : c - pc;
      if (pc == c || dc == row - r) {
        ok = 0u;
        break;
      }
    }
    if (ok) {
      cols[row] = c;
      total += nq_array_scan_go(row + 1u, n, cols);
    }
  }
  return total;
}

uint32_t nq_rec_array_scan(uint32_t n) {
  uint32_t cols[12] = {0};
  if (n > 12u)
    return 0u;
  return nq_array_scan_go(0u, n, cols);
}

static uint32_t nq_tables_go(uint32_t row, uint32_t n, uint8_t *used_c,
                             uint8_t *used_d1, uint8_t *used_d2) {
  if (row == n)
    return 1u;
  uint32_t total = 0;
  for (uint32_t c = 0; c < n; ++c) {
    uint32_t d1 = row + c;
    uint32_t d2 = row + n - 1u - c;
    if (!used_c[c] && !used_d1[d1] && !used_d2[d2]) {
      used_c[c] = 1u;
      used_d1[d1] = 1u;
      used_d2[d2] = 1u;
      total += nq_tables_go(row + 1u, n, used_c, used_d1, used_d2);
      used_c[c] = 0u;
      used_d1[d1] = 0u;
      used_d2[d2] = 0u;
    }
  }
  return total;
}

uint32_t nq_rec_bool_tables(uint32_t n) {
  if (n > 12u)
    return 0u;
  uint8_t used_c[12] = {0};
  uint8_t used_d1[24] = {0};
  uint8_t used_d2[24] = {0};
  return nq_tables_go(0u, n, used_c, used_d1, used_d2);
}

static uint32_t nq_bm_go(uint32_t all, uint32_t cols, uint32_t d1, uint32_t d2) {
  if (cols == all)
    return 1u;
  uint32_t total = 0;
  uint32_t avail = all & ~(cols | d1 | d2);
  while (avail != 0u) {
    uint32_t bit = avail & (0u - avail);
    avail ^= bit;
    total += nq_bm_go(all, cols | bit, (d1 | bit) << 1u, (d2 | bit) >> 1u);
  }
  return total;
}

uint32_t nq_rec_bitmask(uint32_t n) {
  if (n == 0u || n > 12u)
    return 0u;
  return nq_bm_go((1u << n) - 1u, 0u, 0u, 0u);
}

static uint32_t nq_bm_shift_go(uint32_t row, uint32_t n, uint32_t cols,
                               uint32_t d1, uint32_t d2) {
  if (row == n)
    return 1u;
  uint32_t total = 0;
  uint32_t blocked = cols | d1 | d2;
  for (uint32_t c = 0; c < n; ++c) {
    uint32_t bit = 1u << c;
    if ((blocked & bit) == 0u)
      total += nq_bm_shift_go(row + 1u, n, cols | bit,
                              (d1 | bit) << 1u, (d2 | bit) >> 1u);
  }
  return total;
}

uint32_t nq_rec_bitmask_shift(uint32_t n) {
  if (n == 0u || n > 12u)
    return 0u;
  return nq_bm_shift_go(0u, n, 0u, 0u, 0u);
}

uint32_t nq_rec_bitmask_symmetry(uint32_t n) {
  if (n == 0u || n > 12u)
    return 0u;
  if (n == 1u)
    return 1u;
  uint32_t all = (1u << n) - 1u;
  uint32_t half = n >> 1u;
  uint32_t total = 0;
  for (uint32_t c = 0; c < half; ++c) {
    uint32_t bit = 1u << c;
    total += nq_bm_go(all, bit, bit << 1u, bit >> 1u);
  }
  total <<= 1u;
  if ((n & 1u) != 0u) {
    uint32_t mid = 1u << half;
    total += nq_bm_go(all, mid, mid << 1u, mid >> 1u);
  }
  return total;
}

uint32_t nq_iter_array_stack(uint32_t n) {
  if (n == 0u || n > 12u)
    return 0u;
  uint32_t cols[12] = {0};
  uint32_t row = 0;
  uint32_t col = 0;
  uint32_t total = 0;
  for (;;) {
    while (col < n) {
      uint32_t ok = 1u;
      for (uint32_t r = 0; r < row; ++r) {
        uint32_t pc = cols[r];
        uint32_t dc = pc > col ? pc - col : col - pc;
        if (pc == col || dc == row - r) {
          ok = 0u;
          break;
        }
      }
      if (ok)
        break;
      ++col;
    }
    if (col < n) {
      cols[row] = col;
      if (row + 1u == n) {
        ++total;
        ++col;
      } else {
        ++row;
        col = 0u;
      }
    } else {
      if (row == 0u)
        break;
      --row;
      col = cols[row] + 1u;
    }
  }
  return total;
}

uint32_t nq_iter_bitmask_stack(uint32_t n) {
  if (n == 0u || n > 12u)
    return 0u;
  uint32_t all = (1u << n) - 1u;
  uint32_t st_avail[13];
  uint32_t st_cols[13];
  uint32_t st_d1[13];
  uint32_t st_d2[13];
  uint32_t sp = 0;
  uint32_t total = 0;
  st_avail[0] = all;
  st_cols[0] = 0u;
  st_d1[0] = 0u;
  st_d2[0] = 0u;
  for (;;) {
    uint32_t avail = st_avail[sp];
    if (avail == 0u) {
      if (sp == 0u)
        break;
      --sp;
      continue;
    }
    uint32_t bit = avail & (0u - avail);
    st_avail[sp] = avail ^ bit;
    uint32_t nc = st_cols[sp] | bit;
    if (nc == all) {
      ++total;
      continue;
    }
    uint32_t nd1 = (st_d1[sp] | bit) << 1u;
    uint32_t nd2 = (st_d2[sp] | bit) >> 1u;
    ++sp;
    st_cols[sp] = nc;
    st_d1[sp] = nd1;
    st_d2[sp] = nd2;
    st_avail[sp] = all & ~(nc | nd1 | nd2);
  }
  return total;
}

static uint32_t nq_first_go(uint32_t row, uint32_t n, uint32_t all,
                            uint32_t cols, uint32_t d1, uint32_t d2,
                            uint32_t *out) {
  if (row == n)
    return 1u;
  uint32_t avail = all & ~(cols | d1 | d2);
  while (avail != 0u) {
    uint32_t bit = avail & (0u - avail);
    avail ^= bit;
    uint32_t c = 0;
    uint32_t t = bit;
    while ((t & 1u) == 0u) {
      t >>= 1u;
      ++c;
    }
    out[row] = c;
    if (nq_first_go(row + 1u, n, all, cols | bit,
                    (d1 | bit) << 1u, (d2 | bit) >> 1u, out))
      return 1u;
  }
  return 0u;
}

uint32_t nq_first_solution_hash(uint32_t n) {
  if (n == 0u || n > 12u)
    return 0u;
  uint32_t out[12] = {0};
  if (!nq_first_go(0u, n, (1u << n) - 1u, 0u, 0u, 0u, out))
    return 0u;
  uint32_t h = 2166136261u;
  for (uint32_t i = 0; i < n; ++i)
    h = (h ^ out[i]) * 16777619u;
  return h;
}

uint32_t nq_count_from_preset(uint32_t n, uint32_t row0_col) {
  if (n == 0u || n > 12u || row0_col >= n)
    return 0u;
  uint32_t all = (1u << n) - 1u;
  uint32_t bit = 1u << row0_col;
  return nq_bm_go(all, bit, bit << 1u, bit >> 1u);
}

uint32_t nq_is_valid_placement(const uint32_t *placement, uint32_t n) {
  if (n == 0u || n > 12u)
    return 0u;
  uint32_t cols = 0u, d1 = 0u, d2 = 0u;
  for (uint32_t r = 0; r < n; ++r) {
    uint32_t c = placement[r];
    if (c >= n)
      return 0u;
    uint32_t cb = 1u << c;
    uint32_t b1 = 1u << (r + c);
    uint32_t b2 = 1u << (r + n - 1u - c);
    if ((cols & cb) || (d1 & b1) || (d2 & b2))
      return 0u;
    cols |= cb;
    d1 |= b1;
    d2 |= b2;
  }
  return 1u;
}

static uint32_t nq_board_safe(const uint8_t *board, uint32_t n,
                              uint32_t row, uint32_t col) {
  for (uint32_t r = 0; r < row; ++r) {
    if (board[r * n + col])
      return 0u;
    uint32_t dr = row - r;
    if (col >= dr && board[r * n + (col - dr)])
      return 0u;
    if (col + dr < n && board[r * n + (col + dr)])
      return 0u;
  }
  return 1u;
}

static uint32_t nq_board_go(uint8_t *board, uint32_t n, uint32_t row) {
  if (row == n)
    return 1u;
  uint32_t total = 0;
  for (uint32_t c = 0; c < n; ++c) {
    if (nq_board_safe(board, n, row, c)) {
      board[row * n + c] = 1u;
      total += nq_board_go(board, n, row + 1u);
      board[row * n + c] = 0u;
    }
  }
  return total;
}

uint32_t nq_rec_board_2d(uint32_t n) {
  if (n == 0u || n > 10u)
    return 0u;
  uint8_t board[100] = {0};
  return nq_board_go(board, n, 0u);
}

uint32_t nq_iter_bitmask_first(uint32_t n) {
  if (n == 0u || n > 12u)
    return 0u;
  uint32_t all = (1u << n) - 1u;
  uint32_t st_avail[13];
  uint32_t st_cols[13];
  uint32_t st_d1[13];
  uint32_t st_d2[13];
  uint32_t choice[13] = {0};
  uint32_t sp = 0;
  st_avail[0] = all;
  st_cols[0] = 0u;
  st_d1[0] = 0u;
  st_d2[0] = 0u;
  for (;;) {
    uint32_t avail = st_avail[sp];
    if (avail == 0u) {
      if (sp == 0u)
        return 0u;
      --sp;
      continue;
    }
    uint32_t bit = avail & (0u - avail);
    st_avail[sp] = avail ^ bit;
    choice[sp] = bit;
    uint32_t nc = st_cols[sp] | bit;
    if (nc == all) {
      uint32_t sum = 0;
      for (uint32_t i = 0; i <= sp; ++i)
        sum = sum * 31u + choice[i];
      return sum;
    }
    uint32_t nd1 = (st_d1[sp] | bit) << 1u;
    uint32_t nd2 = (st_d2[sp] | bit) >> 1u;
    ++sp;
    st_cols[sp] = nc;
    st_d1[sp] = nd1;
    st_d2[sp] = nd2;
    st_avail[sp] = all & ~(nc | nd1 | nd2);
  }
}

int main(int argc, char **argv) {
  uint32_t n = 6u + ((uint32_t)(unsigned)argc % 3u);
  uint32_t row0 = (uint32_t)(unsigned)argc % n;
  uint32_t sample[8] = {0, 4, 7, 5, 2, 6, 1, 3};
  if (((unsigned)argc & 1u) != 0u)
    sample[0] = 1u;
  uint32_t acc = 0;
  acc += nq_rec_array_scan(n);
  acc ^= nq_rec_bool_tables(n) * 3u;
  acc += nq_rec_bitmask(n) * 5u;
  acc ^= nq_rec_bitmask_shift(n) * 7u;
  acc += nq_rec_bitmask_symmetry(n) * 11u;
  acc ^= nq_iter_array_stack(n) * 13u;
  acc += nq_iter_bitmask_stack(n) * 17u;
  acc ^= nq_first_solution_hash(n);
  acc += nq_count_from_preset(n, row0) * 19u;
  acc ^= nq_is_valid_placement(sample, 8u) * 23u;
  acc += nq_rec_board_2d(n) * 29u;
  acc ^= nq_iter_bitmask_first(n);
  return (int)((acc + (uint32_t)(unsigned char)argv[0][0]) & 0x7fu);
}
