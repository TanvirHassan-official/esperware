#include <stddef.h>
#include <stdint.h>

// Variants contrast partitioning, heaps, partial sorting, BFPRT, and counting.
int32_t select_quickselect_lomuto(int32_t *work, size_t count, size_t k) {
  size_t lo = 0, hi = count - 1;
  while (lo < hi) {
    int32_t pivot = work[hi];
    size_t store = lo;
    for (size_t i = lo; i < hi; ++i) {
      if (work[i] < pivot) {
        int32_t tmp = work[store];
        work[store] = work[i];
        work[i] = tmp;
        ++store;
      }
    }
    int32_t tmp = work[store];
    work[store] = work[hi];
    work[hi] = tmp;
    if (store == k)
      return work[store];
    if (store < k)
      lo = store + 1;
    else
      hi = store - 1;
  }
  return work[lo];
}

int32_t select_quickselect_hoare(int32_t *work, size_t count, size_t k) {
  size_t lo = 0, hi = count - 1;
  while (lo < hi) {
    int32_t pivot = work[lo + (hi - lo) / 2];
    size_t i = lo;
    size_t j = hi;
    for (;;) {
      while (work[i] < pivot)
        ++i;
      while (work[j] > pivot)
        --j;
      if (i >= j)
        break;
      int32_t tmp = work[i];
      work[i] = work[j];
      work[j] = tmp;
      ++i;
      --j;
    }
    if (k <= j)
      hi = j;
    else
      lo = j + 1;
  }
  return work[lo];
}

int32_t select_quickselect_recursive(int32_t *work, size_t lo, size_t hi,
                                     size_t k) {
  if (lo >= hi)
    return work[lo];
  int32_t pivot = work[hi];
  size_t store = lo;
  for (size_t i = lo; i < hi; ++i) {
    if (work[i] < pivot) {
      int32_t tmp = work[store];
      work[store] = work[i];
      work[i] = tmp;
      ++store;
    }
  }
  int32_t tmp = work[store];
  work[store] = work[hi];
  work[hi] = tmp;
  if (store == k)
    return work[store];
  if (store < k)
    return select_quickselect_recursive(work, store + 1, hi, k);
  return select_quickselect_recursive(work, lo, store - 1, k);
}

int32_t select_quickselect_median3(int32_t *work, size_t count, size_t k) {
  size_t lo = 0, hi = count - 1;
  while (lo < hi) {
    size_t mid = lo + (hi - lo) / 2;
    if (work[mid] < work[lo]) {
      int32_t t = work[mid];
      work[mid] = work[lo];
      work[lo] = t;
    }
    if (work[hi] < work[lo]) {
      int32_t t = work[hi];
      work[hi] = work[lo];
      work[lo] = t;
    }
    if (work[mid] < work[hi]) {
      int32_t t = work[mid];
      work[mid] = work[hi];
      work[hi] = t;
    }
    int32_t pivot = work[hi];
    size_t store = lo;
    for (size_t i = lo; i < hi; ++i) {
      if (work[i] < pivot) {
        int32_t t = work[store];
        work[store] = work[i];
        work[i] = t;
        ++store;
      }
    }
    int32_t t = work[store];
    work[store] = work[hi];
    work[hi] = t;
    if (store == k)
      return work[store];
    if (store < k)
      lo = store + 1;
    else
      hi = store - 1;
  }
  return work[lo];
}

int32_t select_partial_selection_sort(int32_t *work, size_t count, size_t k) {
  for (size_t i = 0; i <= k; ++i) {
    size_t min_idx = i;
    for (size_t j = i + 1; j < count; ++j) {
      if (work[j] < work[min_idx])
        min_idx = j;
    }
    int32_t tmp = work[i];
    work[i] = work[min_idx];
    work[min_idx] = tmp;
  }
  return work[k];
}

int32_t select_partial_insertion(const int32_t *values, size_t count,
                                 size_t k) {
  size_t win = k + 1;
  int32_t buf[64];
  for (size_t i = 0; i < win; ++i)
    buf[i] = values[i];
  for (size_t i = 1; i < win; ++i) {
    int32_t v = buf[i];
    size_t j = i;
    while (j > 0 && buf[j - 1] > v) {
      buf[j] = buf[j - 1];
      --j;
    }
    buf[j] = v;
  }
  for (size_t i = win; i < count; ++i) {
    if (values[i] < buf[k]) {
      size_t j = k;
      while (j > 0 && buf[j - 1] > values[i]) {
        buf[j] = buf[j - 1];
        --j;
      }
      buf[j] = values[i];
    }
  }
  return buf[k];
}

