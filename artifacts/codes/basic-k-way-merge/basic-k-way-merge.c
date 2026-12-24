#include <stddef.h>
#include <stdint.h>

typedef struct {
  int32_t value;
  size_t run;
} HeapNode;

typedef struct {
  int32_t value;
  size_t run;
  size_t pos;
} StreamCursor;

// Variants contrast linear scans, binary heaps, tournament/loser trees, and pairwise merges.
size_t kmerge_linear_scan(const int32_t *runs, const size_t *offsets,
                          const size_t *lengths, size_t k, int32_t *out) {
  size_t pos[16];
  if (k > 16)
    return 0;
  for (size_t r = 0; r < k; ++r)
    pos[r] = 0;
  size_t written = 0;
  for (;;) {
    size_t best_run = k;
    int32_t best_val = 0;
    for (size_t r = 0; r < k; ++r) {
      if (pos[r] < lengths[r]) {
        int32_t v = runs[offsets[r] + pos[r]];
        if (best_run == k || v < best_val) {
          best_val = v;
          best_run = r;
        }
      }
    }
    if (best_run == k)
      break;
    out[written++] = best_val;
    pos[best_run]++;
  }
  return written;
}

size_t kmerge_cursor_scan(const int32_t *runs, const size_t *offsets,
                          const size_t *lengths, size_t k, int32_t *out) {
  StreamCursor cur[16];
  size_t active = 0;
  if (k > 16)
    return 0;
  for (size_t r = 0; r < k; ++r) {
    if (lengths[r] > 0) {
      cur[active].value = runs[offsets[r]];
      cur[active].run = r;
      cur[active].pos = 0;
      ++active;
    }
  }
  size_t written = 0;
  while (active > 0) {
    size_t best = 0;
    for (size_t i = 1; i < active; ++i) {
      if (cur[i].value < cur[best].value)
        best = i;
    }
    out[written++] = cur[best].value;
    size_t r = cur[best].run;
    cur[best].pos++;
    if (cur[best].pos < lengths[r]) {
      cur[best].value = runs[offsets[r] + cur[best].pos];
    } else {
      cur[best] = cur[--active];
    }
  }
  return written;
}

size_t kmerge_min_heap(const int32_t *runs, const size_t *offsets,
                       const size_t *lengths, size_t k, int32_t *out) {
  HeapNode heap[16];
  size_t pos[16];
  size_t hsize = 0;
  if (k > 16)
    return 0;
  for (size_t r = 0; r < k; ++r) {
    pos[r] = 0;
    if (lengths[r] > 0) {
      size_t i = hsize++;
      heap[i].value = runs[offsets[r]];
      heap[i].run = r;
      while (i > 0 && heap[i].value < heap[(i - 1u) / 2u].value) {
        size_t p = (i - 1u) / 2u;
        HeapNode tmp = heap[i];
        heap[i] = heap[p];
        heap[p] = tmp;
        i = p;
      }
    }
  }
  size_t written = 0;
  while (hsize > 0) {
    HeapNode top = heap[0];
    out[written++] = top.value;
    pos[top.run]++;
    if (pos[top.run] < lengths[top.run]) {
      heap[0].value = runs[offsets[top.run] + pos[top.run]];
      heap[0].run = top.run;
    } else {
      heap[0] = heap[--hsize];
    }
    size_t i = 0;
    while (2u * i + 1u < hsize) {
      size_t child = 2u * i + 1u;
      if (child + 1u < hsize && heap[child + 1u].value < heap[child].value)
        ++child;
      if (heap[i].value <= heap[child].value)
        break;
      HeapNode tmp = heap[i];
      heap[i] = heap[child];
      heap[child] = tmp;
      i = child;
    }
  }
  return written;
}

