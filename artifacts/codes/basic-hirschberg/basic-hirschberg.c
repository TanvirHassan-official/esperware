#include <stddef.h>
#include <stdint.h>

typedef struct {
  int32_t match;
  int32_t mismatch;
  int32_t gap;
} HbCost;

typedef struct {
  size_t len;
  int32_t score;
  uint32_t hash;
} HbAlign;

typedef struct {
  size_t a_off;
  size_t a_len;
  size_t b_off;
  size_t b_len;
} HbSpan;

// Variants contrast score-row layouts, split scans, and recursion vs explicit stack.
void hb_nw_row_forward(const uint8_t *a, size_t n, const uint8_t *b, size_t m,
                       HbCost c, int32_t *out, int32_t *prev) {
  for (size_t j = 0; j <= m; ++j)
    prev[j] = (int32_t)j * c.gap;
  for (size_t i = 1; i <= n; ++i) {
    out[0] = (int32_t)i * c.gap;
    for (size_t j = 1; j <= m; ++j) {
      int32_t sub = (a[i - 1] == b[j - 1]) ? c.match : c.mismatch;
      int32_t best = prev[j - 1] + sub;
      int32_t up = prev[j] + c.gap;
      int32_t left = out[j - 1] + c.gap;
      if (up > best)
        best = up;
      if (left > best)
        best = left;
      out[j] = best;
    }
    for (size_t j = 0; j <= m; ++j)
      prev[j] = out[j];
  }
  if (n == 0) {
    for (size_t j = 0; j <= m; ++j)
      out[j] = prev[j];
  }
}

void hb_nw_row_reverse(const uint8_t *a, size_t n, const uint8_t *b, size_t m,
                       HbCost c, int32_t *out, int32_t *prev) {
  for (size_t j = 0; j <= m; ++j)
    prev[j] = (int32_t)j * c.gap;
  for (size_t i = 1; i <= n; ++i) {
    uint8_t ai = a[n - i];
    out[0] = (int32_t)i * c.gap;
    for (size_t j = 1; j <= m; ++j) {
      int32_t sub = (ai == b[m - j]) ? c.match : c.mismatch;
      int32_t best = prev[j - 1] + sub;
      int32_t up = prev[j] + c.gap;
      int32_t left = out[j - 1] + c.gap;
      if (up > best)
        best = up;
      if (left > best)
        best = left;
      out[j] = best;
    }
    for (size_t j = 0; j <= m; ++j)
      prev[j] = out[j];
  }
  if (n == 0) {
    for (size_t j = 0; j <= m; ++j)
      out[j] = prev[j];
  }
}

int32_t hb_nw_row_single_buf(const uint8_t *a, size_t n, const uint8_t *b,
                             size_t m, HbCost c, int32_t *row) {
  for (size_t j = 0; j <= m; ++j)
    row[j] = (int32_t)j * c.gap;
  for (size_t i = 1; i <= n; ++i) {
    int32_t diag = row[0];
    row[0] = (int32_t)i * c.gap;
    for (size_t j = 1; j <= m; ++j) {
      int32_t saved = row[j];
      int32_t sub = (a[i - 1] == b[j - 1]) ? c.match : c.mismatch;
      int32_t best = diag + sub;
      int32_t up = saved + c.gap;
      int32_t left = row[j - 1] + c.gap;
      best = up > best ? up : best;
      best = left > best ? left : best;
      row[j] = best;
      diag = saved;
    }
  }
  return row[m];
}

int32_t hb_nw_row_pointer_walk(const uint8_t *a, size_t n, const uint8_t *b,
                               size_t m, HbCost c, int32_t *out,
                               int32_t *prev) {
  for (size_t j = 0; j <= m; ++j)
    prev[j] = (int32_t)j * c.gap;
  int32_t *p = prev;
  int32_t *q = out;
  for (size_t i = 1; i <= n; ++i) {
    uint8_t ai = a[i - 1];
    *q = (int32_t)i * c.gap;
    for (size_t j = 1; j <= m; ++j) {
      int32_t best = p[j - 1] + (ai == b[j - 1] ? c.match : c.mismatch);
      int32_t up = p[j] + c.gap;
      int32_t left = q[j - 1] + c.gap;
      best = up > best ? up : best;
      best = left > best ? left : best;
      q[j] = best;
    }
    int32_t *tmp = p;
    p = q;
    q = tmp;
  }
  return p[m];
}

