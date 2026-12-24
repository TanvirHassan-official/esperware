#include <stddef.h>
#include <stdint.h>

// Contrast: modulo vs branch vs bitmask ring advance, max-scan oracle, LCR synchronous, Chang-Roberts, Hirschberg-Sinclair, token collect, verify.
size_t ring_next_modulo(size_t idx, size_t n) { return (idx + 1u) % n; }

size_t ring_next_branch(size_t idx, size_t n) {
  size_t next = idx + 1u;
  return next == n ? 0u : next;
}

size_t ring_next_mask(size_t idx, size_t n) { return (idx + 1u) & (n - 1u); }

size_t ring_leader_max_scan(const uint32_t *ids, size_t n) {
  size_t best = 0;
  for (size_t i = 1u; i < n; ++i) {
    if (ids[i] > ids[best])
      best = i;
  }
  return best;
}

uint32_t ring_lcr_synchronous(const uint32_t *ids, size_t n) {
  uint32_t send[32];
  uint32_t recv[32];
  for (size_t i = 0; i < n; ++i)
    send[i] = ids[i];

  for (size_t round = 0; round < n; ++round) {
    for (size_t i = 0; i < n; ++i)
      recv[ring_next_branch(i, n)] = send[i];
    for (size_t i = 0; i < n; ++i)
      send[i] = recv[i] > send[i] ? recv[i] : send[i];
  }
  return send[0];
}

size_t ring_lcr_rounds_count(const uint32_t *ids, size_t n) {
  uint32_t send[32];
  uint32_t recv[32];
  for (size_t i = 0; i < n; ++i)
    send[i] = ids[i];

  for (size_t round = 1u; round <= n; ++round) {
    int changed = 0;
    for (size_t i = 0; i < n; ++i)
      recv[ring_next_modulo(i, n)] = send[i];
    for (size_t i = 0; i < n; ++i) {
      if (recv[i] > send[i]) {
        send[i] = recv[i];
        changed = 1;
      }
    }
    if (!changed)
      return round;
  }
  return n;
}

uint32_t ring_chang_roberts_msgs(const uint32_t *ids, size_t n) {
  uint32_t msgs = 0u;
  for (size_t origin = 0; origin < n; ++origin) {
    uint32_t token = ids[origin];
    size_t cur = ring_next_mask(origin, n);
    msgs += 1u;
    while (cur != origin) {
      if (token > ids[cur]) {
        cur = ring_next_mask(cur, n);
        msgs += 1u;
      } else {
        break;
      }
    }
  }
  return msgs;
}

size_t ring_chang_roberts_survivors(const uint32_t *ids, size_t n,
                                    uint8_t *elected) {
  size_t survivors = 0;
  for (size_t i = 0; i < n; ++i)
    elected[i] = 0;
  for (size_t origin = 0; origin < n; ++origin) {
    uint32_t token = ids[origin];
    size_t cur = ring_next_branch(origin, n);
    while (cur != origin && token > ids[cur])
      cur = ring_next_branch(cur, n);
    if (cur == origin) {
      elected[origin] = 1;
      ++survivors;
    }
  }
  return survivors;
}

size_t ring_hs_phase_probe(const uint32_t *ids, size_t n, uint8_t *active,
                           size_t dist) {
  uint8_t next_active[32];
  size_t alive = 0;
  for (size_t i = 0; i < n; ++i)
    next_active[i] = 0;
  for (size_t i = 0; i < n; ++i) {
    if (active[i] == 0u)
      continue;
    int win = 1;
    for (size_t h = 1u; h <= dist; ++h) {
      size_t cw = (i + h) % n;
      size_t ccw = (i + n - (h % n)) % n;
      if (ids[cw] > ids[i] || ids[ccw] > ids[i]) {
        win = 0;
        break;
      }
    }
    if (win) {
      next_active[i] = 1;
      ++alive;
    }
  }
  for (size_t i = 0; i < n; ++i)
    active[i] = next_active[i];
  return alive;
}

uint32_t ring_hs_total_msgs(const uint32_t *ids, size_t n) {
  uint8_t active[32];
  for (size_t i = 0; i < n; ++i)
    active[i] = 1;
  uint32_t total = 0u;
  size_t dist = 1u;
  while (dist < n) {
    for (size_t i = 0; i < n; ++i) {
      if (active[i] != 0u)
        total += (uint32_t)(dist * 4u);
    }
    if (ring_hs_phase_probe(ids, n, active, dist) <= 1u)
      break;
    dist <<= 1u;
  }
  return total;
}

size_t ring_token_collect_max(const uint32_t *ids, size_t n, size_t start) {
  size_t best_idx = start;
  uint32_t best_id = ids[start];
  size_t cur = ring_next_mask(start, n);
  while (cur != start) {
    if (ids[cur] > best_id) {
      best_id = ids[cur];
      best_idx = cur;
    }
    cur = ring_next_mask(cur, n);
  }
  return best_idx;
}

int ring_verify_unique_leader(const uint32_t *ids, const uint8_t *elected,
                              size_t n) {
  size_t count = 0;
  size_t leader = 0;
  uint32_t max_id = ids[0];
  for (size_t i = 0; i < n; ++i) {
    if (ids[i] > max_id)
      max_id = ids[i];
    if (elected[i] != 0u) {
      leader = i;
      ++count;
    }
  }
  return (count == 1u && ids[leader] == max_id) ? 1 : 0;
}

int main(int argc, char **argv) {
  const size_t n = 16u;
  uint32_t ids[16];
  uint8_t elected[16];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < n; ++i) {
    ids[i] = (uint32_t)(i + 1u) * 17u;
  }
  for (size_t i = n - 1u; i > 0u; --i) {
    seed = seed * 1664525u + 1013904223u;
    size_t j = (size_t)((seed >> 16) % (uint32_t)(i + 1u));
    uint32_t tmp = ids[i];
    ids[i] = ids[j];
    ids[j] = tmp;
  }

  size_t oracle = ring_leader_max_scan(ids, n);
  uint32_t lcr_id = ring_lcr_synchronous(ids, n);
  size_t rounds = ring_lcr_rounds_count(ids, n);
  uint32_t cr_msgs = ring_chang_roberts_msgs(ids, n);
  size_t surv = ring_chang_roberts_survivors(ids, n, elected);
  uint32_t hs_msgs = ring_hs_total_msgs(ids, n);
  size_t tok_idx = ring_token_collect_max(ids, n, (size_t)((unsigned)argc & 15u));
  int ok = ring_verify_unique_leader(ids, elected, n);

  uint32_t acc = (uint32_t)oracle + lcr_id + (uint32_t)rounds + cr_msgs +
                 (uint32_t)surv + hs_msgs + (uint32_t)tok_idx + (uint32_t)ok;
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