size_t kmerge_heap_replace_root(const int32_t *runs, const size_t *offsets,
                                const size_t *lengths, size_t k, int32_t *out) {
  HeapNode heap[16];
  size_t pos[16];
  size_t hsize = 0;
  if (k > 16)
    return 0;
  for (size_t r = 0; r < k; ++r) {
    pos[r] = 0;
    if (lengths[r] > 0) {
      heap[hsize].value = runs[offsets[r]];
      heap[hsize].run = r;
      ++hsize;
    }
  }
  for (size_t s = hsize / 2u; s > 0; --s) {
    size_t i = s - 1u;
    while (2u * i + 1u < hsize) {
      size_t c = 2u * i + 1u;
      if (c + 1u < hsize && heap[c + 1u].value < heap[c].value)
        ++c;
      if (heap[i].value <= heap[c].value)
        break;
      HeapNode tmp = heap[i];
      heap[i] = heap[c];
      heap[c] = tmp;
      i = c;
    }
  }
  size_t written = 0;
  while (hsize > 0) {
    size_t r = heap[0].run;
    out[written++] = heap[0].value;
    pos[r]++;
    if (pos[r] < lengths[r]) {
      heap[0].value = runs[offsets[r] + pos[r]];
    } else {
      heap[0] = heap[--hsize];
    }
    if (hsize == 0)
      break;
    size_t i = 0;
    HeapNode item = heap[0];
    while (2u * i + 1u < hsize) {
      size_t c = 2u * i + 1u;
      if (c + 1u < hsize && heap[c + 1u].value < heap[c].value)
        ++c;
      if (item.value <= heap[c].value)
        break;
      heap[i] = heap[c];
      i = c;
    }
    heap[i] = item;
  }
  return written;
}

size_t kmerge_tournament_tree(const int32_t *runs, const size_t *offsets,
                              const size_t *lengths, size_t k, int32_t *out) {
  size_t pos[16];
  int32_t cur[16];
  size_t tree[32];
  if (k == 0 || k > 16)
    return 0;
  size_t base = 1;
  while (base < k)
    base <<= 1u;
  for (size_t r = 0; r < k; ++r) {
    pos[r] = 0;
    cur[r] = lengths[r] > 0 ? runs[offsets[r]] : INT32_MAX;
    tree[base + r] = r;
  }
  for (size_t r = k; r < base; ++r)
    tree[base + r] = k;
  for (size_t i = base - 1u; i > 0; --i) {
    size_t l = tree[i * 2u];
    size_t rg = tree[i * 2u + 1u];
    int32_t vl = l < k ? cur[l] : INT32_MAX;
    int32_t vr = rg < k ? cur[rg] : INT32_MAX;
    tree[i] = (vl <= vr) ? l : rg;
  }
  size_t written = 0;
  while (tree[1] < k && pos[tree[1]] < lengths[tree[1]]) {
    size_t w = tree[1];
    out[written++] = cur[w];
    pos[w]++;
    cur[w] = pos[w] < lengths[w] ? runs[offsets[w] + pos[w]] : INT32_MAX;
    for (size_t i = (base + w) >> 1u; i > 0; i >>= 1u) {
      size_t l = tree[i * 2u];
      size_t rg = tree[i * 2u + 1u];
      int32_t vl = l < k ? cur[l] : INT32_MAX;
      int32_t vr = rg < k ? cur[rg] : INT32_MAX;
      tree[i] = (vl <= vr) ? l : rg;
    }
  }
  return written;
}

