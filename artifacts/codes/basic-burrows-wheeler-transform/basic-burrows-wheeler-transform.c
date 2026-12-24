#include <stddef.h>
#include <stdint.h>

// Contrasts cyclic rotation comparisons, sorting passes, LF vs T-vector inverse, and MTF.
int32_t bwt_rot_cmp_mod(const uint8_t *src, size_t n, size_t a, size_t b) {
  for (size_t k = 0; k < n; ++k) {
    uint8_t ca = src[(a + k) % n];
    uint8_t cb = src[(b + k) % n];
    if (ca != cb)
      return ca < cb ? -1 : 1;
  }
  return 0;
}

int32_t bwt_rot_cmp_wrap(const uint8_t *src, size_t n, size_t a, size_t b) {
  size_t ia = a;
  size_t ib = b;
  for (size_t k = 0; k < n; ++k) {
    if (src[ia] != src[ib])
      return src[ia] < src[ib] ? -1 : 1;
    ia++;
    if (ia == n)
      ia = 0u;
    ib++;
    if (ib == n)
      ib = 0u;
  }
  return 0;
}

int32_t bwt_rot_cmp_doubled(const uint8_t *dbl, size_t n, size_t a, size_t b) {
  for (size_t k = 0; k < n; ++k) {
    uint8_t ca = dbl[a + k];
    uint8_t cb = dbl[b + k];
    if (ca != cb)
      return ca < cb ? -1 : 1;
  }
  return 0;
}

void bwt_sort_insertion(const uint8_t *src, size_t n, size_t *order) {
  for (size_t i = 0; i < n; ++i)
    order[i] = i;
  for (size_t i = 1u; i < n; ++i) {
    size_t key = order[i];
    size_t j = i;
    while (j > 0u && bwt_rot_cmp_wrap(src, n, key, order[j - 1u]) < 0) {
      order[j] = order[j - 1u];
      j--;
    }
    order[j] = key;
  }
}

void bwt_sort_shell(const uint8_t *dbl, size_t n, size_t *order) {
  for (size_t i = 0; i < n; ++i)
    order[i] = i;
  for (size_t gap = n >> 1u; gap > 0u; gap >>= 1u) {
    for (size_t i = gap; i < n; ++i) {
      size_t key = order[i];
      size_t j = i;
      while (j >= gap && bwt_rot_cmp_doubled(dbl, n, key, order[j - gap]) < 0) {
        order[j] = order[j - gap];
        j -= gap;
      }
      order[j] = key;
    }
  }
}

size_t bwt_forward_emit_last(const uint8_t *src, const size_t *order, size_t n,
                             uint8_t *last) {
  size_t primary = 0;
  for (size_t i = 0; i < n; ++i) {
    size_t idx = order[i];
    if (idx == 0u) {
      primary = i;
      last[i] = src[n - 1u];
    } else {
      last[i] = src[idx - 1u];
    }
  }
  return primary;
}

void bwt_build_lf_counting(const uint8_t *last, size_t n, size_t *lf) {
  size_t count[256];
  size_t start[256];
  for (size_t i = 0; i < 256u; ++i)
    count[i] = 0u;
  for (size_t i = 0; i < n; ++i)
    count[last[i]]++;
  size_t sum = 0u;
  for (size_t i = 0; i < 256u; ++i) {
    start[i] = sum;
    sum += count[i];
  }
  for (size_t i = 0; i < n; ++i) {
    uint8_t c = last[i];
    lf[i] = start[c]++;
  }
}

void bwt_inverse_walk_lf(const uint8_t *last, const size_t *lf, size_t n,
                         size_t primary, uint8_t *out) {
  size_t idx = primary;
  for (size_t i = n; i > 0u; --i) {
    out[i - 1u] = last[idx];
    idx = lf[idx];
  }
}

void bwt_inverse_tvec_links(const uint8_t *last, size_t n, size_t primary,
                            uint8_t *out) {
  size_t count[256];
  size_t start[256];
  size_t tvec[64];
  for (size_t i = 0; i < 256u; ++i)
    count[i] = 0u;
  for (size_t i = 0; i < n; ++i)
    count[last[i]]++;
  size_t sum = 0u;
  for (size_t i = 0; i < 256u; ++i) {
    start[i] = sum;
    sum += count[i];
  }
  for (size_t i = 0; i < n; ++i) {
    uint8_t c = last[i];
    tvec[start[c]++] = i;
  }
  size_t idx = tvec[primary];
  for (size_t i = 0; i < n; ++i) {
    out[i] = last[idx];
    idx = tvec[idx];
  }
}

void bwt_mtf_encode(const uint8_t *src, size_t n, uint8_t *out) {
  uint8_t list[256];
  for (size_t i = 0; i < 256u; ++i)
    list[i] = (uint8_t)i;
  for (size_t i = 0; i < n; ++i) {
    uint8_t c = src[i];
    size_t pos = 0;
    while (list[pos] != c)
      pos++;
    out[i] = (uint8_t)pos;
    for (size_t j = pos; j > 0u; --j)
      list[j] = list[j - 1u];
    list[0] = c;
  }
}

void bwt_mtf_decode(const uint8_t *mtf, size_t n, uint8_t *out) {
  uint8_t list[256];
  for (size_t i = 0; i < 256u; ++i)
    list[i] = (uint8_t)i;
  for (size_t i = 0; i < n; ++i) {
    size_t pos = mtf[i];
    uint8_t c = list[pos];
    out[i] = c;
    for (size_t j = pos; j > 0u; --j)
      list[j] = list[j - 1u];
    list[0] = c;
  }
}

int main(int argc, char **argv) {
  uint8_t src[32];
  uint8_t dbl[64];
  uint8_t last1[32];
  uint8_t last2[32];
  uint8_t inv1[32];
  uint8_t inv2[32];
  uint8_t mtf[32];
  uint8_t unmtf[32];
  size_t ord1[32];
  size_t ord2[32];
  size_t lf[32];
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 32u; ++i) {
    src[i] = (uint8_t)((seed + (uint32_t)(i % 5u) * 3u) & 7u);
    dbl[i] = src[i];
    dbl[i + 32u] = src[i];
  }
  int32_t c1 = bwt_rot_cmp_mod(src, 32u, 1u, 5u);
  int32_t c2 = bwt_rot_cmp_wrap(src, 32u, 1u, 5u);
  int32_t c3 = bwt_rot_cmp_doubled(dbl, 32u, 1u, 5u);
  bwt_sort_insertion(src, 32u, ord1);
  bwt_sort_shell(dbl, 32u, ord2);
  size_t p1 = bwt_forward_emit_last(src, ord1, 32u, last1);
  size_t p2 = bwt_forward_emit_last(src, ord2, 32u, last2);
  bwt_build_lf_counting(last1, 32u, lf);
  bwt_inverse_walk_lf(last1, lf, 32u, p1, inv1);
  bwt_inverse_tvec_links(last2, 32u, p2, inv2);
  bwt_mtf_encode(last1, 32u, mtf);
  bwt_mtf_decode(mtf, 32u, unmtf);
  uint32_t sum = (uint32_t)(c1 + c2 + c3 + 3) ^ (uint32_t)(p1 ^ p2);
  for (size_t i = 0; i < 32u; ++i)
    sum ^= (uint32_t)(inv1[i] + inv2[i] + unmtf[i] + mtf[i]);
  sum ^= (uint32_t)(argv[0][0] == 0);
  return (int)(sum & 0x7fu);
}
