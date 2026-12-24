#include <stddef.h>
#include <stdint.h>

// Contrast: branch vs branchless nearest search, visited array vs swap-compact vs bitset vs sorted two-pointer, tie-breaking, aging, window greedy.
size_t nearest_linear_branch(const uint32_t *req, const uint8_t *visited,
                             size_t count, uint32_t head) {
  size_t best = count;
  uint32_t best_d = UINT32_MAX;
  for (size_t i = 0; i < count; ++i) {
    if (visited[i] != 0u)
      continue;
    uint32_t d = req[i] > head ? req[i] - head : head - req[i];
    if (d < best_d) {
      best_d = d;
      best = i;
    }
  }
  return best;
}

size_t nearest_linear_branchless(const uint32_t *req, const uint8_t *visited,
                                 size_t count, uint32_t head) {
  size_t best = count;
  uint32_t best_d = UINT32_MAX;
  for (size_t i = 0; i < count; ++i) {
    int64_t diff = (int64_t)req[i] - (int64_t)head;
    uint64_t neg = (uint64_t)0 - (uint64_t)(diff < 0);
    uint32_t d = (uint32_t)(((uint64_t)diff ^ neg) - neg);
    size_t take = (size_t)((visited[i] == 0u) & (d < best_d));
    size_t mask = (size_t)0 - take;
    best = (best & ~mask) | (i & mask);
    best_d = (best_d & ~(uint32_t)mask) | (d & (uint32_t)mask);
  }
  return best;
}

size_t nearest_bitset_scan(const uint32_t *req, uint64_t pending,
                           uint32_t head) {
  size_t best = 64u;
  uint32_t best_d = UINT32_MAX;
  while (pending != 0u) {
    uint64_t lsb = pending & (0u - pending);
    size_t idx = 0;
    uint64_t t = lsb;
    while (t > 1u) {
      t >>= 1u;
      ++idx;
    }
    uint32_t d = req[idx] > head ? req[idx] - head : head - req[idx];
    if (d < best_d) {
      best_d = d;
      best = idx;
    }
    pending &= ~lsb;
  }
  return best;
}

uint64_t sstf_visited_array(const uint32_t *req, size_t count, uint32_t head,
                            uint32_t *order) {
  uint8_t visited[48];
  for (size_t i = 0; i < count; ++i)
    visited[i] = 0;
  uint64_t total = 0;
  uint32_t cur = head;
  for (size_t step = 0; step < count; ++step) {
    size_t next = nearest_linear_branch(req, visited, count, cur);
    visited[next] = 1;
    uint32_t target = req[next];
    total += (uint64_t)(target > cur ? target - cur : cur - target);
    cur = target;
    order[step] = target;
  }
  return total;
}

uint64_t sstf_swap_compact(uint32_t *req, size_t count, uint32_t head,
                           uint32_t *order) {
  uint64_t total = 0;
  uint32_t cur = head;
  for (size_t step = 0; step < count; ++step) {
    size_t rem = count - step;
    size_t best = 0;
    uint32_t best_d = UINT32_MAX;
    for (size_t i = 0; i < rem; ++i) {
      uint32_t d = req[i] > cur ? req[i] - cur : cur - req[i];
      if (d < best_d) {
        best_d = d;
        best = i;
      }
    }
    uint32_t target = req[best];
    req[best] = req[rem - 1u];
    req[rem - 1u] = target;
    total += (uint64_t)best_d;
    cur = target;
    order[step] = target;
  }
  return total;
}

uint64_t sstf_bitset(const uint32_t *req, size_t count, uint32_t head,
                     uint32_t *order) {
  uint64_t pending = (UINT64_C(1) << count) - 1u;
  uint64_t total = 0;
  uint32_t cur = head;
  for (size_t step = 0; step < count; ++step) {
    size_t next = nearest_bitset_scan(req, pending, cur);
    pending &= ~(UINT64_C(1) << next);
    uint32_t target = req[next];
    total += (uint64_t)(target > cur ? target - cur : cur - target);
    cur = target;
    order[step] = target;
  }
  return total;
}

uint64_t sstf_sorted_two_pointer(const uint32_t *sorted, size_t count,
                                 uint32_t head, uint32_t *order) {
  size_t right = 0;
  while (right < count && sorted[right] < head)
    ++right;
  size_t left = right;
  uint64_t total = 0;
  uint32_t cur = head;
  for (size_t step = 0; step < count; ++step) {
    uint32_t target;
    if (left == 0u) {
      target = sorted[right++];
    } else if (right == count) {
      target = sorted[--left];
    } else {
      uint32_t dl = cur - sorted[left - 1u];
      uint32_t dr = sorted[right] - cur;
      if (dl <= dr)
        target = sorted[--left];
      else
        target = sorted[right++];
    }
    total += (uint64_t)(target > cur ? target - cur : cur - target);
    cur = target;
    order[step] = target;
  }
  return total;
}

