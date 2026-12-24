#include <stddef.h>
#include <stdint.h>

struct neighbor {
  int64_t dist;
  uint8_t label;
};

// Contrast: distance metrics, unrolled/pointer/SoA loops, insertion/worst-replace/heap/partial-sort top-k, voting.
int64_t distance_l2_sq_pointer(const int32_t *a, const int32_t *b,
                               size_t dims) {
  int64_t sum = 0;
  const int32_t *end = a + dims;
  while (a != end) {
    int64_t diff = (int64_t)*a++ - (int64_t)*b++;
    sum += diff * diff;
  }
  return sum;
}

int64_t distance_l2_sq_unrolled4(const int32_t *a, const int32_t *b) {
  int64_t d0 = (int64_t)a[0] - (int64_t)b[0];
  int64_t d1 = (int64_t)a[1] - (int64_t)b[1];
  int64_t d2 = (int64_t)a[2] - (int64_t)b[2];
  int64_t d3 = (int64_t)a[3] - (int64_t)b[3];
  return d0 * d0 + d1 * d1 + d2 * d2 + d3 * d3;
}

int64_t distance_l1_index(const int32_t *a, const int32_t *b, size_t dims) {
  int64_t sum = 0;
  for (size_t d = 0; d < dims; ++d) {
    int64_t diff = (int64_t)a[d] - (int64_t)b[d];
    sum += diff < 0 ? -diff : diff;
  }
  return sum;
}

int64_t distance_chebyshev(const int32_t *a, const int32_t *b, size_t dims) {
  int64_t best = 0;
  for (size_t d = 0; d < dims; ++d) {
    int64_t diff = (int64_t)a[d] - (int64_t)b[d];
    int64_t ad = diff < 0 ? -diff : diff;
    best = ad > best ? ad : best;
  }
  return best;
}

int64_t distance_cosine_neg_q12(const int32_t *a, const int32_t *b,
                                size_t dims) {
  int64_t dot = 0;
  int64_t na = 0;
  int64_t nb = 0;
  for (size_t d = 0; d < dims; ++d) {
    dot += (int64_t)a[d] * (int64_t)b[d];
    na += (int64_t)a[d] * (int64_t)a[d];
    nb += (int64_t)b[d] * (int64_t)b[d];
  }
  int64_t denom = na * nb + 1;
  int64_t ad = dot < 0 ? -dot : dot;
  int64_t sq = ad * ad * 4096;
  return dot >= 0 ? -(sq / denom) : (sq / denom);
}

void heap_sift_down_max(struct neighbor *heap, size_t size, size_t root) {
  while (root * 2 + 1 < size) {
    size_t child = root * 2 + 1;
    if (child + 1 < size && heap[child + 1].dist > heap[child].dist)
      ++child;
    if (heap[root].dist >= heap[child].dist)
      break;
    struct neighbor tmp = heap[root];
    heap[root] = heap[child];
    heap[child] = tmp;
    root = child;
  }
}

uint8_t knn_insert_predict(const int32_t *train_x, const uint8_t *train_y,
                           size_t count, size_t dims, const int32_t *query,
                           size_t k) {
  struct neighbor best[7];
  for (size_t j = 0; j < k; ++j) {
    best[j].dist = INT64_MAX;
    best[j].label = 0;
  }
  for (size_t i = 0; i < count; ++i) {
    int64_t d = distance_l2_sq_pointer(train_x + i * dims, query, dims);
    if (d >= best[k - 1].dist)
      continue;
    size_t pos = k - 1;
    while (pos > 0 && d < best[pos - 1].dist) {
      best[pos] = best[pos - 1];
      --pos;
    }
    best[pos].dist = d;
    best[pos].label = train_y[i];
  }
  uint32_t votes[4] = {0};
  for (size_t j = 0; j < k; ++j)
    ++votes[best[j].label & 3u];
  uint8_t winner = 0;
  for (uint8_t c = 1; c < 4; ++c) {
    if (votes[c] > votes[winner])
      winner = c;
  }
  return winner;
}

