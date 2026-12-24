#include <stddef.h>
#include <stdint.h>

#define FIFO_EMPTY 0xffffffffu
#define FIFO_FRAMES 8u
#define FIFO_STREAM 48u
#define FIFO_PAGES 32u

struct fifo_qnode {
  uint32_t page;
  uint32_t next;
};

// Contrast: ring modulo/mask/branch wrap, shift array, branch vs branchless vs bitset vs ptr hit, timestamp, dirty, Belady, linked queue.
uint32_t fifo_ring_index(const uint32_t *stream, size_t len, size_t cap) {
  uint32_t frames[16];
  for (size_t i = 0; i < cap; ++i)
    frames[i] = FIFO_EMPTY;
  size_t head = 0;
  uint32_t faults = 0;
  for (size_t i = 0; i < len; ++i) {
    uint32_t hit = 0;
    for (size_t f = 0; f < cap; ++f) {
      if (frames[f] == stream[i]) {
        hit = 1u;
        break;
      }
    }
    if (!hit) {
      frames[head] = stream[i];
      head = (head + 1u) % cap;
      faults += 1u;
    }
  }
  return faults;
}

uint32_t fifo_ring_mask_pow2(const uint32_t *stream, size_t len) {
  uint32_t frames[FIFO_FRAMES];
  for (size_t i = 0; i < FIFO_FRAMES; ++i)
    frames[i] = FIFO_EMPTY;
  uint32_t head = 0;
  uint32_t faults = 0;
  for (size_t i = 0; i < len; ++i) {
    uint32_t hit = 0;
    for (size_t f = 0; f < FIFO_FRAMES; ++f)
      hit |= (uint32_t)(frames[f] == stream[i]);
    if (!hit) {
      frames[head] = stream[i];
      head = (head + 1u) & (FIFO_FRAMES - 1u);
      faults += 1u;
    }
  }
  return faults;
}

uint32_t fifo_ring_wrap_branch(const uint32_t *stream, size_t len, size_t cap) {
  uint32_t frames[16];
  for (size_t i = 0; i < cap; ++i)
    frames[i] = FIFO_EMPTY;
  size_t head = 0;
  uint32_t faults = 0;
  for (size_t i = 0; i < len; ++i) {
    uint32_t hit = 0;
    for (size_t f = 0; f < cap; ++f) {
      if (frames[f] == stream[i]) {
        hit = 1u;
        break;
      }
    }
    if (!hit) {
      frames[head] = stream[i];
      head += 1u;
      if (head == cap)
        head = 0u;
      faults += 1u;
    }
  }
  return faults;
}

uint32_t fifo_shift_array(const uint32_t *stream, size_t len, size_t cap) {
  uint32_t frames[16];
  for (size_t i = 0; i < cap; ++i)
    frames[i] = FIFO_EMPTY;
  uint32_t faults = 0;
  for (size_t i = 0; i < len; ++i) {
    uint32_t hit = 0;
    for (size_t f = 0; f < cap; ++f) {
      if (frames[f] == stream[i]) {
        hit = 1u;
        break;
      }
    }
    if (!hit) {
      for (size_t f = 1; f < cap; ++f)
        frames[f - 1u] = frames[f];
      frames[cap - 1u] = stream[i];
      faults += 1u;
    }
  }
  return faults;
}

uint32_t fifo_hit_scan_branch(const uint32_t *frames, size_t cap,
                              uint32_t page) {
  for (size_t f = 0; f < cap; ++f) {
    if (frames[f] == page)
      return 1u;
  }
  return 0u;
}

uint32_t fifo_hit_scan_branchless(const uint32_t *frames, size_t cap,
                                  uint32_t page) {
  uint32_t hit = 0;
  for (size_t f = 0; f < cap; ++f)
    hit |= (uint32_t)(frames[f] == page);
  return hit;
}

uint32_t fifo_pointer_walk_hit(const uint32_t *frames, size_t cap,
                               uint32_t page) {
  const uint32_t *end = frames + cap;
  for (const uint32_t *p = frames; p != end; ++p) {
    if (*p == page)
      return (uint32_t)(p - frames) + 1u;
  }
  return 0u;
}

uint32_t fifo_hit_lookup_table(const uint32_t *stream, size_t len, size_t cap) {
  uint32_t frames[16];
  uint32_t present = 0u;
  for (size_t i = 0; i < cap; ++i)
    frames[i] = FIFO_EMPTY;
  size_t head = 0;
  uint32_t faults = 0;
  for (size_t i = 0; i < len; ++i) {
    uint32_t p = stream[i] & (FIFO_PAGES - 1u);
    if ((present & (1u << p)) == 0u) {
      if (frames[head] != FIFO_EMPTY)
        present &= ~(1u << frames[head]);
      frames[head] = p;
      present |= (1u << p);
      head = (head + 1u) % cap;
      faults += 1u;
    }
  }
  return faults;
}

