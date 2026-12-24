#include <stddef.h>
#include <stdint.h>

struct opt_stats {
  uint32_t faults;
  uint32_t hits;
  uint32_t evictions;
};

// Contrast: frame lookup, next-use scan vs reverse table, early-exit vs branchless victim selection, online vs precomputed vs bitset simulation.
size_t frame_find_linear(const uint32_t *frames, size_t cap, uint32_t page) {
  for (size_t i = 0; i < cap; ++i) {
    if (frames[i] == page)
      return i;
  }
  return cap;
}

size_t frame_find_pointer(const uint32_t *frames, size_t cap, uint32_t page) {
  const uint32_t *end = frames + cap;
  for (const uint32_t *p = frames; p != end; ++p) {
    if (*p == page)
      return (size_t)(p - frames);
  }
  return cap;
}

size_t frame_find_branchless(const uint32_t *frames, size_t cap,
                             uint32_t page) {
  size_t found = cap;
  for (size_t i = 0; i < cap; ++i) {
    size_t match = (size_t)(frames[i] == page);
    size_t mask = (size_t)0 - match;
    found = (found & ~mask) | (i & mask);
  }
  return found;
}

size_t next_use_scan_forward(const uint32_t *refs, size_t len, size_t pos,
                             uint32_t page) {
  for (size_t i = pos + 1u; i < len; ++i) {
    if (refs[i] == page)
      return i;
  }
  return len;
}

size_t next_use_scan_window(const uint32_t *refs, size_t len, size_t pos,
                            size_t window, uint32_t page) {
  size_t end = pos + 1u + window;
  if (end > len)
    end = len;
  for (size_t i = pos + 1u; i < end; ++i) {
    if (refs[i] == page)
      return i;
  }
  return len;
}

void build_next_use_reverse(const uint32_t *refs, size_t len, size_t page_cap,
                            size_t *last_seen, size_t *next_use) {
  for (size_t p = 0; p < page_cap; ++p)
    last_seen[p] = len;
  size_t i = len;
  while (i > 0u) {
    --i;
    uint32_t page = refs[i];
    next_use[i] = last_seen[page];
    last_seen[page] = i;
  }
}

size_t select_victim_scan(const uint32_t *frames, size_t cap,
                          const uint32_t *refs, size_t len, size_t pos) {
  size_t victim = 0;
  size_t farthest = 0;
  for (size_t f = 0; f < cap; ++f) {
    size_t next = next_use_scan_forward(refs, len, pos, frames[f]);
    if (next == len)
      return f;
    if (next > farthest) {
      farthest = next;
      victim = f;
    }
  }
  return victim;
}

size_t select_victim_table(const size_t *frame_next, size_t cap, size_t len) {
  size_t victim = 0;
  size_t farthest = frame_next[0];
  if (farthest == len)
    return 0;
  for (size_t f = 1u; f < cap; ++f) {
    if (frame_next[f] == len)
      return f;
    if (frame_next[f] > farthest) {
      farthest = frame_next[f];
      victim = f;
    }
  }
  return victim;
}

size_t select_victim_branchless(const size_t *frame_next, size_t cap) {
  size_t victim = 0;
  size_t farthest = frame_next[0];
  for (size_t f = 1u; f < cap; ++f) {
    size_t better = (size_t)(frame_next[f] > farthest);
    size_t mask = (size_t)0 - better;
    farthest = (farthest & ~mask) | (frame_next[f] & mask);
    victim = (victim & ~mask) | (f & mask);
  }
  return victim;
}

struct opt_stats opt_simulate_online(const uint32_t *refs, size_t len,
                                     size_t cap, uint32_t *frames) {
  struct opt_stats st = {0, 0, 0};
  size_t used = 0;
  for (size_t i = 0; i < len; ++i) {
    uint32_t page = refs[i];
    if (frame_find_linear(frames, used, page) < used) {
      ++st.hits;
      continue;
    }
    ++st.faults;
    if (used < cap) {
      frames[used++] = page;
    } else {
      size_t victim = select_victim_scan(frames, cap, refs, len, i);
      frames[victim] = page;
      ++st.evictions;
    }
  }
  return st;
}

struct opt_stats opt_simulate_precomputed(const uint32_t *refs, size_t len,
                                          size_t cap, const size_t *next_use,
                                          uint32_t *frames,
                                          size_t *frame_next) {
  struct opt_stats st = {0, 0, 0};
  size_t used = 0;
  for (size_t i = 0; i < len; ++i) {
    uint32_t page = refs[i];
    size_t idx = frame_find_pointer(frames, used, page);
    if (idx < used) {
      frame_next[idx] = next_use[i];
      ++st.hits;
      continue;
    }
    ++st.faults;
    if (used < cap) {
      frames[used] = page;
      frame_next[used] = next_use[i];
      ++used;
    } else {
      size_t victim = select_victim_table(frame_next, cap, len);
      frames[victim] = page;
      frame_next[victim] = next_use[i];
      ++st.evictions;
    }
  }
  return st;
}

struct opt_stats opt_simulate_bitset(const uint32_t *refs, size_t len,
                                     size_t cap, const size_t *next_use,
                                     uint32_t *frames, size_t *frame_next) {
  struct opt_stats st = {0, 0, 0};
  uint64_t resident = 0;
  size_t used = 0;
  for (size_t i = 0; i < len; ++i) {
    uint32_t page = refs[i];
    uint64_t bit = UINT64_C(1) << (page & 63u);
    if ((resident & bit) != 0u) {
      size_t idx = frame_find_branchless(frames, used, page);
      frame_next[idx] = next_use[i];
      ++st.hits;
      continue;
    }
    ++st.faults;
    if (used < cap) {
      frames[used] = page;
      frame_next[used] = next_use[i];
      ++used;
    } else {
      size_t victim = select_victim_branchless(frame_next, cap);
      resident &= ~(UINT64_C(1) << (frames[victim] & 63u));
      frames[victim] = page;
      frame_next[victim] = next_use[i];
      ++st.evictions;
    }
    resident |= bit;
  }
  return st;
}

int main(int argc, char **argv) {
  uint32_t refs[64];
  uint32_t frames[8];
  size_t last_seen[16];
  size_t next_use[64];
  size_t frame_next[8];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < 64u; ++i) {
    seed = seed * 1103515245u + 12345u;
    refs[i] = ((seed >> 16) + (uint32_t)i) & 15u;
  }
  build_next_use_reverse(refs, 64u, 16u, last_seen, next_use);

  struct opt_stats a = opt_simulate_online(refs, 64u, 6u, frames);
  struct opt_stats b =
      opt_simulate_precomputed(refs, 64u, 6u, next_use, frames, frame_next);
  struct opt_stats c =
      opt_simulate_bitset(refs, 64u, 6u, next_use, frames, frame_next);
  size_t win = next_use_scan_window(refs, 64u, 3u, 12u, refs[3]);

  uint32_t acc = a.faults + a.hits * 3u + a.evictions * 5u;
  acc += b.faults + b.hits * 7u + b.evictions * 11u;
  acc += c.faults + c.hits * 13u + c.evictions * 17u;
  acc += (uint32_t)win;
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
