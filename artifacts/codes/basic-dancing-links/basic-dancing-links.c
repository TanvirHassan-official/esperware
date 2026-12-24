#include <stddef.h>
#include <stdint.h>

struct dlx_node {
  uint16_t left;
  uint16_t right;
  uint16_t up;
  uint16_t down;
  uint16_t col;
  uint16_t row;
};

struct dlx_aos {
  struct dlx_node nodes[128];
  uint16_t size[16];
  uint16_t ncols;
  uint16_t count;
};

struct dlx_soa {
  uint16_t left[128];
  uint16_t right[128];
  uint16_t up[128];
  uint16_t down[128];
  uint16_t col[128];
  uint16_t row[128];
  uint16_t size[16];
  uint16_t ncols;
  uint16_t count;
};

// Variants contrast AoS vs SoA toroidal links, MRV vs first-column, and rec vs iter search.
void dlx_build_aos_rowmajor(struct dlx_aos *d, const uint8_t *mat,
                            size_t nrows, size_t ncols) {
  d->ncols = (uint16_t)ncols;
  d->count = (uint16_t)(ncols + 1u);
  for (uint16_t i = 0; i <= d->ncols; ++i) {
    d->nodes[i].left = i == 0u ? d->ncols : (uint16_t)(i - 1u);
    d->nodes[i].right = i == d->ncols ? 0u : (uint16_t)(i + 1u);
    d->nodes[i].up = i;
    d->nodes[i].down = i;
    d->nodes[i].col = i;
    d->nodes[i].row = 0u;
    d->size[i] = 0u;
  }
  for (size_t r = 0; r < nrows; ++r) {
    uint16_t first = 0u;
    for (size_t c = 0; c < ncols; ++c) {
      if (mat[r * ncols + c] == 0u || d->count >= 128u)
        continue;
      uint16_t id = d->count++;
      uint16_t ch = (uint16_t)(c + 1u);
      uint16_t prev_up = d->nodes[ch].up;
      d->nodes[id].col = ch;
      d->nodes[id].row = (uint16_t)r;
      d->nodes[id].up = prev_up;
      d->nodes[id].down = ch;
      d->nodes[prev_up].down = id;
      d->nodes[ch].up = id;
      d->size[ch]++;
      if (first == 0u) {
        first = id;
        d->nodes[id].left = id;
        d->nodes[id].right = id;
      } else {
        uint16_t tail = d->nodes[first].left;
        d->nodes[id].left = tail;
        d->nodes[id].right = first;
        d->nodes[tail].right = id;
        d->nodes[first].left = id;
      }
    }
  }
}

void dlx_build_soa_colmajor(struct dlx_soa *d, const uint8_t *mat,
                            size_t nrows, size_t ncols) {
  uint16_t row_head[16];
  for (size_t r = 0; r < 16u; ++r)
    row_head[r] = 0u;
  d->ncols = (uint16_t)ncols;
  d->count = (uint16_t)(ncols + 1u);
  for (uint16_t i = 0; i <= d->ncols; ++i) {
    d->left[i] = i == 0u ? d->ncols : (uint16_t)(i - 1u);
    d->right[i] = i == d->ncols ? 0u : (uint16_t)(i + 1u);
    d->up[i] = i;
    d->down[i] = i;
    d->col[i] = i;
    d->row[i] = 0u;
    d->size[i] = 0u;
  }
  for (size_t c = 0; c < ncols; ++c) {
    uint16_t ch = (uint16_t)(c + 1u);
    for (size_t r = 0; r < nrows; ++r) {
      if (mat[r * ncols + c] == 0u || d->count >= 128u)
        continue;
      uint16_t id = d->count++;
      uint16_t prev_up = d->up[ch];
      d->col[id] = ch;
      d->row[id] = (uint16_t)r;
      d->up[id] = prev_up;
      d->down[id] = ch;
      d->down[prev_up] = id;
      d->up[ch] = id;
      d->size[ch]++;
      if (row_head[r] == 0u) {
        row_head[r] = id;
        d->left[id] = id;
        d->right[id] = id;
      } else {
        uint16_t first = row_head[r];
        uint16_t tail = d->left[first];
        d->left[id] = tail;
        d->right[id] = first;
        d->right[tail] = id;
        d->left[first] = id;
      }
    }
  }
}

void dlx_cover_col_aos(struct dlx_aos *d, uint16_t col) {
  d->nodes[d->nodes[col].right].left = d->nodes[col].left;
  d->nodes[d->nodes[col].left].right = d->nodes[col].right;
  for (uint16_t i = d->nodes[col].down; i != col; i = d->nodes[i].down) {
    for (uint16_t j = d->nodes[i].right; j != i; j = d->nodes[j].right) {
      d->nodes[d->nodes[j].down].up = d->nodes[j].up;
      d->nodes[d->nodes[j].up].down = d->nodes[j].down;
      d->size[d->nodes[j].col]--;
    }
  }
}