uint64_t sstf_tie_low_track(const uint32_t *req, size_t count, uint32_t head) {
  uint8_t visited[48];
  for (size_t i = 0; i < count; ++i)
    visited[i] = 0;
  uint64_t total = 0;
  uint32_t cur = head;
  for (size_t step = 0; step < count; ++step) {
    size_t best = count;
    uint32_t best_d = UINT32_MAX;
    for (size_t i = 0; i < count; ++i) {
      if (visited[i] != 0u)
        continue;
      uint32_t d = req[i] > cur ? req[i] - cur : cur - req[i];
      if (d < best_d || (d == best_d && req[i] < req[best])) {
        best_d = d;
        best = i;
      }
    }
    visited[best] = 1;
    total += (uint64_t)best_d;
    cur = req[best];
  }
  return total;
}

uint64_t sstf_tie_keep_dir(const uint32_t *req, size_t count, uint32_t head,
                           int init_dir) {
  uint8_t visited[48];
  for (size_t i = 0; i < count; ++i)
    visited[i] = 0;
  uint64_t total = 0;
  uint32_t cur = head;
  int dir = init_dir;
  for (size_t step = 0; step < count; ++step) {
    size_t best = count;
    uint32_t best_d = UINT32_MAX;
    for (size_t i = 0; i < count; ++i) {
      if (visited[i] != 0u)
        continue;
      uint32_t d = req[i] > cur ? req[i] - cur : cur - req[i];
      int same_dir = (dir >= 0 && req[i] >= cur) || (dir < 0 && req[i] <= cur);
      if (d < best_d || (d == best_d && same_dir)) {
        best_d = d;
        best = i;
      }
    }
    visited[best] = 1;
    if (req[best] != cur)
      dir = req[best] > cur ? 1 : -1;
    total += (uint64_t)best_d;
    cur = req[best];
  }
  return total;
}

uint64_t sstf_bounded_wait(const uint32_t *req, size_t count, uint32_t head,
                           uint32_t max_wait) {
  uint8_t visited[48];
  uint32_t wait[48];
  for (size_t i = 0; i < count; ++i) {
    visited[i] = 0;
    wait[i] = 0;
  }
  uint64_t total = 0;
  uint32_t cur = head;
  for (size_t step = 0; step < count; ++step) {
    size_t next = count;
    for (size_t i = 0; i < count; ++i) {
      if (visited[i] == 0u && wait[i] >= max_wait) {
        next = i;
        break;
      }
    }
    if (next == count)
      next = nearest_linear_branchless(req, visited, count, cur);
    visited[next] = 1;
    for (size_t i = 0; i < count; ++i) {
      if (visited[i] == 0u)
        ++wait[i];
    }
    total += (uint64_t)(req[next] > cur ? req[next] - cur : cur - req[next]);
    cur = req[next];
  }
  return total;
}

uint64_t sstf_window_greedy(uint32_t *req, size_t count, uint32_t head,
                            size_t window) {
  uint64_t total = 0;
  uint32_t cur = head;
  for (size_t step = 0; step < count; ++step) {
    size_t end = step + window;
    if (end > count)
      end = count;
    size_t best = step;
    uint32_t best_d = UINT32_MAX;
    for (size_t i = step; i < end; ++i) {
      uint32_t d = req[i] > cur ? req[i] - cur : cur - req[i];
      if (d < best_d) {
        best_d = d;
        best = i;
      }
    }
    uint32_t target = req[best];
    req[best] = req[step];
    req[step] = target;
    total += (uint64_t)best_d;
    cur = target;
  }
  return total;
}

int main(int argc, char **argv) {
  const size_t n = 32u;
  uint32_t req[32];
  uint32_t scratch_a[32];
  uint32_t scratch_b[32];
  uint32_t sorted[32];
  uint32_t order[32];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < n; ++i) {
    seed = seed * 1103515245u + 12345u;
    uint32_t v = (seed >> 16) % 200u;
    req[i] = v;
    scratch_a[i] = v;
    scratch_b[i] = v;
    sorted[i] = v;
  }
  for (size_t i = 1u; i < n; ++i) {
    uint32_t key = sorted[i];
    size_t j = i;
    while (j > 0u && sorted[j - 1u] > key) {
      sorted[j] = sorted[j - 1u];
      --j;
    }
    sorted[j] = key;
  }
  uint32_t head = 50u + ((uint32_t)argc & 31u);

  uint64_t s1 = sstf_visited_array(req, n, head, order);
  uint64_t s2 = sstf_swap_compact(scratch_a, n, head, order);
  uint64_t s3 = sstf_bitset(req, n, head, order);
  uint64_t s4 = sstf_sorted_two_pointer(sorted, n, head, order);
  uint64_t s5 = sstf_tie_low_track(req, n, head);
  uint64_t s6 = sstf_tie_keep_dir(req, n, head, (argc & 1) ? 1 : -1);
  uint64_t s7 = sstf_bounded_wait(req, n, head, 8u);
  uint64_t s8 = sstf_window_greedy(scratch_b, n, head, 6u);

  uint64_t acc = s1 + s2 + s3 + s4 + s5 + s6 + s7 + s8;
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
