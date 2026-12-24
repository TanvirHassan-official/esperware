#include <stddef.h>
#include <stdint.h>

// Variants contrast matrix vs bitmask layouts, column heuristics, and search control flow.
uint32_t select_col_first_uncovered(uint32_t active_cols, size_t ncols) {
  for (size_t c = 0; c < ncols; ++c) {
    if ((active_cols & (1u << c)) != 0u)
      return (uint32_t)c;
  }
  return (uint32_t)ncols;
}

uint32_t select_col_mrv_rowmajor(const uint8_t *mat, size_t nrows, size_t ncols,
                                 uint32_t active_rows, uint32_t active_cols) {
  uint32_t best_col = (uint32_t)ncols;
  uint32_t best_count = (uint32_t)nrows + 1u;
  for (size_t c = 0; c < ncols; ++c) {
    if ((active_cols & (1u << c)) == 0u)
      continue;
    uint32_t count = 0;
    for (size_t r = 0; r < nrows; ++r) {
      if ((active_rows & (1u << r)) != 0u && mat[r * ncols + c] != 0u)
        ++count;
    }
    if (count < best_count) {
      best_count = count;
      best_col = (uint32_t)c;
    }
  }
  return best_col;
}

uint32_t select_col_mrv_colmajor(const uint8_t *mat_col, size_t nrows,
                                 size_t ncols, uint32_t active_rows,
                                 uint32_t active_cols) {
  uint32_t best_col = (uint32_t)ncols;
  uint32_t best_count = (uint32_t)nrows + 1u;
  for (size_t c = 0; c < ncols; ++c) {
    if ((active_cols & (1u << c)) == 0u)
      continue;
    const uint8_t *col_ptr = mat_col + c * nrows;
    uint32_t count = 0;
    for (size_t r = 0; r < nrows; ++r) {
      if ((active_rows & (1u << r)) != 0u && col_ptr[r] != 0u)
        ++count;
    }
    if (count < best_count) {
      best_count = count;
      best_col = (uint32_t)c;
    }
  }
  return best_col;
}

uint32_t select_col_mrv_rowmasks(const uint32_t *row_masks, size_t nrows,
                                 size_t ncols, uint32_t active_rows,
                                 uint32_t active_cols) {
  uint32_t best_col = (uint32_t)ncols;
  uint32_t best_count = (uint32_t)nrows + 1u;
  for (size_t c = 0; c < ncols; ++c) {
    uint32_t cbit = 1u << c;
    if ((active_cols & cbit) == 0u)
      continue;
    uint32_t count = 0;
    for (size_t r = 0; r < nrows; ++r) {
      if ((active_rows & (1u << r)) != 0u && (row_masks[r] & cbit) != 0u)
        ++count;
    }
    if (count < best_count) {
      best_count = count;
      best_col = (uint32_t)c;
    }
  }
  return best_col;
}

uint32_t select_col_mrv_early_stop(const uint32_t *col_masks, size_t ncols,
                                   uint32_t active_rows, uint32_t active_cols) {
  uint32_t best_col = (uint32_t)ncols;
  uint32_t best_count = 33u;
  for (size_t c = 0; c < ncols; ++c) {
    if ((active_cols & (1u << c)) == 0u)
      continue;
    uint32_t bits = col_masks[c] & active_rows;
    uint32_t count = 0;
    while (bits != 0u) {
      bits &= bits - 1u;
      ++count;
    }
    if (count < best_count) {
      best_count = count;
      best_col = (uint32_t)c;
      if (count <= 1u)
        return best_col;
    }
  }
  return best_col;
}

uint32_t cover_row_matrix_scan(const uint8_t *mat, size_t nrows, size_t ncols,
                               uint32_t active_rows, uint32_t active_cols,
                               size_t chosen_row, uint32_t *next_rows) {
  uint32_t covered = 0u;
  for (size_t c = 0; c < ncols; ++c) {
    if (mat[chosen_row * ncols + c] != 0u)
      covered |= 1u << c;
  }
  uint32_t remaining = active_rows & ~(1u << chosen_row);
  for (size_t r = 0; r < nrows; ++r) {
    if ((remaining & (1u << r)) == 0u)
      continue;
    for (size_t c = 0; c < ncols; ++c) {
      if ((covered & (1u << c)) != 0u && mat[r * ncols + c] != 0u) {
        remaining &= ~(1u << r);
        break;
      }
    }
  }
  *next_rows = remaining;
  return active_cols & ~covered;
}