int32_t hb_nw_row_branchless(const uint8_t *a, size_t n, const uint8_t *b,
                             size_t m, HbCost c, int32_t *row) {
  int32_t diff = c.match - c.mismatch;
  for (size_t j = 0; j <= m; ++j)
    row[j] = (int32_t)j * c.gap;
  for (size_t i = 1; i <= n; ++i) {
    int32_t diag = row[0];
    row[0] = (int32_t)i * c.gap;
    for (size_t j = 1; j <= m; ++j) {
      int32_t saved = row[j];
      int32_t eq = (int32_t)(a[i - 1] == b[j - 1]);
      int32_t d = diag + c.mismatch + eq * diff;
      int32_t u = saved + c.gap;
      int32_t l = row[j - 1] + c.gap;
      int32_t m1 = d > u ? d : u;
      row[j] = m1 > l ? m1 : l;
      diag = saved;
    }
  }
  return row[m];
}

size_t hb_split_index_linear(const int32_t *left, const int32_t *right,
                             size_t m) {
  size_t best_j = 0;
  int32_t best_val = left[0] + right[m];
  for (size_t j = 1; j <= m; ++j) {
    int32_t sum = left[j] + right[m - j];
    if (sum > best_val) {
      best_val = sum;
      best_j = j;
    }
  }
  return best_j;
}

size_t hb_split_index_unrolled(const int32_t *left, const int32_t *right,
                               size_t m) {
  size_t best_j = 0;
  int32_t best_val = left[0] + right[m];
  size_t j = 1;
  for (; j + 1 <= m; j += 2) {
    int32_t s0 = left[j] + right[m - j];
    int32_t s1 = left[j + 1] + right[m - j - 1];
    if (s0 > best_val) {
      best_val = s0;
      best_j = j;
    }
    if (s1 > best_val) {
      best_val = s1;
      best_j = j + 1;
    }
  }
  if (j <= m && left[j] + right[m - j] > best_val)
    best_j = j;
  return best_j;
}

size_t hb_base_align_one_row(uint8_t ch, const uint8_t *b, size_t m, HbCost c,
                             int32_t *score_out, uint32_t *hash_acc) {
  size_t match_pos = m;
  int32_t best_sub = c.mismatch;
  for (size_t j = 0; j < m; ++j) {
    int32_t sub = (ch == b[j]) ? c.match : c.mismatch;
    if (match_pos == m || sub > best_sub) {
      best_sub = sub;
      match_pos = j;
    }
  }
  if (m == 0) {
    *score_out += c.gap;
    *hash_acc = *hash_acc * 31u + 1u;
    return 1;
  }
  int32_t align_score = best_sub + (int32_t)(m - 1) * c.gap;
  int32_t gap_score = (int32_t)(m + 1) * c.gap;
  if (align_score >= gap_score) {
    *score_out += align_score;
    *hash_acc = *hash_acc * 31u + (uint32_t)(match_pos + 2u);
    return m;
  }
  *score_out += gap_score;
  *hash_acc = *hash_acc * 31u + 3u;
  return m + 1;
}

size_t hb_align_recursive_score(const uint8_t *a, size_t n, const uint8_t *b,
                                size_t m, HbCost c, int32_t *score_acc,
                                uint32_t *hash_acc) {
  if (n == 0) {
    *score_acc += (int32_t)m * c.gap;
    *hash_acc = *hash_acc * 33u + (uint32_t)m;
    return m;
  }
  if (n == 1)
    return hb_base_align_one_row(a[0], b, m, c, score_acc, hash_acc);
  size_t mid = n / 2;
  int32_t left[25];
  int32_t right[25];
  int32_t tmp[25];
  hb_nw_row_forward(a, mid, b, m, c, left, tmp);
  hb_nw_row_reverse(a + mid, n - mid, b, m, c, right, tmp);
  size_t split = hb_split_index_linear(left, right, m);
  size_t l_len =
      hb_align_recursive_score(a, mid, b, split, c, score_acc, hash_acc);
  size_t r_len = hb_align_recursive_score(a + mid, n - mid, b + split,
                                          m - split, c, score_acc, hash_acc);
  return l_len + r_len;
}