uint8_t knn_replace_worst_predict(const int32_t *train_x,
                                  const uint8_t *train_y, size_t count,
                                  size_t dims, const int32_t *query, size_t k) {
  struct neighbor best[7];
  for (size_t j = 0; j < k; ++j) {
    best[j].dist = INT64_MAX;
    best[j].label = 0;
  }
  for (size_t i = 0; i < count; ++i) {
    int64_t d = distance_l1_index(train_x + i * dims, query, dims);
    size_t worst = 0;
    for (size_t j = 1; j < k; ++j) {
      if (best[j].dist > best[worst].dist)
        worst = j;
    }
    if (d < best[worst].dist) {
      best[worst].dist = d;
      best[worst].label = train_y[i];
    }
  }
  uint32_t votes[4] = {0};
  for (size_t j = 0; j < k; ++j)
    ++votes[best[j].label & 3u];
  uint8_t winner = 0;
  for (uint8_t c = 1; c < 4; ++c) {
    if (votes[c] > votes[winner])
      winner = c;
  }
  return winner;
}

uint8_t knn_max_heap_predict(const int32_t *train_x, const uint8_t *train_y,
                             size_t count, size_t dims, const int32_t *query,
                             size_t k) {
  struct neighbor heap[7];
  for (size_t j = 0; j < k; ++j) {
    heap[j].dist = distance_chebyshev(train_x + j * dims, query, dims);
    heap[j].label = train_y[j];
  }
  for (size_t j = k / 2; j > 0; --j)
    heap_sift_down_max(heap, k, j - 1);
  for (size_t i = k; i < count; ++i) {
    int64_t d = distance_chebyshev(train_x + i * dims, query, dims);
    if (d < heap[0].dist) {
      heap[0].dist = d;
      heap[0].label = train_y[i];
      heap_sift_down_max(heap, k, 0);
    }
  }
  uint32_t votes[4] = {0};
  for (size_t j = 0; j < k; ++j)
    ++votes[heap[j].label & 3u];
  uint8_t winner = 0;
  for (uint8_t c = 1; c < 4; ++c) {
    if (votes[c] > votes[winner])
      winner = c;
  }
  return winner;
}

uint8_t knn_full_sort_predict(const int32_t *train_x, const uint8_t *train_y,
                              size_t count, size_t dims, const int32_t *query,
                              size_t k) {
  struct neighbor all[48];
  for (size_t i = 0; i < count; ++i) {
    all[i].dist = distance_cosine_neg_q12(train_x + i * dims, query, dims);
    all[i].label = train_y[i];
  }
  for (size_t j = 0; j < k; ++j) {
    size_t min_idx = j;
    for (size_t i = j + 1; i < count; ++i) {
      if (all[i].dist < all[min_idx].dist)
        min_idx = i;
    }
    struct neighbor tmp = all[j];
    all[j] = all[min_idx];
    all[min_idx] = tmp;
  }
  uint32_t votes[4] = {0};
  for (size_t j = 0; j < k; ++j)
    ++votes[all[j].label & 3u];
  uint8_t winner = 0;
  for (uint8_t c = 1; c < 4; ++c) {
    if (votes[c] > votes[winner])
      winner = c;
  }
  return winner;
}

uint8_t knn_weighted_predict(const int32_t *train_x, const uint8_t *train_y,
                             size_t count, const int32_t *query, size_t k) {
  struct neighbor best[7];
  for (size_t j = 0; j < k; ++j) {
    best[j].dist = INT64_MAX;
    best[j].label = 0;
  }
  for (size_t i = 0; i < count; ++i) {
    int64_t d = distance_l2_sq_unrolled4(train_x + i * 4u, query);
    size_t pos = k;
    while (pos > 0 && d < best[pos - 1].dist)
      --pos;
    if (pos == k)
      continue;
    for (size_t m = k - 1; m > pos; --m)
      best[m] = best[m - 1];
    best[pos].dist = d;
    best[pos].label = train_y[i];
  }
  uint64_t weights[4] = {0};
  for (size_t j = 0; j < k; ++j) {
    uint64_t denom = (uint64_t)(best[j].dist < 0 ? 0 : best[j].dist) + 1u;
    weights[best[j].label & 3u] += 1000000u / denom;
  }
  uint8_t winner = 0;
  for (uint8_t c = 1; c < 4; ++c) {
    if (weights[c] > weights[winner])
      winner = c;
  }
  return winner;
}