uint32_t cover_row_bitmask(const uint32_t *row_masks, const uint32_t *col_masks,
                           size_t ncols, uint32_t active_rows,
                           uint32_t active_cols, size_t chosen_row,
                           uint32_t *next_rows) {
  uint32_t covered = row_masks[chosen_row];
  uint32_t conflict = 1u << chosen_row;
  for (size_t c = 0; c < ncols; ++c) {
    if ((covered & (1u << c)) != 0u)
      conflict |= col_masks[c];
  }
  *next_rows = active_rows & ~conflict;
  return active_cols & ~covered;
}

uint32_t has_empty_column_check(const uint32_t *col_masks, size_t ncols,
                                uint32_t active_rows, uint32_t active_cols) {
  for (size_t c = 0; c < ncols; ++c) {
    if ((active_cols & (1u << c)) != 0u &&
        (col_masks[c] & active_rows) == 0u) {
      return 1u;
    }
  }
  return 0u;
}

uint32_t solve_exact_cover_naive_rec(const uint32_t *row_masks, size_t nrows,
                                     size_t ncols, uint32_t active_rows,
                                     uint32_t active_cols, uint32_t chosen,
                                     uint32_t *sol_out) {
  if (active_cols == 0u) {
    *sol_out = chosen;
    return 1u;
  }
  uint32_t col = select_col_first_uncovered(active_cols, ncols);
  uint32_t cbit = 1u << col;
  for (size_t r = 0; r < nrows; ++r) {
    uint32_t rbit = 1u << r;
    if ((active_rows & rbit) == 0u || (row_masks[r] & cbit) == 0u)
      continue;
    uint32_t cov = row_masks[r];
    uint32_t next_rows = active_rows & ~rbit;
    for (size_t k = 0; k < nrows; ++k) {
      if ((next_rows & (1u << k)) != 0u && (row_masks[k] & cov) != 0u)
        next_rows &= ~(1u << k);
    }
    if (solve_exact_cover_naive_rec(row_masks, nrows, ncols, next_rows,
                                    active_cols & ~cov, chosen | rbit,
                                    sol_out) != 0u) {
      return 1u;
    }
  }
  return 0u;
}

uint32_t solve_exact_cover_mrv_rec(const uint32_t *row_masks,
                                   const uint32_t *col_masks, size_t nrows,
                                   size_t ncols, uint32_t active_rows,
                                   uint32_t active_cols, uint32_t chosen,
                                   uint32_t *sol_out) {
  if (active_cols == 0u) {
    *sol_out = chosen;
    return 1u;
  }
  uint32_t col = select_col_mrv_early_stop(col_masks, ncols, active_rows,
                                           active_cols);
  if (col == (uint32_t)ncols || (col_masks[col] & active_rows) == 0u)
    return 0u;
  uint32_t candidates = col_masks[col] & active_rows;
  while (candidates != 0u) {
    uint32_t rbit = candidates & (uint32_t)(0u - candidates);
    candidates ^= rbit;
    size_t r = 0;
    while (r < nrows && (1u << r) != rbit)
      ++r;
    uint32_t next_rows = 0u;
    uint32_t next_cols = cover_row_bitmask(row_masks, col_masks, ncols,
                                           active_rows, active_cols, r,
                                           &next_rows);
    if (solve_exact_cover_mrv_rec(row_masks, col_masks, nrows, ncols, next_rows,
                                  next_cols, chosen | rbit, sol_out) != 0u) {
      return 1u;
    }
  }
  return 0u;
}

uint32_t solve_exact_cover_iter_stack(const uint32_t *row_masks,
                                      const uint32_t *col_masks, size_t nrows,
                                      size_t ncols, uint32_t *sol_out) {
  uint32_t st_rows[16], st_cols[16], st_cand[16], st_pick[16];
  size_t sp = 0;
  st_rows[0] = (1u << nrows) - 1u;
  st_cols[0] = (1u << ncols) - 1u;
  st_pick[0] = 0u;
  uint32_t c0 = select_col_mrv_early_stop(col_masks, ncols, st_rows[0], st_cols[0]);
  st_cand[0] = c0 < (uint32_t)ncols ? (col_masks[c0] & st_rows[0]) : 0u;
  for (;;) {
    if (st_cand[sp] == 0u) {
      if (sp == 0u)
        return 0u;
      --sp;
      continue;
    }
    uint32_t rbit = st_cand[sp] & (uint32_t)(0u - st_cand[sp]);
    st_cand[sp] ^= rbit;
    size_t r = 0;
    while (r < nrows && (1u << r) != rbit)
      ++r;
    uint32_t nr = 0u;
    uint32_t nc = cover_row_bitmask(row_masks, col_masks, ncols, st_rows[sp],
                                    st_cols[sp], r, &nr);
    uint32_t np = st_pick[sp] | rbit;
    if (nc == 0u) {
      *sol_out = np;
      return 1u;
    }
    if (sp + 1u < 16u && has_empty_column_check(col_masks, ncols, nr, nc) == 0u) {
      uint32_t col = select_col_mrv_early_stop(col_masks, ncols, nr, nc);
      ++sp;
      st_rows[sp] = nr;
      st_cols[sp] = nc;
      st_pick[sp] = np;
      st_cand[sp] = col_masks[col] & nr;
    }
  }
}

