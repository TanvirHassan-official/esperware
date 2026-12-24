#include <stddef.h>
#include <stdint.h>

#define MC_NIL 0xffffffffu
#define MC_CAP 48u

struct mc_obj {
  uint32_t child_a;
  uint32_t child_b;
  uint32_t payload;
  uint8_t mark;
};

struct mc_break_entry {
  uint32_t old_start;
  uint32_t new_start;
  uint32_t length;
};

// Contrast: stack mark, prefix/bitset fwd, AoS/SoA ref update, sliding/branchless/two-finger compact, break-table lookup.
uint32_t mc_mark_stack(struct mc_obj *heap, size_t count, uint32_t root) {
  uint32_t stack[MC_CAP];
  size_t top = 0;
  uint32_t live = 0;
  if (root < count)
    stack[top++] = root;
  while (top > 0) {
    uint32_t idx = stack[--top];
    if (idx >= count || heap[idx].mark != 0)
      continue;
    heap[idx].mark = 1u;
    live += 1u;
    if (heap[idx].child_a < count && top < MC_CAP)
      stack[top++] = heap[idx].child_a;
    if (heap[idx].child_b < count && top < MC_CAP)
      stack[top++] = heap[idx].child_b;
  }
  return live;
}

size_t mc_compute_fwd_sliding(const struct mc_obj *heap, size_t count,
                              uint32_t *fwd) {
  size_t dst = 0;
  for (size_t i = 0; i < count; ++i) {
    if (heap[i].mark != 0)
      fwd[i] = (uint32_t)(dst++);
    else
      fwd[i] = MC_NIL;
  }
  return dst;
}

size_t mc_compute_fwd_word_scan(uint64_t mark_bits, size_t count,
                                uint32_t *fwd) {
  size_t dst = 0;
  for (size_t i = 0; i < count; ++i) {
    uint32_t live = (uint32_t)((mark_bits >> i) & 1ull);
    fwd[i] = live ? (uint32_t)dst : MC_NIL;
    dst += live;
  }
  return dst;
}

uint32_t mc_update_refs_index(struct mc_obj *heap, size_t count,
                              const uint32_t *fwd) {
  uint32_t updated = 0;
  for (size_t i = 0; i < count; ++i) {
    if (heap[i].mark == 0)
      continue;
    uint32_t a = heap[i].child_a;
    uint32_t b = heap[i].child_b;
    heap[i].child_a = a < count ? fwd[a] : MC_NIL;
    heap[i].child_b = b < count ? fwd[b] : MC_NIL;
    updated += (uint32_t)(heap[i].child_a != MC_NIL) +
               (uint32_t)(heap[i].child_b != MC_NIL);
  }
  return updated;
}

uint32_t mc_update_refs_soa(uint32_t *child_a, uint32_t *child_b,
                            const uint8_t *marks, size_t count,
                            const uint32_t *fwd) {
  uint32_t sum = 0;
  for (size_t i = 0; i < count; ++i) {
    if (marks[i] == 0)
      continue;
    child_a[i] = child_a[i] < count ? fwd[child_a[i]] : MC_NIL;
    child_b[i] = child_b[i] < count ? fwd[child_b[i]] : MC_NIL;
    sum += (child_a[i] == MC_NIL ? 0u : child_a[i]);
  }
  return sum;
}

size_t mc_slide_objects_aos(struct mc_obj *heap, size_t count,
                            const uint32_t *fwd) {
  size_t live = 0;
  for (size_t i = 0; i < count; ++i) {
    if (heap[i].mark != 0 && fwd[i] != MC_NIL) {
      struct mc_obj tmp = heap[i];
      tmp.mark = 0;
      heap[fwd[i]] = tmp;
      live += 1u;
    }
  }
  return live;
}

size_t mc_slide_branchless_copy(uint32_t *payloads, const uint8_t *marks,
                                size_t count) {
  size_t dst = 0;
  for (size_t i = 0; i < count; ++i) {
    uint32_t live = (uint32_t)(marks[i] != 0);
    payloads[dst] = live ? payloads[i] : payloads[dst];
    dst += live;
  }
  return dst;
}

size_t mc_two_finger_plan(const uint8_t *marks, size_t count, uint32_t *fwd) {
  size_t free_i = 0;
  size_t scan_i = count;
  for (size_t i = 0; i < count; ++i)
    fwd[i] = marks[i] ? (uint32_t)i : MC_NIL;
  while (free_i < scan_i) {
    while (free_i < scan_i && marks[free_i] != 0)
      free_i += 1u;
    while (free_i < scan_i && marks[scan_i - 1u] == 0)
      scan_i -= 1u;
    if (free_i < scan_i) {
      size_t src = scan_i - 1u;
      fwd[src] = (uint32_t)free_i;
      free_i += 1u;
      scan_i -= 1u;
    }
  }
  return free_i;
}

