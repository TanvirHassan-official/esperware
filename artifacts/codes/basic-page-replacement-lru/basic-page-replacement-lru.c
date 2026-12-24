#include <stddef.h>
#include <stdint.h>

#define LRU_EMPTY 0xffffffffu
#define LRU_FRAMES 8u
#define LRU_STREAM 48u
#define LRU_HASH_CAP 16u

struct lru_frame {
  uint32_t page;
  uint32_t stamp;
};

struct lru_dnode {
  uint32_t page;
  uint32_t prev;
  uint32_t next;
};

// Contrast: counter/branchless/rescale, reference matrix, 8-bit aging, stack move vs dlist, MRU, AoS vs SoA, hash, LRU-2.
uint32_t lru_counter_scan(const uint32_t *stream, size_t len, size_t cap) {
  uint32_t pages[LRU_FRAMES];
  uint32_t stamps[LRU_FRAMES];
  for (size_t i = 0; i < cap; ++i) {
    pages[i] = LRU_EMPTY;
    stamps[i] = 0u;
  }
  uint32_t clock = 1u;
  uint32_t faults = 0;
  for (size_t i = 0; i < len; ++i) {
    size_t idx = cap;
    for (size_t f = 0; f < cap; ++f) {
      if (pages[f] == stream[i]) {
        idx = f;
        break;
      }
    }
    if (idx < cap) {
      stamps[idx] = clock++;
    } else {
      size_t victim = 0;
      for (size_t f = 1; f < cap; ++f) {
        if (stamps[f] < stamps[victim])
          victim = f;
      }
      pages[victim] = stream[i];
      stamps[victim] = clock++;
      faults += 1u;
    }
  }
  return faults;
}

uint32_t lru_counter_branchless_min(const uint32_t *stamps, size_t cap) {
  uint32_t best_idx = 0u;
  uint32_t best_val = stamps[0];
  for (size_t f = 1; f < cap; ++f) {
    uint32_t take = (uint32_t)(stamps[f] < best_val);
    best_idx = take ? (uint32_t)f : best_idx;
    best_val = take ? stamps[f] : best_val;
  }
  return best_idx;
}

uint32_t lru_matrix_aging(const uint32_t *stream, size_t len) {
  uint32_t pages[LRU_FRAMES];
  uint8_t rows[LRU_FRAMES];
  for (size_t i = 0; i < LRU_FRAMES; ++i) {
    pages[i] = LRU_EMPTY;
    rows[i] = 0u;
  }
  uint32_t faults = 0;
  for (size_t i = 0; i < len; ++i) {
    size_t idx = LRU_FRAMES;
    for (size_t f = 0; f < LRU_FRAMES; ++f) {
      if (pages[f] == stream[i]) {
        idx = f;
        break;
      }
    }
    if (idx == LRU_FRAMES) {
      idx = 0;
      for (size_t f = 1; f < LRU_FRAMES; ++f) {
        if (rows[f] < rows[idx])
          idx = f;
      }
      pages[idx] = stream[i];
      faults += 1u;
    }
    rows[idx] = 0xffu;
    uint8_t clr = (uint8_t)(~(1u << idx));
    for (size_t f = 0; f < LRU_FRAMES; ++f)
      rows[f] &= clr;
  }
  return faults;
}

uint32_t lru_aging_shift_8bit(const uint32_t *stream, size_t len, size_t cap) {
  uint32_t pages[LRU_FRAMES];
  uint8_t age[LRU_FRAMES];
  for (size_t i = 0; i < cap; ++i) {
    pages[i] = LRU_EMPTY;
    age[i] = 0u;
  }
  uint32_t faults = 0;
  for (size_t i = 0; i < len; ++i) {
    for (size_t f = 0; f < cap; ++f)
      age[f] >>= 1;
    size_t idx = cap;
    for (size_t f = 0; f < cap; ++f) {
      if (pages[f] == stream[i]) {
        idx = f;
        break;
      }
    }
    if (idx == cap) {
      idx = 0;
      for (size_t f = 1; f < cap; ++f) {
        if (age[f] < age[idx])
          idx = f;
      }
      pages[idx] = stream[i];
      faults += 1u;
    }
    age[idx] |= 0x80u;
  }
  return faults;
}