HbAlign hb_align_recursive_ptr(const uint8_t *a_lo, const uint8_t *a_hi,
                               const uint8_t *b_lo, const uint8_t *b_hi,
                               HbCost c) {
  size_t n = (size_t)(a_hi - a_lo);
  size_t m = (size_t)(b_hi - b_lo);
  HbAlign res = {0, 0, 7u};
  if (n == 0) {
    res.len = m;
    res.score = (int32_t)m * c.gap;
    res.hash = (uint32_t)m + 11u;
    return res;
  }
  if (n == 1) {
    res.len = hb_base_align_one_row(*a_lo, b_lo, m, c, &res.score, &res.hash);
    return res;
  }
  size_t mid = n / 2;
  int32_t left[25], right[25], tmp[25];
  hb_nw_row_forward(a_lo, mid, b_lo, m, c, left, tmp);
  hb_nw_row_reverse(a_lo + mid, n - mid, b_lo, m, c, right, tmp);
  size_t split = hb_split_index_unrolled(left, right, m);
  HbAlign l = hb_align_recursive_ptr(a_lo, a_lo + mid, b_lo, b_lo + split, c);
  HbAlign r = hb_align_recursive_ptr(a_lo + mid, a_hi, b_lo + split, b_hi, c);
  res.len = l.len + r.len;
  res.score = l.score + r.score;
  res.hash = l.hash * 131u ^ r.hash;
  return res;
}

HbAlign hb_align_explicit_stack(const uint8_t *a, size_t n, const uint8_t *b,
                                size_t m, HbCost c) {
  HbSpan stack[64];
  size_t sp = 0;
  stack[sp++] = (HbSpan){0, n, 0, m};
  HbAlign out = {0, 0, 17u};
  int32_t left[25], right[25], tmp[25];
  while (sp > 0) {
    HbSpan cur = stack[--sp];
    if (cur.a_len == 0) {
      out.len += cur.b_len;
      out.score += (int32_t)cur.b_len * c.gap;
      out.hash = out.hash * 33u + (uint32_t)cur.b_len;
    } else if (cur.a_len == 1) {
      out.len += hb_base_align_one_row(a[cur.a_off], b + cur.b_off, cur.b_len,
                                       c, &out.score, &out.hash);
    } else {
      size_t mid = cur.a_len / 2;
      hb_nw_row_forward(a + cur.a_off, mid, b + cur.b_off, cur.b_len, c, left,
                        tmp);
      hb_nw_row_reverse(a + cur.a_off + mid, cur.a_len - mid, b + cur.b_off,
                        cur.b_len, c, right, tmp);
      size_t split = hb_split_index_linear(left, right, cur.b_len);
      stack[sp++] = (HbSpan){cur.a_off + mid, cur.a_len - mid,
                             cur.b_off + split, cur.b_len - split};
      stack[sp++] = (HbSpan){cur.a_off, mid, cur.b_off, split};
    }
  }
  return out;
}

int32_t hb_nw_score_lcs_mode(const uint8_t *a, size_t n, const uint8_t *b,
                             size_t m, int32_t *row) {
  for (size_t j = 0; j <= m; ++j)
    row[j] = 0;
  for (size_t i = 1; i <= n; ++i) {
    int32_t diag = 0;
    for (size_t j = 1; j <= m; ++j) {
      int32_t saved = row[j];
      int32_t val =
          (a[i - 1] == b[j - 1]) ? (diag + 1) : (saved > row[j - 1] ? saved : row[j - 1]);
      row[j] = val;
      diag = saved;
    }
  }
  return row[m];
}

int main(int argc, char **argv) {
  uint8_t a[16];
  uint8_t b[16];
  int32_t r0[25], r1[25];
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 16; ++i) {
    a[i] = (uint8_t)((seed + (uint32_t)i * 7u) & 3u);
    b[i] = (uint8_t)((seed * 3u + (uint32_t)i * 3u + 2u) & 3u);
  }
  HbCost c = {2, -1, -2};
  int32_t score_acc = 0;
  uint32_t hash_acc = 5u;
  size_t rlen = hb_align_recursive_score(a, 16, b, 16, c, &score_acc, &hash_acc);
  HbAlign p_al = hb_align_recursive_ptr(a, a + 16, b, b + 16, c);
  HbAlign s_al = hb_align_explicit_stack(a, 16, b, 16, c);
  int32_t single = hb_nw_row_single_buf(a, 16, b, 16, c, r0);
  int32_t pwalk = hb_nw_row_pointer_walk(a, 16, b, 16, c, r0, r1);
  int32_t bl = hb_nw_row_branchless(a, 16, b, 16, c, r0);
  int32_t lcs = hb_nw_score_lcs_mode(a, 16, b, 16, r0);
  uint32_t mix = (uint32_t)score_acc ^ hash_acc ^ (uint32_t)rlen ^
                 (uint32_t)p_al.score ^ p_al.hash ^ (uint32_t)p_al.len ^
                 (uint32_t)s_al.score ^ s_al.hash ^ (uint32_t)s_al.len ^
                 (uint32_t)(single + pwalk + bl + lcs);
  return (int)((mix + (uint32_t)(unsigned char)argv[0][0]) & 0x7fu);
}
