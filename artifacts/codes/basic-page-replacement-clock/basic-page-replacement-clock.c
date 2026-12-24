#include <stddef.h>
#include <stdint.h>

#define CLK_EMPTY 0xffffffffu
#define CLK_FRAMES 8u
#define CLK_STREAM 48u

struct clock_frame {
  uint32_t page;
  uint8_t ref;
  uint8_t dirty;
};

// Contrast: modulo/mask/branch wrap, 2-bit counter, enhanced R/D two-pass vs min-score, hot/cold, bitset, SoA vs AoS, branchless clear.
uint32_t clock_basic_sweep(const uint32_t *stream, size_t len, size_t cap) {
  uint32_t pages[CLK_FRAMES];
  uint8_t ref[CLK_FRAMES];
  for (size_t i = 0; i < cap; ++i) {
    pages[i] = CLK_EMPTY;
    ref[i] = 0u;
  }
  size_t hand = 0;
  uint32_t faults = 0;
  for (size_t i = 0; i < len; ++i) {
    size_t hit = cap;
    for (size_t f = 0; f < cap; ++f) {
      if (pages[f] == stream[i]) {
        hit = f;
        break;
      }
    }
    if (hit < cap) {
      ref[hit] = 1u;
    } else {
      while (ref[hand] != 0u) {
        ref[hand] = 0u;
        hand = (hand + 1u) % cap;
      }
      pages[hand] = stream[i];
      ref[hand] = 1u;
      hand = (hand + 1u) % cap;
      faults += 1u;
    }
  }
  return faults;
}

uint32_t clock_mask_pow2(const uint32_t *stream, size_t len) {
  uint32_t pages[CLK_FRAMES];
  uint8_t ref[CLK_FRAMES];
  for (size_t i = 0; i < CLK_FRAMES; ++i) {
    pages[i] = CLK_EMPTY;
    ref[i] = 0u;
  }
  uint32_t hand = 0u;
  uint32_t faults = 0;
  for (size_t i = 0; i < len; ++i) {
    uint32_t hit = 0u;
    for (size_t f = 0; f < CLK_FRAMES; ++f) {
      if (pages[f] == stream[i]) {
        ref[f] = 1u;
        hit = 1u;
        break;
      }
    }
    if (!hit) {
      while (ref[hand] != 0u) {
        ref[hand] = 0u;
        hand = (hand + 1u) & (CLK_FRAMES - 1u);
      }
      pages[hand] = stream[i];
      ref[hand] = 1u;
      hand = (hand + 1u) & (CLK_FRAMES - 1u);
      faults += 1u;
    }
  }
  return faults;
}

uint32_t clock_branch_wrap(const uint32_t *stream, size_t len, size_t cap) {
  uint32_t pages[CLK_FRAMES];
  uint8_t ref[CLK_FRAMES];
  for (size_t i = 0; i < cap; ++i) {
    pages[i] = CLK_EMPTY;
    ref[i] = 0u;
  }
  size_t hand = 0;
  uint32_t faults = 0;
  for (size_t i = 0; i < len; ++i) {
    uint32_t hit = 0u;
    for (size_t f = 0; f < cap; ++f) {
      if (pages[f] == stream[i]) {
        ref[f] = 1u;
        hit = 1u;
        break;
      }
    }
    if (!hit) {
      while (ref[hand] != 0u) {
        ref[hand] = 0u;
        hand = (hand + 1u == cap) ? 0u : hand + 1u;
      }
      pages[hand] = stream[i];
      ref[hand] = 1u;
      hand = (hand + 1u == cap) ? 0u : hand + 1u;
      faults += 1u;
    }
  }
  return faults;
}

uint32_t clock_two_bit_ref(const uint32_t *stream, size_t len, size_t cap) {
  uint32_t pages[CLK_FRAMES];
  uint8_t cnt[CLK_FRAMES];
  for (size_t i = 0; i < cap; ++i) {
    pages[i] = CLK_EMPTY;
    cnt[i] = 0u;
  }
  size_t hand = 0;
  uint32_t faults = 0;
  for (size_t i = 0; i < len; ++i) {
    uint32_t hit = 0u;
    for (size_t f = 0; f < cap; ++f) {
      if (pages[f] == stream[i]) {
        cnt[f] = cnt[f] < 3u ? (uint8_t)(cnt[f] + 1u) : 3u;
        hit = 1u;
        break;
      }
    }
    if (!hit) {
      while (cnt[hand] != 0u) {
        cnt[hand] = (uint8_t)(cnt[hand] - 1u);
        hand = (hand + 1u) % cap;
      }
      pages[hand] = stream[i];
      cnt[hand] = 2u;
      hand = (hand + 1u) % cap;
      faults += 1u;
    }
  }
  return faults;
}

