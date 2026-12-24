#include <stddef.h>
#include <stdint.h>

// Contrast: insertion vs shell sort, linear vs binary lower bound, branch vs branchless seek sum, SCAN/C-SCAN/LOOK/C-LOOK vs closed-form.
void sort_tracks_insertion(uint32_t *tracks, size_t count) {
  for (size_t i = 1u; i < count; ++i) {
    uint32_t key = tracks[i];
    size_t j = i;
    while (j > 0u && tracks[j - 1u] > key) {
      tracks[j] = tracks[j - 1u];
      --j;
    }
    tracks[j] = key;
  }
}

void sort_tracks_shell(uint32_t *tracks, size_t count) {
  for (size_t gap = count >> 1u; gap > 0u; gap >>= 1u) {
    for (size_t i = gap; i < count; ++i) {
      uint32_t key = tracks[i];
      size_t j = i;
      while (j >= gap && tracks[j - gap] > key) {
        tracks[j] = tracks[j - gap];
        j -= gap;
      }
      tracks[j] = key;
    }
  }
}

size_t lower_bound_linear(const uint32_t *sorted, size_t count, uint32_t head) {
  for (size_t i = 0; i < count; ++i) {
    if (sorted[i] >= head)
      return i;
  }
  return count;
}

size_t lower_bound_binary(const uint32_t *sorted, size_t count, uint32_t head) {
  size_t lo = 0;
  size_t hi = count;
  while (lo < hi) {
    size_t mid = lo + ((hi - lo) >> 1u);
    if (sorted[mid] < head)
      lo = mid + 1u;
    else
      hi = mid;
  }
  return lo;
}

uint64_t seek_total_branch(uint32_t head, const uint32_t *order, size_t count) {
  uint64_t total = 0;
  uint32_t cur = head;
  for (size_t i = 0; i < count; ++i) {
    uint32_t next = order[i];
    total += (uint64_t)(next > cur ? next - cur : cur - next);
    cur = next;
  }
  return total;
}

uint64_t seek_total_branchless(uint32_t head, const uint32_t *order,
                               size_t count) {
  uint64_t total = 0;
  uint32_t cur = head;
  for (size_t i = 0; i < count; ++i) {
    int64_t d = (int64_t)order[i] - (int64_t)cur;
    uint64_t mask = (uint64_t)0 - (uint64_t)(d < 0);
    total += ((uint64_t)d ^ mask) - mask;
    cur = order[i];
  }
  return total;
}

uint64_t scan_up_then_down(const uint32_t *sorted, size_t count, uint32_t head,
                           uint32_t max_cyl, uint32_t *order) {
  size_t split = lower_bound_binary(sorted, count, head);
  size_t out = 0;
  uint64_t total = 0;
  uint32_t cur = head;
  for (size_t i = split; i < count; ++i) {
    total += (uint64_t)(sorted[i] - cur);
    cur = sorted[i];
    order[out++] = cur;
  }
  if (split > 0u) {
    total += (uint64_t)(max_cyl - cur);
    cur = max_cyl;
    size_t i = split;
    while (i > 0u) {
      --i;
      total += (uint64_t)(cur - sorted[i]);
      cur = sorted[i];
      order[out++] = cur;
    }
  }
  return total;
}

uint64_t scan_down_then_up(const uint32_t *sorted, size_t count, uint32_t head,
                           uint32_t *order) {
  size_t split = lower_bound_linear(sorted, count, head);
  size_t out = 0;
  uint64_t total = 0;
  uint32_t cur = head;
  size_t i = split;
  while (i > 0u) {
    --i;
    total += (uint64_t)(cur - sorted[i]);
    cur = sorted[i];
    order[out++] = cur;
  }
  if (split < count) {
    total += (uint64_t)cur;
    cur = 0;
    for (size_t j = split; j < count; ++j) {
      total += (uint64_t)(sorted[j] - cur);
      cur = sorted[j];
      order[out++] = cur;
    }
  }
  return total;
}

uint64_t cscan_up_wrap(const uint32_t *sorted, size_t count, uint32_t head,
                       uint32_t max_cyl, uint32_t *order) {
  size_t split = lower_bound_binary(sorted, count, head);
  size_t out = 0;
  uint64_t total = 0;
  uint32_t cur = head;
  for (size_t i = split; i < count; ++i) {
    total += (uint64_t)(sorted[i] - cur);
    cur = sorted[i];
    order[out++] = cur;
  }
  if (split > 0u) {
    total += (uint64_t)(max_cyl - cur) + (uint64_t)max_cyl;
    cur = 0;
    for (size_t i = 0; i < split; ++i) {
      total += (uint64_t)(sorted[i] - cur);
      cur = sorted[i];
      order[out++] = cur;
    }
  }
  return total;
}