void dlx_uncover_col_aos(struct dlx_aos *d, uint16_t col) {
  for (uint16_t i = d->nodes[col].up; i != col; i = d->nodes[i].up) {
    for (uint16_t j = d->nodes[i].left; j != i; j = d->nodes[j].left) {
      d->size[d->nodes[j].col]++;
      d->nodes[d->nodes[j].down].up = j;
      d->nodes[d->nodes[j].up].down = j;
    }
  }
  d->nodes[d->nodes[col].right].left = col;
  d->nodes[d->nodes[col].left].right = col;
}

void dlx_cover_col_soa(struct dlx_soa *d, uint16_t col) {
  d->left[d->right[col]] = d->left[col];
  d->right[d->left[col]] = d->right[col];
  for (uint16_t i = d->down[col]; i != col; i = d->down[i]) {
    for (uint16_t j = d->right[i]; j != i; j = d->right[j]) {
      d->up[d->down[j]] = d->up[j];
      d->down[d->up[j]] = d->down[j];
      d->size[d->col[j]]--;
    }
  }
}

void dlx_uncover_col_soa(struct dlx_soa *d, uint16_t col) {
  for (uint16_t i = d->up[col]; i != col; i = d->up[i]) {
    for (uint16_t j = d->left[i]; j != i; j = d->left[j]) {
      d->size[d->col[j]]++;
      d->up[d->down[j]] = j;
      d->down[d->up[j]] = j;
    }
  }
  d->left[d->right[col]] = col;
  d->right[d->left[col]] = col;
}

uint16_t dlx_choose_col_first(const struct dlx_aos *d) {
  return d->nodes[0].right;
}

uint16_t dlx_choose_col_mrv_aos(const struct dlx_aos *d) {
  uint16_t best = d->nodes[0].right;
  uint16_t best_sz = d->size[best];
  for (uint16_t c = d->nodes[best].right; c != 0u; c = d->nodes[c].right) {
    if (d->size[c] < best_sz) {
      best = c;
      best_sz = d->size[c];
      if (best_sz <= 1u)
        return best;
    }
  }
  return best;
}

uint16_t dlx_choose_col_mrv_soa(const struct dlx_soa *d) {
  uint16_t best = d->right[0];
  uint16_t best_sz = d->size[best];
  for (uint16_t c = d->right[best]; c != 0u; c = d->right[c]) {
    if (d->size[c] < best_sz) {
      best = c;
      best_sz = d->size[c];
      if (best_sz <= 1u)
        return best;
    }
  }
  return best;
}

uint32_t dlx_search_rec_aos(struct dlx_aos *d, uint16_t depth, uint16_t *sol,
                            uint16_t *sol_len) {
  if (d->nodes[0].right == 0u) {
    *sol_len = depth;
    return 1u;
  }
  uint16_t col = dlx_choose_col_mrv_aos(d);
  if (d->size[col] == 0u)
    return 0u;
  dlx_cover_col_aos(d, col);
  for (uint16_t r = d->nodes[col].down; r != col; r = d->nodes[r].down) {
    sol[depth] = d->nodes[r].row;
    for (uint16_t j = d->nodes[r].right; j != r; j = d->nodes[j].right)
      dlx_cover_col_aos(d, d->nodes[j].col);
    if (dlx_search_rec_aos(d, (uint16_t)(depth + 1u), sol, sol_len) != 0u)
      return 1u;
    for (uint16_t j = d->nodes[r].left; j != r; j = d->nodes[j].left)
      dlx_uncover_col_aos(d, d->nodes[j].col);
  }
  dlx_uncover_col_aos(d, col);
  return 0u;
}

uint32_t dlx_search_rec_soa(struct dlx_soa *d, uint16_t depth, uint16_t *sol,
                            uint16_t *sol_len) {
  if (d->right[0] == 0u) {
    *sol_len = depth;
    return 1u;
  }
  uint16_t col = dlx_choose_col_mrv_soa(d);
  if (d->size[col] == 0u)
    return 0u;
  dlx_cover_col_soa(d, col);
  for (uint16_t r = d->down[col]; r != col; r = d->down[r]) {
    sol[depth] = d->row[r];
    for (uint16_t j = d->right[r]; j != r; j = d->right[j])
      dlx_cover_col_soa(d, d->col[j]);
    if (dlx_search_rec_soa(d, (uint16_t)(depth + 1u), sol, sol_len) != 0u)
      return 1u;
    for (uint16_t j = d->left[r]; j != r; j = d->left[j])
      dlx_uncover_col_soa(d, d->col[j]);
  }
  dlx_uncover_col_soa(d, col);
  return 0u;
}