uint32_t fifo_timestamp_oldest(const uint32_t *stream, size_t len, size_t cap) {
  uint32_t frames[16];
  uint32_t arrived[16];
  for (size_t i = 0; i < cap; ++i) {
    frames[i] = FIFO_EMPTY;
    arrived[i] = 0u;
  }
  uint32_t clock = 1u;
  uint32_t faults = 0;
  for (size_t i = 0; i < len; ++i) {
    if (!fifo_hit_scan_branch(frames, cap, stream[i])) {
      size_t victim = 0;
      for (size_t f = 1; f < cap; ++f) {
        if (arrived[f] < arrived[victim])
          victim = f;
      }
      frames[victim] = stream[i];
      arrived[victim] = clock++;
      faults += 1u;
    }
  }
  return faults;
}

uint32_t fifo_second_pass_dirty(const uint32_t *stream, const uint8_t *writes,
                                size_t len, size_t cap) {
  uint32_t frames[16];
  uint8_t dirty[16];
  for (size_t i = 0; i < cap; ++i) {
    frames[i] = FIFO_EMPTY;
    dirty[i] = 0u;
  }
  size_t head = 0;
  uint32_t writebacks = 0;
  for (size_t i = 0; i < len; ++i) {
    size_t hit_idx = cap;
    for (size_t f = 0; f < cap; ++f) {
      if (frames[f] == stream[i]) {
        hit_idx = f;
        break;
      }
    }
    if (hit_idx < cap) {
      dirty[hit_idx] |= writes[i];
    } else {
      writebacks += dirty[head];
      frames[head] = stream[i];
      dirty[head] = writes[i];
      head = (head + 1u) % cap;
    }
  }
  return writebacks;
}

uint32_t fifo_belady_compare(const uint32_t *stream, size_t len, size_t cap_a,
                             size_t cap_b) {
  uint32_t fa = fifo_ring_index(stream, len, cap_a);
  uint32_t fb = fifo_ring_index(stream, len, cap_b);
  return fa >= fb ? fa - fb : fb - fa;
}

uint32_t fifo_queue_node_array(const uint32_t *stream, size_t len, size_t cap) {
  struct fifo_qnode pool[16];
  for (size_t i = 0; i < cap; ++i) {
    pool[i].page = FIFO_EMPTY;
    pool[i].next = (i + 1u < cap) ? (uint32_t)(i + 1u) : FIFO_EMPTY;
  }
  uint32_t head = 0u;
  uint32_t tail = (uint32_t)(cap - 1u);
  uint32_t faults = 0;
  for (size_t i = 0; i < len; ++i) {
    uint32_t hit = 0;
    uint32_t cur = head;
    while (cur != FIFO_EMPTY) {
      if (pool[cur].page == stream[i]) {
        hit = 1u;
        break;
      }
      cur = pool[cur].next;
    }
    if (!hit) {
      uint32_t victim = head;
      head = pool[victim].next;
      pool[victim].page = stream[i];
      pool[victim].next = FIFO_EMPTY;
      pool[tail].next = victim;
      tail = victim;
      faults += 1u;
    }
  }
  return faults;
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  uint32_t stream[FIFO_STREAM];
  uint8_t writes[FIFO_STREAM];
  uint32_t sample[FIFO_FRAMES];

  for (size_t i = 0; i < FIFO_STREAM; ++i) {
    stream[i] = (seed + (uint32_t)(i * 7u + (i >> 2) * 3u)) % 12u;
    writes[i] = (uint8_t)(((i + seed) % 5u) == 0u);
  }
  for (size_t i = 0; i < FIFO_FRAMES; ++i)
    sample[i] = (seed + (uint32_t)i * 2u) % 12u;

  uint32_t acc = 0;
  acc += fifo_ring_index(stream, FIFO_STREAM, 6u);
  acc += fifo_ring_mask_pow2(stream, FIFO_STREAM);
  acc += fifo_ring_wrap_branch(stream, FIFO_STREAM, 5u);
  acc += fifo_shift_array(stream, FIFO_STREAM, 6u);
  acc += fifo_hit_scan_branch(sample, FIFO_FRAMES, stream[0]);
  acc += fifo_hit_scan_branchless(sample, FIFO_FRAMES, stream[1]);
  acc += fifo_pointer_walk_hit(sample, FIFO_FRAMES, stream[2]);
  acc += fifo_hit_lookup_table(stream, FIFO_STREAM, 6u);
  acc += fifo_timestamp_oldest(stream, FIFO_STREAM, 6u);
  acc += fifo_second_pass_dirty(stream, writes, FIFO_STREAM, 6u);
  acc += fifo_belady_compare(stream, FIFO_STREAM, 3u, 4u);
  acc += fifo_queue_node_array(stream, FIFO_STREAM, 6u);

  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