size_t kmerge_loser_tree(const int32_t *runs, const size_t *offsets,
                         const size_t *lengths, size_t k, int32_t *out) {
  size_t pos[16];
  int32_t cur[17];
  size_t loser[16] = {0};
  if (k == 0 || k > 16)
    return 0;
  for (size_t r = 0; r < k; ++r) {
    pos[r] = 0;
    cur[r] = lengths[r] > 0 ? runs[offsets[r]] : INT32_MAX;
    loser[r] = k;
  }
  cur[k] = INT32_MIN;
  for (size_t r = k; r > 0; --r) {
    size_t s = r - 1u;
    size_t t = (s + k) >> 1u;
    size_t idx = s;
    while (t > 0) {
      if (cur[idx] > cur[loser[t]]) {
        size_t tmp = idx;
        idx = loser[t];
        loser[t] = tmp;
      }
      t >>= 1u;
    }
    loser[0] = idx;
  }
  size_t written = 0;
  while (loser[0] < k && pos[loser[0]] < lengths[loser[0]]) {
    size_t w = loser[0];
    out[written++] = cur[w];
    pos[w]++;
    cur[w] = pos[w] < lengths[w] ? runs[offsets[w] + pos[w]] : INT32_MAX;
    size_t t = (w + k) >> 1u;
    size_t idx = w;
    while (t > 0) {
      if (loser[t] < k && cur[idx] > cur[loser[t]]) {
        size_t tmp = idx;
        idx = loser[t];
        loser[t] = tmp;
      }
      t >>= 1u;
    }
    loser[0] = idx;
  }
  return written;
}

size_t kmerge_pairwise_two_pass(const int32_t *runs, const size_t *offsets,
                                const size_t *lengths, size_t k, int32_t *out,
                                int32_t *scratch) {
  size_t cur_off[16];
  size_t cur_len[16];
  if (k == 0 || k > 16)
    return 0;
  size_t total = 0;
  for (size_t r = 0; r < k; ++r) {
    cur_off[r] = total;
    cur_len[r] = lengths[r];
    for (size_t i = 0; i < lengths[r]; ++i)
      out[total + i] = runs[offsets[r] + i];
    total += lengths[r];
  }
  int32_t *src = out;
  int32_t *dst = scratch;
  size_t num_runs = k;
  while (num_runs > 1) {
    size_t next_runs = 0;
    size_t write = 0;
    for (size_t r = 0; r < num_runs; r += 2u) {
      if (r + 1u == num_runs) {
        size_t start = write;
        for (size_t i = 0; i < cur_len[r]; ++i)
          dst[write++] = src[cur_off[r] + i];
        cur_off[next_runs] = start;
        cur_len[next_runs] = cur_len[r];
      } else {
        size_t start = write;
        size_t i = 0;
        size_t j = 0;
        size_t na = cur_len[r];
        size_t nb = cur_len[r + 1u];
        const int32_t *a = src + cur_off[r];
        const int32_t *b = src + cur_off[r + 1u];
        while (i < na && j < nb)
          dst[write++] = (a[i] <= b[j]) ? a[i++] : b[j++];
        while (i < na)
          dst[write++] = a[i++];
        while (j < nb)
          dst[write++] = b[j++];
        cur_off[next_runs] = start;
        cur_len[next_runs] = na + nb;
      }
      ++next_runs;
    }
    int32_t *tmp = src;
    src = dst;
    dst = tmp;
    num_runs = next_runs;
  }
  if (src != out) {
    for (size_t i = 0; i < total; ++i)
      out[i] = src[i];
  }
  return total;
}

size_t kmerge_sequential_fold(const int32_t *runs, const size_t *offsets,
                              const size_t *lengths, size_t k, int32_t *out,
                              int32_t *scratch) {
  if (k == 0)
    return 0;
  size_t acc_len = lengths[0];
  for (size_t i = 0; i < acc_len; ++i)
    out[i] = runs[offsets[0] + i];
  for (size_t r = 1; r < k; ++r) {
    size_t i = 0;
    size_t j = 0;
    size_t w = 0;
    size_t nr = lengths[r];
    const int32_t *b = runs + offsets[r];
    while (i < acc_len && j < nr)
      scratch[w++] = (out[i] <= b[j]) ? out[i++] : b[j++];
    while (i < acc_len)
      scratch[w++] = out[i++];
    while (j < nr)
      scratch[w++] = b[j++];
    for (size_t t = 0; t < w; ++t)
      out[t] = scratch[t];
    acc_len = w;
  }
  return acc_len;
}