uint32_t lru_stack_array_move(const uint32_t *stream, size_t len, size_t cap) {
  uint32_t stack[LRU_FRAMES];
  for (size_t i = 0; i < cap; ++i)
    stack[i] = LRU_EMPTY;
  uint32_t faults = 0;
  for (size_t i = 0; i < len; ++i) {
    size_t pos = cap;
    for (size_t f = 0; f < cap; ++f) {
      if (stack[f] == stream[i]) {
        pos = f;
        break;
      }
    }
    if (pos == cap) {
      faults += 1u;
      pos = cap - 1u;
    }
    for (size_t f = pos; f > 0u; --f)
      stack[f] = stack[f - 1u];
    stack[0] = stream[i];
  }
  return faults;
}

uint32_t lru_dlist_move_front(const uint32_t *stream, size_t len, size_t cap) {
  struct lru_dnode nodes[LRU_FRAMES];
  for (size_t i = 0; i < cap; ++i) {
    nodes[i].page = LRU_EMPTY;
    nodes[i].prev = i > 0u ? (uint32_t)(i - 1u) : LRU_EMPTY;
    nodes[i].next = i + 1u < cap ? (uint32_t)(i + 1u) : LRU_EMPTY;
  }
  uint32_t head = 0u;
  uint32_t tail = (uint32_t)(cap - 1u);
  uint32_t faults = 0;
  for (size_t i = 0; i < len; ++i) {
    uint32_t idx = head;
    while (idx != LRU_EMPTY && nodes[idx].page != stream[i])
      idx = nodes[idx].next;
    if (idx == LRU_EMPTY) {
      idx = tail;
      nodes[idx].page = stream[i];
      faults += 1u;
    }
    if (idx != head) {
      uint32_t p = nodes[idx].prev;
      uint32_t n = nodes[idx].next;
      if (p != LRU_EMPTY)
        nodes[p].next = n;
      if (n != LRU_EMPTY)
        nodes[n].prev = p;
      else
        tail = p;
      nodes[idx].prev = LRU_EMPTY;
      nodes[idx].next = head;
      nodes[head].prev = idx;
      head = idx;
    }
  }
  return faults;
}

uint32_t lru_mru_vs_lru_evict(const uint32_t *stream, size_t len, size_t cap) {
  uint32_t stack[LRU_FRAMES];
  size_t used = 0;
  uint32_t mru_faults = 0;
  for (size_t i = 0; i < len; ++i) {
    size_t pos = cap;
    for (size_t f = 0; f < used; ++f) {
      if (stack[f] == stream[i]) {
        pos = f;
        break;
      }
    }
    if (pos == cap) {
      mru_faults += 1u;
      if (used < cap)
        pos = used++;
      else
        pos = 0u;
    }
    for (size_t f = pos; f > 0u; --f)
      stack[f] = stack[f - 1u];
    stack[0] = stream[i];
  }
  return mru_faults;
}

uint32_t lru_soa_hit_update(uint32_t *pages, uint32_t *stamps, size_t cap,
                            uint32_t page, uint32_t clock) {
  for (size_t f = 0; f < cap; ++f) {
    if (pages[f] == page) {
      stamps[f] = clock;
      return (uint32_t)f + 1u;
    }
  }
  return 0u;
}

uint32_t lru_aos_hit_update(struct lru_frame *frames, size_t cap, uint32_t page,
                            uint32_t clock) {
  for (size_t f = 0; f < cap; ++f) {
    if (frames[f].page == page) {
      frames[f].stamp = clock;
      return (uint32_t)f + 1u;
    }
  }
  return 0u;
}