uint64_t cscan_up_no_wrap_cost(const uint32_t *sorted, size_t count,
                               uint32_t head, uint32_t max_cyl,
                               uint32_t *order) {
  size_t split = lower_bound_binary(sorted, count, head);
  size_t out = 0;
  uint64_t total = 0;
  uint32_t cur = head;
  for (size_t i = split; i < count; ++i) {
    total += (uint64_t)(sorted[i] - cur);
    cur = sorted[i];
    order[out++] = cur;
  }
  if (split > 0u) {
    total += (uint64_t)(max_cyl - cur);
    cur = 0;
    for (size_t i = 0; i < split; ++i) {
      total += (uint64_t)(sorted[i] - cur);
      cur = sorted[i];
      order[out++] = cur;
    }
  }
  return total;
}

uint64_t look_up_then_down(const uint32_t *sorted, size_t count, uint32_t head,
                           uint32_t *order) {
  size_t split = lower_bound_binary(sorted, count, head);
  size_t out = 0;
  uint64_t total = 0;
  uint32_t cur = head;
  for (size_t i = split; i < count; ++i) {
    total += (uint64_t)(sorted[i] - cur);
    cur = sorted[i];
    order[out++] = cur;
  }
  size_t i = split;
  while (i > 0u) {
    --i;
    uint32_t d = cur > sorted[i] ? cur - sorted[i] : sorted[i] - cur;
    total += (uint64_t)d;
    cur = sorted[i];
    order[out++] = cur;
  }
  return total;
}

uint64_t clook_up_wrap(const uint32_t *sorted, size_t count, uint32_t head,
                       uint32_t *order) {
  size_t split = lower_bound_binary(sorted, count, head);
  size_t out = 0;
  uint64_t total = 0;
  uint32_t cur = head;
  for (size_t i = split; i < count; ++i) {
    total += (uint64_t)(sorted[i] - cur);
    cur = sorted[i];
    order[out++] = cur;
  }
  for (size_t i = 0; i < split; ++i) {
    uint32_t d = cur > sorted[i] ? cur - sorted[i] : sorted[i] - cur;
    total += (uint64_t)d;
    cur = sorted[i];
    order[out++] = cur;
  }
  return total;
}

uint64_t scan_seek_closed_form(const uint32_t *sorted, size_t count,
                               uint32_t head, uint32_t max_cyl) {
  if (count == 0u)
    return 0;
  if (sorted[0] >= head)
    return (uint64_t)(sorted[count - 1u] - head);
  return (uint64_t)(max_cyl - head) + (uint64_t)(max_cyl - sorted[0]);
}

int main(int argc, char **argv) {
  uint32_t tracks_a[32];
  uint32_t tracks_b[32];
  uint32_t order[32];
  const uint32_t max_cyl = 199u;
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < 32u; ++i) {
    seed = seed * 1664525u + 1013904223u;
    uint32_t v = (seed >> 16) % (max_cyl + 1u);
    tracks_a[i] = v;
    tracks_b[i] = v;
  }
  uint32_t head = 53u + ((uint32_t)argc & 31u);

  sort_tracks_insertion(tracks_a, 32u);
  sort_tracks_shell(tracks_b, 32u);

  uint64_t s1 = scan_up_then_down(tracks_a, 32u, head, max_cyl, order);
  uint64_t t1 = seek_total_branch(head, order, 32u);
  uint64_t s2 = scan_down_then_up(tracks_b, 32u, head, order);
  uint64_t t2 = seek_total_branchless(head, order, 32u);
  uint64_t s3 = cscan_up_wrap(tracks_a, 32u, head, max_cyl, order);
  uint64_t s4 = cscan_up_no_wrap_cost(tracks_a, 32u, head, max_cyl, order);
  uint64_t s5 = look_up_then_down(tracks_a, 32u, head, order);
  uint64_t s6 = clook_up_wrap(tracks_a, 32u, head, order);
  uint64_t s7 = scan_seek_closed_form(tracks_a, 32u, head, max_cyl);

  uint64_t acc = s1 + t1 + s2 + t2 + s3 + s4 + s5 + s6 + s7;
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
