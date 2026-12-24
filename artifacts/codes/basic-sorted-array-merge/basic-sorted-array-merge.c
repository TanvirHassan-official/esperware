#include <stddef.h>
#include <stdint.h>

typedef struct {
  uint32_t key;
  uint32_t val;
} MergeItem;

// Variants contrast branchy, pointer, branchless, sentinel, in-place, and set merges.
size_t merge_branch_index(const int32_t *a, size_t na, const int32_t *b,
                          size_t nb, int32_t *out) {
  size_t i = 0;
  size_t j = 0;
  size_t k = 0;
  while (i < na && j < nb) {
    if (a[i] <= b[j]) {
      out[k++] = a[i++];
    } else {
      out[k++] = b[j++];
    }
  }
  while (i < na)
    out[k++] = a[i++];
  while (j < nb)
    out[k++] = b[j++];
  return k;
}

size_t merge_pointer_walk(const int32_t *a, size_t na, const int32_t *b,
                          size_t nb, int32_t *out) {
  const int32_t *pa = a;
  const int32_t *pb = b;
  const int32_t *ea = a + na;
  const int32_t *eb = b + nb;
  int32_t *po = out;
  while (pa != ea && pb != eb) {
    if (*pa <= *pb) {
      *po++ = *pa++;
    } else {
      *po++ = *pb++;
    }
  }
  while (pa != ea)
    *po++ = *pa++;
  while (pb != eb)
    *po++ = *pb++;
  return (size_t)(po - out);
}

size_t merge_branchless_select(const int32_t *a, size_t na, const int32_t *b,
                               size_t nb, int32_t *out) {
  size_t i = 0;
  size_t j = 0;
  size_t k = 0;
  while (i < na && j < nb) {
    int32_t va = a[i];
    int32_t vb = b[j];
    size_t take_a = (size_t)(va <= vb);
    out[k++] = take_a ? va : vb;
    i += take_a;
    j += (1u - take_a);
  }
  while (i < na)
    out[k++] = a[i++];
  while (j < nb)
    out[k++] = b[j++];
  return k;
}

size_t merge_sentinel_guarded(const int32_t *a_sent, size_t na,
                              const int32_t *b_sent, size_t nb, int32_t *out) {
  // Callers must place INT32_MAX at a_sent[na] and b_sent[nb].
  size_t i = 0;
  size_t j = 0;
  size_t total = na + nb;
  for (size_t k = 0; k < total; ++k) {
    if (a_sent[i] <= b_sent[j]) {
      out[k] = a_sent[i++];
    } else {
      out[k] = b_sent[j++];
    }
  }
  return total;
}

size_t merge_reverse_from_end(const int32_t *a, size_t na, const int32_t *b,
                              size_t nb, int32_t *out) {
  size_t i = na;
  size_t j = nb;
  size_t k = na + nb;
  while (i > 0 && j > 0) {
    if (a[i - 1] >= b[j - 1]) {
      out[--k] = a[--i];
    } else {
      out[--k] = b[--j];
    }
  }
  while (i > 0)
    out[--k] = a[--i];
  while (j > 0)
    out[--k] = b[--j];
  return na + nb;
}

size_t merge_inplace_shift(int32_t *buf, size_t mid, size_t total) {
  size_t i = 0;
  size_t j = mid;
  size_t shifts = 0;
  while (i < j && j < total) {
    if (buf[i] <= buf[j]) {
      ++i;
    } else {
      int32_t val = buf[j];
      size_t idx = j;
      while (idx > i) {
        buf[idx] = buf[idx - 1];
        --idx;
        ++shifts;
      }
      buf[i] = val;
      ++i;
      ++j;
    }
  }
  return shifts;
}

size_t merge_inplace_gap_shell(int32_t *buf, size_t total) {
  size_t swaps = 0;
  size_t gap = total;
  while (gap > 1) {
    gap = (gap + 1u) / 2u;
    for (size_t i = 0; i + gap < total; ++i) {
      if (buf[i] > buf[i + gap]) {
        int32_t tmp = buf[i];
        buf[i] = buf[i + gap];
        buf[i + gap] = tmp;
        ++swaps;
      }
    }
  }
  return swaps;
}

size_t merge_union_dedup(const int32_t *a, size_t na, const int32_t *b,
                         size_t nb, int32_t *out) {
  size_t i = 0;
  size_t j = 0;
  size_t k = 0;
  while (i < na && j < nb) {
    int32_t val = 0;
    if (a[i] < b[j]) {
      val = a[i++];
    } else if (b[j] < a[i]) {
      val = b[j++];
    } else {
      val = a[i++];
      ++j;
    }
    if (k == 0 || out[k - 1] != val)
      out[k++] = val;
  }
  while (i < na) {
    if (k == 0 || out[k - 1] != a[i])
      out[k++] = a[i];
    ++i;
  }
  while (j < nb) {
    if (k == 0 || out[k - 1] != b[j])
      out[k++] = b[j];
    ++j;
  }
  return k;
}