uint32_t count_exact_covers_bitmask(const uint32_t *row_masks,
                                    const uint32_t *col_masks, size_t nrows,
                                    size_t ncols, uint32_t active_rows,
                                    uint32_t active_cols, uint32_t limit) {
  if (active_cols == 0u)
    return limit > 0u ? 1u : 0u;
  uint32_t col = select_col_mrv_early_stop(col_masks, ncols, active_rows,
                                           active_cols);
  if (col == (uint32_t)ncols || (col_masks[col] & active_rows) == 0u)
    return 0u;
  uint32_t total = 0u;
  uint32_t candidates = col_masks[col] & active_rows;
  while (candidates != 0u && total < limit) {
    uint32_t rbit = candidates & (uint32_t)(0u - candidates);
    candidates ^= rbit;
    size_t r = 0;
    while (r < nrows && (1u << r) != rbit)
      ++r;
    uint32_t next_rows = 0u;
    uint32_t next_cols = cover_row_bitmask(row_masks, col_masks, ncols,
                                           active_rows, active_cols, r,
                                           &next_rows);
    total += count_exact_covers_bitmask(row_masks, col_masks, nrows, ncols,
                                        next_rows, next_cols, limit - total);
  }
  return total;
}

int main(int argc, char **argv) {
  const size_t nrows = 10;
  const size_t ncols = 7;
  uint8_t mat[70];
  uint8_t mat_col[70];
  uint32_t row_masks[10];
  uint32_t col_masks[7];
  uint32_t seed = (uint32_t)argc * 17u + (uint32_t)(unsigned char)argv[0][0];
  for (size_t c = 0; c < ncols; ++c)
    col_masks[c] = 0u;
  for (size_t r = 0; r < nrows; ++r) {
    uint32_t rm = 0u;
    if (r < 3u) {
      rm = (uint32_t)(r == 0u ? 0x05u : (r == 1u ? 0x1au : 0x60u));
    } else {
      rm = ((seed + (uint32_t)r * 5u) & 0x3fu) | (1u << ((r + seed) % ncols));
    }
    row_masks[r] = rm & ((1u << ncols) - 1u);
    for (size_t c = 0; c < ncols; ++c) {
      uint8_t bit = (uint8_t)((row_masks[r] >> c) & 1u);
      mat[r * ncols + c] = bit;
      mat_col[c * nrows + r] = bit;
      if (bit != 0u)
        col_masks[c] |= 1u << r;
    }
  }
  uint32_t all_rows = (1u << nrows) - 1u;
  uint32_t all_cols = (1u << ncols) - 1u;
  uint32_t next_r1 = 0u, next_r2 = 0u;
  uint32_t c1 = select_col_first_uncovered(all_cols, ncols);
  uint32_t c2 = select_col_mrv_rowmajor(mat, nrows, ncols, all_rows, all_cols);
  uint32_t c3 = select_col_mrv_colmajor(mat_col, nrows, ncols, all_rows, all_cols);
  uint32_t c4 = select_col_mrv_rowmasks(row_masks, nrows, ncols, all_rows, all_cols);
  uint32_t c5 = select_col_mrv_early_stop(col_masks, ncols, all_rows, all_cols);
  uint32_t nc1 = cover_row_matrix_scan(mat, nrows, ncols, all_rows, all_cols, 0, &next_r1);
  uint32_t nc2 = cover_row_bitmask(row_masks, col_masks, ncols, all_rows, all_cols, 0, &next_r2);
  uint32_t empty = has_empty_column_check(col_masks, ncols, next_r2, nc2);
  uint32_t s1 = 0u, s2 = 0u, s3 = 0u;
  uint32_t ok1 = solve_exact_cover_naive_rec(row_masks, nrows, ncols, all_rows, all_cols, 0u, &s1);
  uint32_t ok2 = solve_exact_cover_mrv_rec(row_masks, col_masks, nrows, ncols, all_rows, all_cols, 0u, &s2);
  uint32_t ok3 = solve_exact_cover_iter_stack(row_masks, col_masks, nrows, ncols, &s3);
  uint32_t cnt = count_exact_covers_bitmask(row_masks, col_masks, nrows, ncols, all_rows, all_cols, 8u);
  uint32_t acc = c1 + c2 + c3 + c4 + c5 + nc1 + nc2 + next_r1 + next_r2 + empty;
  acc ^= s1 + s2 + s3 + ok1 + ok2 + ok3 + cnt;
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