size_t kmerge_dedup_min_heap(const int32_t *runs, const size_t *offsets,
                             const size_t *lengths, size_t k, int32_t *out) {
  HeapNode heap[16];
  size_t pos[16];
  size_t hsize = 0;
  if (k > 16)
    return 0;
  for (size_t r = 0; r < k; ++r) {
    pos[r] = 0;
    if (lengths[r] > 0) {
      size_t i = hsize++;
      heap[i].value = runs[offsets[r]];
      heap[i].run = r;
      while (i > 0 && heap[i].value < heap[(i - 1u) / 2u].value) {
        size_t p = (i - 1u) / 2u;
        HeapNode tmp = heap[i];
        heap[i] = heap[p];
        heap[p] = tmp;
        i = p;
      }
    }
  }
  size_t written = 0;
  while (hsize > 0) {
    HeapNode top = heap[0];
    if (written == 0 || out[written - 1u] != top.value)
      out[written++] = top.value;
    pos[top.run]++;
    if (pos[top.run] < lengths[top.run]) {
      heap[0].value = runs[offsets[top.run] + pos[top.run]];
      heap[0].run = top.run;
    } else {
      heap[0] = heap[--hsize];
    }
    size_t i = 0;
    while (2u * i + 1u < hsize) {
      size_t c = 2u * i + 1u;
      if (c + 1u < hsize && heap[c + 1u].value < heap[c].value)
        ++c;
      if (heap[i].value <= heap[c].value)
        break;
      HeapNode tmp = heap[i];
      heap[i] = heap[c];
      heap[c] = tmp;
      i = c;
    }
  }
  return written;
}

size_t kmerge_top_m_heap(const int32_t *runs, const size_t *offsets,
                         const size_t *lengths, size_t k, size_t m,
                         int32_t *out) {
  HeapNode heap[16];
  size_t pos[16];
  size_t hsize = 0;
  if (k > 16)
    return 0;
  for (size_t r = 0; r < k; ++r) {
    pos[r] = 0;
    if (lengths[r] > 0) {
      size_t i = hsize++;
      heap[i].value = runs[offsets[r]];
      heap[i].run = r;
      while (i > 0 && heap[i].value < heap[(i - 1u) / 2u].value) {
        size_t p = (i - 1u) / 2u;
        HeapNode tmp = heap[i];
        heap[i] = heap[p];
        heap[p] = tmp;
        i = p;
      }
    }
  }
  size_t written = 0;
  while (hsize > 0 && written < m) {
    HeapNode top = heap[0];
    out[written++] = top.value;
    pos[top.run]++;
    if (pos[top.run] < lengths[top.run]) {
      heap[0].value = runs[offsets[top.run] + pos[top.run]];
      heap[0].run = top.run;
    } else {
      heap[0] = heap[--hsize];
    }
    size_t i = 0;
    while (2u * i + 1u < hsize) {
      size_t c = 2u * i + 1u;
      if (c + 1u < hsize && heap[c + 1u].value < heap[c].value)
        ++c;
      if (heap[i].value <= heap[c].value)
        break;
      HeapNode tmp = heap[i];
      heap[i] = heap[c];
      heap[c] = tmp;
      i = c;
    }
  }
  return written;
}

size_t kmerge_reverse_max_heap(const int32_t *runs, const size_t *offsets,
                               const size_t *lengths, size_t k, int32_t *out) {
  HeapNode heap[16];
  size_t rem[16];
  size_t hsize = 0;
  if (k > 16)
    return 0;
  for (size_t r = 0; r < k; ++r) {
    rem[r] = lengths[r];
    if (rem[r] > 0) {
      size_t i = hsize++;
      heap[i].value = runs[offsets[r] + rem[r] - 1u];
      heap[i].run = r;
      while (i > 0 && heap[i].value > heap[(i - 1u) / 2u].value) {
        size_t p = (i - 1u) / 2u;
        HeapNode tmp = heap[i];
        heap[i] = heap[p];
        heap[p] = tmp;
        i = p;
      }
    }
  }
  size_t written = 0;
  while (hsize > 0) {
    HeapNode top = heap[0];
    out[written++] = top.value;
    rem[top.run]--;
    if (rem[top.run] > 0) {
      heap[0].value = runs[offsets[top.run] + rem[top.run] - 1u];
      heap[0].run = top.run;
    } else {
      heap[0] = heap[--hsize];
    }
    size_t i = 0;
    while (2u * i + 1u < hsize) {
      size_t c = 2u * i + 1u;
      if (c + 1u < hsize && heap[c + 1u].value > heap[c].value)
        ++c;
      if (heap[i].value >= heap[c].value)
        break;
      HeapNode tmp = heap[i];
      heap[i] = heap[c];
      heap[c] = tmp;
      i = c;
    }
  }
  return written;
}