size_t merge_intersection(const int32_t *a, size_t na, const int32_t *b,
                          size_t nb, int32_t *out) {
  size_t i = 0;
  size_t j = 0;
  size_t k = 0;
  while (i < na && j < nb) {
    if (a[i] < b[j]) {
      ++i;
    } else if (b[j] < a[i]) {
      ++j;
    } else {
      out[k++] = a[i++];
      ++j;
    }
  }
  return k;
}

size_t merge_difference_ab(const int32_t *a, size_t na, const int32_t *b,
                           size_t nb, int32_t *out) {
  size_t i = 0;
  size_t j = 0;
  size_t k = 0;
  while (i < na && j < nb) {
    if (a[i] < b[j]) {
      out[k++] = a[i++];
    } else if (b[j] < a[i]) {
      ++j;
    } else {
      ++i;
      ++j;
    }
  }
  while (i < na)
    out[k++] = a[i++];
  return k;
}

uint64_t merge_count_inversions(const int32_t *a, size_t na, const int32_t *b,
                                size_t nb, int32_t *out) {
  size_t i = 0;
  size_t j = 0;
  size_t k = 0;
  uint64_t inv = 0;
  while (i < na && j < nb) {
    if (a[i] <= b[j]) {
      out[k++] = a[i++];
    } else {
      out[k++] = b[j++];
      inv += (uint64_t)(na - i);
    }
  }
  while (i < na)
    out[k++] = a[i++];
  while (j < nb)
    out[k++] = b[j++];
  return inv;
}

size_t merge_stable_keyed(const MergeItem *a, size_t na, const MergeItem *b,
                          size_t nb, MergeItem *out) {
  size_t i = 0;
  size_t j = 0;
  size_t k = 0;
  while (i < na && j < nb) {
    if (a[i].key <= b[j].key) {
      out[k++] = a[i++];
    } else {
      out[k++] = b[j++];
    }
  }
  while (i < na)
    out[k++] = a[i++];
  while (j < nb)
    out[k++] = b[j++];
  return k;
}

int main(int argc, char **argv) {
  const size_t n = 24;
  int32_t a[25];
  int32_t b[25];
  int32_t out[48];
  int32_t buf1[48];
  int32_t buf2[48];
  MergeItem ka[24];
  MergeItem kb[24];
  MergeItem kout[48];
  int32_t seed = (int32_t)((unsigned)argc & 0x1fu);
  if (argv[0][0])
    seed += (int32_t)((unsigned char)argv[0][0] & 0x0fu);

  a[0] = seed;
  b[0] = seed - 5;
  for (size_t i = 1; i < n; ++i) {
    a[i] = a[i - 1] + (int32_t)((i * 3u + (unsigned)argc) % 5u);
    b[i] = b[i - 1] + (int32_t)((i * 2u + (unsigned)argc + 1u) % 5u);
  }
  a[n] = INT32_MAX;
  b[n] = INT32_MAX;
  for (size_t i = 0; i < n; ++i) {
    buf1[i] = a[i];
    buf1[n + i] = b[i];
    buf2[i] = a[i];
    buf2[n + i] = b[i];
    ka[i].key = (uint32_t)(a[i] + 100);
    ka[i].val = (uint32_t)i;
    kb[i].key = (uint32_t)(b[i] + 100);
    kb[i].val = (uint32_t)(i + n);
  }

  uint64_t acc = 0;
  acc += (uint64_t)merge_branch_index(a, n, b, n, out) + (uint32_t)out[17];
  acc += (uint64_t)merge_pointer_walk(a, n, b, n, out) + (uint32_t)out[23];
  acc += (uint64_t)merge_branchless_select(a, n, b, n, out) + (uint32_t)out[31];
  acc += (uint64_t)merge_sentinel_guarded(a, n, b, n, out) + (uint32_t)out[40];
  acc += (uint64_t)merge_reverse_from_end(a, n, b, n, out) + (uint32_t)out[9];
  acc += (uint64_t)merge_inplace_shift(buf1, n, n * 2u) + (uint32_t)buf1[27];
  acc += (uint64_t)merge_inplace_gap_shell(buf2, n * 2u) + (uint32_t)buf2[19];
  acc += (uint64_t)merge_union_dedup(a, n, b, n, out) + (uint32_t)out[0];
  acc += (uint64_t)merge_intersection(a, n, b, n, out);
  acc += (uint64_t)merge_difference_ab(a, n, b, n, out);
  acc += merge_count_inversions(a, n, b, n, out) + (uint32_t)out[5];
  acc += (uint64_t)merge_stable_keyed(ka, n, kb, n, kout) + kout[14].val;

  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