int32_t select_max_heap_k(const int32_t *values, size_t count, size_t k) {
  size_t hsize = k + 1;
  int32_t heap[64];
  for (size_t i = 0; i < hsize; ++i)
    heap[i] = values[i];
  for (size_t i = hsize / 2; i > 0; --i) {
    size_t p = i - 1;
    while (p * 2 + 1 < hsize) {
      size_t c = p * 2 + 1;
      if (c + 1 < hsize && heap[c + 1] > heap[c])
        ++c;
      if (heap[p] >= heap[c])
        break;
      int32_t t = heap[p];
      heap[p] = heap[c];
      heap[c] = t;
      p = c;
    }
  }
  for (size_t i = hsize; i < count; ++i) {
    if (values[i] < heap[0]) {
      heap[0] = values[i];
      size_t p = 0;
      while (p * 2 + 1 < hsize) {
        size_t c = p * 2 + 1;
        if (c + 1 < hsize && heap[c + 1] > heap[c])
          ++c;
        if (heap[p] >= heap[c])
          break;
        int32_t t = heap[p];
        heap[p] = heap[c];
        heap[c] = t;
        p = c;
      }
    }
  }
  return heap[0];
}

int32_t select_min_heap_extract(int32_t *work, size_t count, size_t k) {
  size_t hsize = count;
  for (size_t i = hsize / 2; i > 0; --i) {
    size_t p = i - 1;
    while (p * 2 + 1 < hsize) {
      size_t c = p * 2 + 1;
      if (c + 1 < hsize && work[c + 1] < work[c])
        ++c;
      if (work[p] <= work[c])
        break;
      int32_t t = work[p];
      work[p] = work[c];
      work[c] = t;
      p = c;
    }
  }
  int32_t out = work[0];
  for (size_t step = 0; step <= k; ++step) {
    out = work[0];
    --hsize;
    work[0] = work[hsize];
    size_t p = 0;
    while (p * 2 + 1 < hsize) {
      size_t c = p * 2 + 1;
      if (c + 1 < hsize && work[c + 1] < work[c])
        ++c;
      if (work[p] <= work[c])
        break;
      int32_t t = work[p];
      work[p] = work[c];
      work[c] = t;
      p = c;
    }
  }
  return out;
}

int32_t select_three_way_partition(int32_t *work, size_t count, size_t k) {
  size_t lo = 0, hi = count - 1;
  while (lo < hi) {
    int32_t pivot = work[lo + (hi - lo) / 2];
    size_t lt = lo, i = lo, gt = hi;
    while (i <= gt) {
      if (work[i] < pivot) {
        int32_t t = work[lt];
        work[lt] = work[i];
        work[i] = t;
        ++lt;
        ++i;
      } else if (work[i] > pivot) {
        int32_t t = work[i];
        work[i] = work[gt];
        work[gt] = t;
        if (gt == 0)
          break;
        --gt;
      } else {
        ++i;
      }
    }
    if (k < lt)
      hi = lt - 1;
    else if (k > gt)
      lo = gt + 1;
    else
      return pivot;
  }
  return work[lo];
}

int32_t select_median_of_medians(int32_t *work, size_t count, size_t k) {
  size_t lo = 0, hi = count - 1;
  while (hi - lo >= 5) {
    size_t med_end = lo;
    for (size_t g = lo; g <= hi; g += 5) {
      size_t gend = (g + 4 < hi) ? (g + 4) : hi;
      for (size_t i = g + 1; i <= gend; ++i) {
        int32_t v = work[i];
        size_t j = i;
        while (j > g && work[j - 1] > v) {
          work[j] = work[j - 1];
          --j;
        }
        work[j] = v;
      }
      size_t mid = g + (gend - g) / 2;
      int32_t t = work[med_end];
      work[med_end] = work[mid];
      work[mid] = t;
      ++med_end;
    }
    int32_t pivot = work[lo + (med_end - lo) / 2];
    size_t lt = lo, i = lo, gt = hi;
    while (i <= gt) {
      if (work[i] < pivot) {
        int32_t t = work[lt];
        work[lt] = work[i];
        work[i] = t;
        ++lt;
        ++i;
      } else if (work[i] > pivot) {
        int32_t t = work[i];
        work[i] = work[gt];
        work[gt] = t;
        if (gt == 0)
          break;
        --gt;
      } else {
        ++i;
      }
    }
    if (k < lt)
      hi = lt - 1;
    else if (k > gt)
      lo = gt + 1;
    else
      return pivot;
  }
  for (size_t i = lo + 1; i <= hi; ++i) {
    int32_t v = work[i];
    size_t j = i;
    while (j > lo && work[j - 1] > v) {
      work[j] = work[j - 1];
      --j;
    }
    work[j] = v;
  }
  return work[k];
}