uint32_t lru_two_level_hash_hit(const uint32_t *stream, size_t len,
                                size_t cap) {
  uint32_t pages[LRU_FRAMES];
  uint32_t stamps[LRU_FRAMES];
  uint32_t hpage[LRU_HASH_CAP];
  uint32_t hslot[LRU_HASH_CAP];
  for (size_t i = 0; i < cap; ++i) {
    pages[i] = LRU_EMPTY;
    stamps[i] = 0u;
  }
  for (size_t i = 0; i < LRU_HASH_CAP; ++i) {
    hpage[i] = LRU_EMPTY;
    hslot[i] = 0u;
  }
  uint32_t clock = 1u;
  uint32_t faults = 0;
  for (size_t i = 0; i < len; ++i) {
    uint32_t p = stream[i];
    uint32_t h = (p * 5u) & (LRU_HASH_CAP - 1u);
    if (hpage[h] == p) {
      stamps[hslot[h]] = clock++;
    } else {
      size_t victim = lru_counter_branchless_min(stamps, cap);
      if (pages[victim] != LRU_EMPTY) {
        uint32_t old_h = (pages[victim] * 5u) & (LRU_HASH_CAP - 1u);
        if (hpage[old_h] == pages[victim])
          hpage[old_h] = LRU_EMPTY;
      }
      pages[victim] = p;
      stamps[victim] = clock++;
      hpage[h] = p;
      hslot[h] = (uint32_t)victim;
      faults += 1u;
    }
  }
  return faults;
}

uint32_t lru_k2_backward_dist(const uint32_t *stream, size_t len, size_t cap) {
  uint32_t pages[LRU_FRAMES];
  uint32_t last1[LRU_FRAMES];
  uint32_t last2[LRU_FRAMES];
  for (size_t i = 0; i < cap; ++i) {
    pages[i] = LRU_EMPTY;
    last1[i] = 0u;
    last2[i] = 0u;
  }
  uint32_t faults = 0;
  for (size_t i = 0; i < len; ++i) {
    uint32_t t = (uint32_t)(i + 1u);
    size_t idx = cap;
    for (size_t f = 0; f < cap; ++f) {
      if (pages[f] == stream[i]) {
        idx = f;
        break;
      }
    }
    if (idx < cap) {
      last2[idx] = last1[idx];
      last1[idx] = t;
    } else {
      idx = lru_counter_branchless_min(last2, cap);
      pages[idx] = stream[i];
      last2[idx] = 0u;
      last1[idx] = t;
      faults += 1u;
    }
  }
  return faults;
}

uint32_t lru_counter_wrap_rescale(uint32_t *stamps, size_t cap,
                                  uint32_t threshold) {
  uint32_t sum = 0;
  uint32_t need = 0;
  for (size_t f = 0; f < cap; ++f)
    need |= (uint32_t)(stamps[f] >= threshold);
  if (need) {
    for (size_t f = 0; f < cap; ++f)
      stamps[f] >>= 1;
  }
  for (size_t f = 0; f < cap; ++f)
    sum += stamps[f];
  return sum;
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  uint32_t stream[LRU_STREAM];
  uint32_t soa_pages[LRU_FRAMES];
  uint32_t soa_stamps[LRU_FRAMES];
  struct lru_frame aos_frames[LRU_FRAMES];

  for (size_t i = 0; i < LRU_STREAM; ++i)
    stream[i] = (seed + (uint32_t)(i * 5u + (i % 7u))) % 12u;
  for (size_t i = 0; i < LRU_FRAMES; ++i) {
    soa_pages[i] = (seed + (uint32_t)i) % 12u;
    soa_stamps[i] = 10u + ((seed + (uint32_t)i * 3u) & 0x1fu);
    aos_frames[i].page = soa_pages[i];
    aos_frames[i].stamp = soa_stamps[i];
  }

  uint32_t acc = 0;
  acc += lru_counter_scan(stream, LRU_STREAM, 6u);
  acc += lru_counter_branchless_min(soa_stamps, LRU_FRAMES);
  acc += lru_matrix_aging(stream, LRU_STREAM);
  acc += lru_aging_shift_8bit(stream, LRU_STREAM, 6u);
  acc += lru_stack_array_move(stream, LRU_STREAM, 6u);
  acc += lru_dlist_move_front(stream, LRU_STREAM, 6u);
  acc += lru_mru_vs_lru_evict(stream, LRU_STREAM, 6u);
  acc += lru_soa_hit_update(soa_pages, soa_stamps, LRU_FRAMES, stream[0], 99u);
  acc += lru_aos_hit_update(aos_frames, LRU_FRAMES, stream[1], 99u);
  acc += lru_two_level_hash_hit(stream, LRU_STREAM, 6u);
  acc += lru_k2_backward_dist(stream, LRU_STREAM, 6u);
  acc += lru_counter_wrap_rescale(soa_stamps, LRU_FRAMES, 20u);

  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