uint8_t knn_soa_l2_nearest(const int32_t *f0, const int32_t *f1,
                           const int32_t *f2, const int32_t *f3,
                           const uint8_t *train_y, size_t count,
                           const int32_t *query) {
  int64_t best_dist = INT64_MAX;
  uint8_t best_label = 0;
  for (size_t i = 0; i < count; ++i) {
    int64_t d0 = (int64_t)f0[i] - (int64_t)query[0];
    int64_t d1 = (int64_t)f1[i] - (int64_t)query[1];
    int64_t d2 = (int64_t)f2[i] - (int64_t)query[2];
    int64_t d3 = (int64_t)f3[i] - (int64_t)query[3];
    int64_t dist = d0 * d0 + d1 * d1 + d2 * d2 + d3 * d3;
    int better = dist < best_dist;
    best_dist = better ? dist : best_dist;
    best_label = better ? train_y[i] : best_label;
  }
  return best_label;
}

int main(int argc, char **argv) {
  int32_t train_x[48 * 4];
  int32_t f0[48];
  int32_t f1[48];
  int32_t f2[48];
  int32_t f3[48];
  uint8_t train_y[48];
  int32_t query[4];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < 48; ++i) {
    for (size_t d = 0; d < 4; ++d) {
      seed = seed * 1664525u + 1013904223u;
      train_x[i * 4 + d] = (int32_t)((seed >> 16) & 0x7fu) - 64;
    }
    f0[i] = train_x[i * 4];
    f1[i] = train_x[i * 4 + 1];
    f2[i] = train_x[i * 4 + 2];
    f3[i] = train_x[i * 4 + 3];
    train_y[i] =
        (uint8_t)((train_x[i * 4] + train_x[i * 4 + 1] + 128) / 64) & 3u;
  }
  for (size_t d = 0; d < 4; ++d) {
    seed = seed * 1664525u + 1013904223u;
    query[d] = (int32_t)((seed >> 16) & 0x7fu) - 64;
  }

  uint64_t digest = (uint64_t)distance_l2_sq_pointer(train_x, query, 4);
  digest = digest * 31u + (uint64_t)distance_l1_index(train_x + 4, query, 4);
  digest = digest * 31u + (uint64_t)distance_chebyshev(train_x + 8, query, 4);
  digest =
      digest * 31u + (uint64_t)distance_cosine_neg_q12(train_x + 12, query, 4);
  for (size_t q = 0; q < 4; ++q) {
    int32_t probe[4];
    for (size_t d = 0; d < 4; ++d)
      probe[d] = query[d] + (int32_t)q * 7;
    digest = digest * 31u + knn_insert_predict(train_x, train_y, 48, 4, probe, 5);
    digest = digest * 31u +
             knn_replace_worst_predict(train_x, train_y, 48, 4, probe, 5);
    digest =
        digest * 31u + knn_max_heap_predict(train_x, train_y, 48, 4, probe, 5);
    digest =
        digest * 31u + knn_full_sort_predict(train_x, train_y, 48, 4, probe, 5);
    digest = digest * 31u + knn_weighted_predict(train_x, train_y, 48, probe, 5);
    digest = digest * 31u + knn_soa_l2_nearest(f0, f1, f2, f3, train_y, 48, probe);
  }
  return (int)(digest & 0x7fu) + (argv[0][0] == 0);
}