int32_t select_counting_range(const uint32_t *values, size_t count, size_t k) {
  size_t freq[64] = {0};
  for (size_t i = 0; i < count; ++i)
    ++freq[values[i] & 63u];
  size_t seen = 0;
  for (size_t bucket = 0; bucket < 64; ++bucket) {
    seen += freq[bucket];
    if (seen > k)
      return (int32_t)bucket;
  }
  return -1;
}

int32_t select_kth_largest_branchless(int32_t *work, size_t count, size_t k) {
  size_t target = count - 1 - k;
  size_t lo = 0, hi = count - 1;
  while (lo < hi) {
    int32_t a = work[lo];
    int32_t b = work[hi];
    int32_t pivot = a < b ? a : b;
    size_t lt = lo, i = lo, gt = hi;
    while (i <= gt) {
      if (work[i] < pivot) {
        int32_t t = work[lt];
        work[lt] = work[i];
        work[i] = t;
        ++lt;
        ++i;
      } else if (work[i] > pivot) {
        int32_t t = work[i];
        work[i] = work[gt];
        work[gt] = t;
        if (gt == 0)
          break;
        --gt;
      } else {
        ++i;
      }
    }
    if (target < lt)
      hi = lt - 1;
    else if (target > gt)
      lo = gt + 1;
    else
      return pivot;
  }
  return work[lo];
}

int main(int argc, char **argv) {
  enum { N = 48 };
  int32_t base[N];
  int32_t work[N];
  uint32_t small[N];
  uint32_t state = (uint32_t)(unsigned)argc * 1103515245u +
                   (uint32_t)(unsigned char)argv[0][0] + 12345u;
  for (size_t i = 0; i < N; ++i) {
    state = state * 1664525u + 1013904223u;
    base[i] = (int32_t)((state >> 20) & 0x1ffu) - 100;
    small[i] = (state >> 24) & 63u;
  }
  size_t k = ((size_t)(unsigned)argc * 11u + 5u) % N;
  int64_t acc = 0;
  for (size_t i = 0; i < N; ++i)
    work[i] = base[i];
  acc += select_quickselect_lomuto(work, N, k);
  for (size_t i = 0; i < N; ++i)
    work[i] = base[i];
  acc += select_quickselect_hoare(work, N, k);
  for (size_t i = 0; i < N; ++i)
    work[i] = base[i];
  acc += select_quickselect_recursive(work, 0, N - 1, k);
  for (size_t i = 0; i < N; ++i)
    work[i] = base[i];
  acc += select_quickselect_median3(work, N, k);
  for (size_t i = 0; i < N; ++i)
    work[i] = base[i];
  acc += select_partial_selection_sort(work, N, k);
  acc += select_partial_insertion(base, N, k);
  acc += select_max_heap_k(base, N, k);
  for (size_t i = 0; i < N; ++i)
    work[i] = base[i];
  acc += select_min_heap_extract(work, N, k);
  for (size_t i = 0; i < N; ++i)
    work[i] = base[i];
  acc += select_three_way_partition(work, N, k);
  for (size_t i = 0; i < N; ++i)
    work[i] = base[i];
  acc += select_median_of_medians(work, N, k);
  acc += select_counting_range(small, N, k);
  for (size_t i = 0; i < N; ++i)
    work[i] = base[i];
  acc += select_kth_largest_branchless(work, N, k);
  return (int)((uint64_t)acc & 0x7fu) + (argv[0][0] == 0);
}