uint32_t clock_enhanced_rd_twopass(const uint32_t *stream,
                                   const uint8_t *writes, size_t len,
                                   size_t cap) {
  struct clock_frame frames[CLK_FRAMES];
  for (size_t i = 0; i < cap; ++i) {
    frames[i].page = CLK_EMPTY;
    frames[i].ref = 0u;
    frames[i].dirty = 0u;
  }
  size_t hand = 0;
  uint32_t faults = 0;
  for (size_t i = 0; i < len; ++i) {
    uint32_t hit = 0u;
    for (size_t f = 0; f < cap; ++f) {
      if (frames[f].page == stream[i]) {
        frames[f].ref = 1u;
        frames[f].dirty |= writes[i];
        hit = 1u;
        break;
      }
    }
    if (!hit) {
      size_t victim = cap;
      for (int pass = 0; pass < 2 && victim == cap; ++pass) {
        for (size_t s = 0; s < cap; ++s) {
          size_t idx = (hand + s) % cap;
          if (frames[idx].ref == 0u && frames[idx].dirty == 0u) {
            victim = idx;
            break;
          }
        }
        if (victim != cap)
          break;
        for (size_t s = 0; s < cap; ++s) {
          size_t idx = (hand + s) % cap;
          if (frames[idx].ref == 0u && frames[idx].dirty != 0u) {
            victim = idx;
            break;
          }
          frames[idx].ref = 0u;
        }
      }
      if (victim == cap)
        victim = hand;
      frames[victim].page = stream[i];
      frames[victim].ref = 1u;
      frames[victim].dirty = writes[i];
      hand = (victim + 1u) % cap;
      faults += 1u;
    }
  }
  return faults;
}

uint32_t clock_enhanced_score_min(const struct clock_frame *frames, size_t cap,
                                  size_t hand) {
  size_t best = hand;
  uint32_t best_score = 4u;
  for (size_t s = 0; s < cap; ++s) {
    size_t idx = (hand + s) % cap;
    uint32_t score = ((uint32_t)frames[idx].ref << 1) | frames[idx].dirty;
    if (score < best_score) {
      best_score = score;
      best = idx;
    }
  }
  return (uint32_t)best;
}

uint32_t clock_pro_cold_hot_split(const uint32_t *stream, size_t len,
                                  size_t cap) {
  uint32_t pages[CLK_FRAMES];
  uint8_t ref[CLK_FRAMES];
  uint8_t hot[CLK_FRAMES];
  for (size_t i = 0; i < cap; ++i) {
    pages[i] = CLK_EMPTY;
    ref[i] = 0u;
    hot[i] = 0u;
  }
  size_t hand = 0;
  uint32_t faults = 0;
  for (size_t i = 0; i < len; ++i) {
    uint32_t hit = 0u;
    for (size_t f = 0; f < cap; ++f) {
      if (pages[f] == stream[i]) {
        hot[f] |= ref[f];
        ref[f] = 1u;
        hit = 1u;
        break;
      }
    }
    if (!hit) {
      while (hot[hand] != 0u || ref[hand] != 0u) {
        if (hot[hand] != 0u)
          hot[hand] = 0u;
        else
          ref[hand] = 0u;
        hand = (hand + 1u) % cap;
      }
      pages[hand] = stream[i];
      ref[hand] = 1u;
      hand = (hand + 1u) % cap;
      faults += 1u;
    }
  }
  return faults;
}

uint32_t clock_bitset_ref_words(const uint32_t *stream, size_t len) {
  uint32_t pages[CLK_FRAMES];
  uint32_t ref_bits = 0u;
  for (size_t i = 0; i < CLK_FRAMES; ++i)
    pages[i] = CLK_EMPTY;
  uint32_t hand = 0u;
  uint32_t faults = 0;
  for (size_t i = 0; i < len; ++i) {
    uint32_t hit = 0u;
    for (uint32_t f = 0; f < CLK_FRAMES; ++f) {
      if (pages[f] == stream[i]) {
        ref_bits |= (1u << f);
        hit = 1u;
        break;
      }
    }
    if (!hit) {
      while ((ref_bits & (1u << hand)) != 0u) {
        ref_bits &= ~(1u << hand);
        hand = (hand + 1u) & (CLK_FRAMES - 1u);
      }
      pages[hand] = stream[i];
      ref_bits |= (1u << hand);
      hand = (hand + 1u) & (CLK_FRAMES - 1u);
      faults += 1u;
    }
  }
  return faults;
}