uint32_t dlx_search_iter_aos(struct dlx_aos *d, uint16_t *sol,
                             uint16_t *sol_len) {
  uint16_t st_col[16], st_row[16], st_phase[16];
  size_t sp = 0;
  st_phase[0] = 0u;
  for (;;) {
    if (st_phase[sp] == 0u) {
      if (d->nodes[0].right == 0u) {
        *sol_len = (uint16_t)sp;
        return 1u;
      }
      uint16_t col = dlx_choose_col_mrv_aos(d);
      if (d->size[col] == 0u) {
        if (sp == 0u)
          return 0u;
        --sp;
        continue;
      }
      dlx_cover_col_aos(d, col);
      st_col[sp] = col;
      st_row[sp] = col;
      st_phase[sp] = 1u;
    } else if (st_phase[sp] == 2u) {
      uint16_t r = st_row[sp];
      for (uint16_t j = d->nodes[r].left; j != r; j = d->nodes[j].left)
        dlx_uncover_col_aos(d, d->nodes[j].col);
      st_phase[sp] = 1u;
    }
    uint16_t col = st_col[sp];
    uint16_t next = d->nodes[st_row[sp]].down;
    if (next == col) {
      dlx_uncover_col_aos(d, col);
      if (sp == 0u)
        return 0u;
      --sp;
      continue;
    }
    st_row[sp] = next;
    sol[sp] = d->nodes[next].row;
    for (uint16_t j = d->nodes[next].right; j != next; j = d->nodes[j].right)
      dlx_cover_col_aos(d, d->nodes[j].col);
    st_phase[sp] = 2u;
    ++sp;
    st_phase[sp] = 0u;
  }
}

uint32_t dlx_verify_links(const struct dlx_aos *d) {
  uint32_t ok = 1u;
  for (uint16_t c = d->nodes[0].right; c != 0u; c = d->nodes[c].right) {
    if (d->nodes[d->nodes[c].right].left != c ||
        d->nodes[d->nodes[c].left].right != c)
      ok = 0u;
    uint16_t cnt = 0u;
    for (uint16_t r = d->nodes[c].down; r != c; r = d->nodes[r].down) {
      if (d->nodes[d->nodes[r].down].up != r ||
          d->nodes[d->nodes[r].right].left != r)
        ok = 0u;
      ++cnt;
    }
    if (cnt != d->size[c])
      ok = 0u;
  }
  return ok;
}

int main(int argc, char **argv) {
  const size_t nrows = 9;
  const size_t ncols = 7;
  uint8_t mat[63];
  uint32_t seed = (uint32_t)argc * 13u + (uint32_t)(unsigned char)argv[0][0];
  for (size_t r = 0; r < nrows; ++r) {
    uint32_t mask = 0u;
    if (r < 3u)
      mask = r == 0u ? 0x09u : (r == 1u ? 0x16u : 0x60u);
    else
      mask = ((seed + (uint32_t)r * 7u) & 0x3fu) | (1u << ((r + seed) % ncols));
    for (size_t c = 0; c < ncols; ++c)
      mat[r * ncols + c] = (uint8_t)((mask >> c) & 1u);
  }
  struct dlx_aos a1, a2;
  struct dlx_soa s1;
  dlx_build_aos_rowmajor(&a1, mat, nrows, ncols);
  dlx_build_aos_rowmajor(&a2, mat, nrows, ncols);
  dlx_build_soa_colmajor(&s1, mat, nrows, ncols);
  uint32_t v0 = dlx_verify_links(&a1);
  uint16_t cf = dlx_choose_col_first(&a1);
  uint16_t cm1 = dlx_choose_col_mrv_aos(&a1);
  uint16_t cm2 = dlx_choose_col_mrv_soa(&s1);
  dlx_cover_col_aos(&a1, cm1);
  dlx_uncover_col_aos(&a1, cm1);
  dlx_cover_col_soa(&s1, cm2);
  dlx_uncover_col_soa(&s1, cm2);
  uint32_t v1 = dlx_verify_links(&a1);
  uint16_t sol1[16], sol2[16], sol3[16];
  uint16_t len1 = 0u, len2 = 0u, len3 = 0u;
  uint32_t ok1 = dlx_search_rec_aos(&a1, 0u, sol1, &len1);
  uint32_t ok2 = dlx_search_rec_soa(&s1, 0u, sol2, &len2);
  uint32_t ok3 = dlx_search_iter_aos(&a2, sol3, &len3);
  uint32_t acc = v0 + v1 + cf + cm1 + cm2 + ok1 + ok2 + ok3 + len1 + len2 + len3;
  for (uint16_t i = 0; i < len1; ++i)
    acc += sol1[i];
  for (uint16_t i = 0; i < len2; ++i)
    acc += sol2[i];
  for (uint16_t i = 0; i < len3; ++i)
    acc += sol3[i];
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