size_t kmerge_count_distinct(const int32_t *runs, const size_t *offsets,
                             const size_t *lengths, size_t k) {
  size_t pos[16];
  if (k > 16)
    return 0;
  for (size_t r = 0; r < k; ++r)
    pos[r] = 0;
  size_t distinct = 0;
  int32_t prev = 0;
  for (;;) {
    size_t best_run = k;
    int32_t best_val = 0;
    for (size_t r = 0; r < k; ++r) {
      if (pos[r] < lengths[r]) {
        int32_t v = runs[offsets[r] + pos[r]];
        if (best_run == k || v < best_val) {
          best_val = v;
          best_run = r;
        }
      }
    }
    if (best_run == k)
      break;
    if (distinct == 0 || best_val != prev) {
      prev = best_val;
      ++distinct;
    }
    pos[best_run]++;
  }
  return distinct;
}

int main(int argc, char **argv) {
  const size_t k = 6;
  const size_t offsets[6] = {0, 8, 17, 23, 33, 41};
  const size_t lengths[6] = {8, 9, 6, 10, 8, 7};
  int32_t runs[48];
  int32_t out[48];
  int32_t scratch[48];
  int32_t seed = (int32_t)((unsigned)argc & 0x0fu);
  if (argv[0][0])
    seed += (int32_t)((unsigned char)argv[0][0] & 0x07u);

  for (size_t r = 0; r < k; ++r) {
    int32_t val = seed + (int32_t)(r * 2u) - 6;
    for (size_t i = 0; i < lengths[r]; ++i) {
      val += (int32_t)((i + r * 3u + (unsigned)argc) % 4u);
      runs[offsets[r] + i] = val;
    }
  }

  uint64_t acc = 0;
  acc += (uint64_t)kmerge_linear_scan(runs, offsets, lengths, k, out) +
         (uint32_t)out[11];
  acc += (uint64_t)kmerge_cursor_scan(runs, offsets, lengths, k, out) +
         (uint32_t)out[19];
  acc += (uint64_t)kmerge_min_heap(runs, offsets, lengths, k, out) +
         (uint32_t)out[25];
  acc += (uint64_t)kmerge_heap_replace_root(runs, offsets, lengths, k, out) +
         (uint32_t)out[31];
  acc += (uint64_t)kmerge_tournament_tree(runs, offsets, lengths, k, out) +
         (uint32_t)out[37];
  acc += (uint64_t)kmerge_loser_tree(runs, offsets, lengths, k, out) +
         (uint32_t)out[41];
  acc += (uint64_t)kmerge_pairwise_two_pass(runs, offsets, lengths, k, out,
                                            scratch) +
         (uint32_t)out[7];
  acc += (uint64_t)kmerge_sequential_fold(runs, offsets, lengths, k, out,
                                          scratch) +
         (uint32_t)out[15];
  acc += (uint64_t)kmerge_dedup_min_heap(runs, offsets, lengths, k, out) +
         (uint32_t)out[0];
  acc += (uint64_t)kmerge_top_m_heap(runs, offsets, lengths, k, 12, out) +
         (uint32_t)out[11];
  acc += (uint64_t)kmerge_reverse_max_heap(runs, offsets, lengths, k, out) +
         (uint32_t)out[3];
  acc += (uint64_t)kmerge_count_distinct(runs, offsets, lengths, k);

  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