uint32_t clock_soa_sweep(uint32_t *pages, uint8_t *ref, size_t cap,
                         size_t *hand, uint32_t page) {
  size_t h = *hand;
  while (ref[h] != 0u) {
    ref[h] = 0u;
    h = (h + 1u) % cap;
  }
  pages[h] = page;
  ref[h] = 1u;
  *hand = (h + 1u) % cap;
  return (uint32_t)h;
}

uint32_t clock_aos_sweep(struct clock_frame *frames, size_t cap, size_t *hand,
                         uint32_t page) {
  size_t h = *hand;
  while (frames[h].ref != 0u) {
    frames[h].ref = 0u;
    h = (h + 1u) % cap;
  }
  frames[h].page = page;
  frames[h].ref = 1u;
  *hand = (h + 1u) % cap;
  return (uint32_t)h;
}

uint32_t clock_branchless_clear(uint8_t *ref, size_t cap, size_t hand,
                                uint32_t window) {
  uint32_t cleared = 0u;
  for (size_t s = 0; s < cap; ++s) {
    size_t idx = (hand + s) % cap;
    uint32_t in_win = (uint32_t)(s < window);
    uint8_t was_set = ref[idx];
    ref[idx] = (uint8_t)(was_set & (uint8_t)(in_win ^ 1u));
    cleared += (uint32_t)(was_set & in_win);
  }
  return cleared;
}

uint32_t clock_dirty_writeback_count(const uint32_t *stream,
                                     const uint8_t *writes, size_t len,
                                     size_t cap) {
  struct clock_frame frames[CLK_FRAMES];
  for (size_t i = 0; i < cap; ++i) {
    frames[i].page = CLK_EMPTY;
    frames[i].ref = 0u;
    frames[i].dirty = 0u;
  }
  size_t hand = 0;
  uint32_t writebacks = 0;
  for (size_t i = 0; i < len; ++i) {
    uint32_t hit = 0u;
    for (size_t f = 0; f < cap; ++f) {
      if (frames[f].page == stream[i]) {
        frames[f].ref = 1u;
        frames[f].dirty |= writes[i];
        hit = 1u;
        break;
      }
    }
    if (!hit) {
      while (frames[hand].ref != 0u) {
        frames[hand].ref = 0u;
        hand = (hand + 1u) % cap;
      }
      writebacks += frames[hand].dirty;
      frames[hand].page = stream[i];
      frames[hand].ref = 1u;
      frames[hand].dirty = writes[i];
      hand = (hand + 1u) % cap;
    }
  }
  return writebacks;
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  uint32_t stream[CLK_STREAM];
  uint8_t writes[CLK_STREAM];
  uint32_t soa_pages[CLK_FRAMES];
  uint8_t soa_ref[CLK_FRAMES];
  struct clock_frame aos_frames[CLK_FRAMES];

  for (size_t i = 0; i < CLK_STREAM; ++i) {
    stream[i] = (seed + (uint32_t)(i * 5u + (i >> 2) * 3u)) % 12u;
    writes[i] = (uint8_t)(((i + seed) % 4u) == 0u);
  }
  for (size_t i = 0; i < CLK_FRAMES; ++i) {
    soa_pages[i] = (seed + (uint32_t)i) % 12u;
    soa_ref[i] = (uint8_t)((i + seed) & 1u);
    aos_frames[i].page = soa_pages[i];
    aos_frames[i].ref = soa_ref[i];
    aos_frames[i].dirty = (uint8_t)(((i + seed) % 3u) == 0u);
  }
  soa_ref[CLK_FRAMES - 1u] = 0u;
  aos_frames[CLK_FRAMES - 1u].ref = 0u;

  size_t hand_a = seed % CLK_FRAMES;
  size_t hand_b = seed % CLK_FRAMES;
  uint32_t acc = 0;
  acc += clock_basic_sweep(stream, CLK_STREAM, 6u);
  acc += clock_mask_pow2(stream, CLK_STREAM);
  acc += clock_branch_wrap(stream, CLK_STREAM, 5u);
  acc += clock_two_bit_ref(stream, CLK_STREAM, 6u);
  acc += clock_enhanced_rd_twopass(stream, writes, CLK_STREAM, 6u);
  acc += clock_enhanced_score_min(aos_frames, CLK_FRAMES, hand_a);
  acc += clock_pro_cold_hot_split(stream, CLK_STREAM, 6u);
  acc += clock_bitset_ref_words(stream, CLK_STREAM);
  acc += clock_soa_sweep(soa_pages, soa_ref, CLK_FRAMES, &hand_a, stream[0]);
  acc += clock_aos_sweep(aos_frames, CLK_FRAMES, &hand_b, stream[1]);
  acc += clock_branchless_clear(soa_ref, CLK_FRAMES, hand_a,
                                2u + (seed & 3u));
  acc += clock_dirty_writeback_count(stream, writes, CLK_STREAM, 6u);

  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