uint32_t mc_two_finger_execute(struct mc_obj *heap, size_t count,
                               const uint32_t *fwd) {
  uint32_t moved = 0;
  for (size_t i = count; i > 0; --i) {
    size_t idx = i - 1u;
    if (heap[idx].mark != 0 && fwd[idx] < idx) {
      heap[fwd[idx]] = heap[idx];
      heap[fwd[idx]].mark = 0;
      heap[idx].mark = 0;
      moved += 1u;
    }
  }
  return moved;
}

size_t mc_break_table_build(const uint8_t *marks, size_t count,
                            struct mc_break_entry *table, size_t cap) {
  size_t entries = 0;
  size_t new_pos = 0;
  size_t i = 0;
  while (i < count && entries < cap) {
    while (i < count && marks[i] == 0)
      i += 1u;
    size_t start = i;
    while (i < count && marks[i] != 0)
      i += 1u;
    if (i > start) {
      uint32_t len = (uint32_t)(i - start);
      table[entries].old_start = (uint32_t)start;
      table[entries].new_start = (uint32_t)new_pos;
      table[entries].length = len;
      new_pos += len;
      entries += 1u;
    }
  }
  return entries;
}

uint32_t mc_break_table_lookup(const struct mc_break_entry *table,
                               size_t entries, uint32_t old_idx) {
  size_t lo = 0;
  size_t hi = entries;
  while (lo < hi) {
    size_t mid = lo + (hi - lo) / 2u;
    uint32_t s = table[mid].old_start;
    if (old_idx < s)
      hi = mid;
    else if (old_idx >= s + table[mid].length)
      lo = mid + 1u;
    else
      return table[mid].new_start + (old_idx - s);
  }
  return MC_NIL;
}

uint32_t mc_compact_checksum(const struct mc_obj *heap, size_t live_count) {
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < live_count; ++i) {
    h ^= heap[i].payload;
    h *= 16777619u;
  }
  return h;
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  struct mc_obj heap_a[MC_CAP], heap_b[MC_CAP];
  uint32_t fwd_a[MC_CAP], fwd_b[MC_CAP], fwd_c[MC_CAP];
  uint32_t soa_a[MC_CAP], soa_b[MC_CAP], payloads[MC_CAP];
  uint8_t marks[MC_CAP];
  struct mc_break_entry btab[MC_CAP];
  uint64_t mark_bits = 0ull;

  for (size_t i = 0; i < MC_CAP; ++i) {
    uint32_t a = (uint32_t)((i * 2u + 1u + (seed & 1u)) % MC_CAP);
    uint32_t b = (uint32_t)((i * 3u + 2u + (seed & 3u)) % MC_CAP);
    struct mc_obj o = {a, b, (uint32_t)(i * 7u + seed), 0u};
    heap_a[i] = o;
    heap_b[i] = o;
    soa_a[i] = a;
    soa_b[i] = b;
    payloads[i] = o.payload;
    marks[i] = (uint8_t)(((i + seed) % 3u) != 0u);
    heap_b[i].mark = marks[i];
    if (marks[i])
      mark_bits |= (1ull << i);
  }

  uint32_t acc = 0;
  acc += mc_mark_stack(heap_a, MC_CAP, seed % MC_CAP);
  size_t live_a = mc_compute_fwd_sliding(heap_a, MC_CAP, fwd_a);
  acc += (uint32_t)mc_compute_fwd_word_scan(mark_bits, MC_CAP, fwd_b);
  acc += mc_update_refs_index(heap_a, MC_CAP, fwd_a);
  acc += mc_update_refs_soa(soa_a, soa_b, marks, MC_CAP, fwd_b);
  acc += (uint32_t)mc_slide_objects_aos(heap_a, MC_CAP, fwd_a);
  acc += (uint32_t)mc_slide_branchless_copy(payloads, marks, MC_CAP);
  acc += (uint32_t)mc_two_finger_plan(marks, MC_CAP, fwd_c);
  acc += mc_two_finger_execute(heap_b, MC_CAP, fwd_c);
  size_t b_len = mc_break_table_build(marks, MC_CAP, btab, MC_CAP);
  acc += (uint32_t)b_len;
  uint32_t reloc = mc_break_table_lookup(btab, b_len, (seed + 5u) % MC_CAP);
  acc += (reloc == MC_NIL ? 0u : reloc + 1u);
  acc += mc_compact_checksum(heap_a, live_a);

  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
