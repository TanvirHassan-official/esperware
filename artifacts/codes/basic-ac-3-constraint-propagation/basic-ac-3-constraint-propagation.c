#include <stddef.h>
#include <stdint.h>

struct csp_arc {
  uint8_t src;
  uint8_t dst;
  uint8_t op;
};

// Variants contrast arc-revision lowering and AC-3 queue/worklist scheduling strategies.
uint32_t revise_arc_ineq(uint16_t *domains, uint8_t xi, uint8_t xj, uint8_t op) {
  uint16_t di = domains[xi];
  uint16_t dj = domains[xj];
  uint16_t keep = 0u;
  for (uint32_t a = 0; a < 12u; ++a) {
    if ((di & (1u << a)) == 0u)
      continue;
    uint32_t ok = 0u;
    for (uint32_t b = 0; b < 12u; ++b) {
      if ((dj & (1u << b)) == 0u)
        continue;
      if ((op == 0u && a != b) || (op == 1u && a < b) ||
          (op == 2u && a > b) || (op == 3u && a == b)) {
        ok = 1u;
        break;
      }
    }
    if (ok != 0u)
      keep |= (uint16_t)(1u << a);
  }
  uint32_t changed = keep != di ? 1u : 0u;
  domains[xi] = keep;
  return changed;
}

uint32_t revise_arc_bitmask_lt(uint16_t *domains, uint8_t xi, uint8_t xj) {
  uint16_t dj = domains[xj];
  if (dj == 0u) {
    uint32_t changed = domains[xi] != 0u ? 1u : 0u;
    domains[xi] = 0u;
    return changed;
  }
  uint32_t max_b = 11u;
  while (max_b > 0u && (dj & (1u << max_b)) == 0u)
    --max_b;
  uint16_t mask = max_b == 0u ? 0u : (uint16_t)((1u << max_b) - 1u);
  uint16_t next = (uint16_t)(domains[xi] & mask);
  uint32_t changed = next != domains[xi] ? 1u : 0u;
  domains[xi] = next;
  return changed;
}

uint32_t revise_arc_bitmask_gt(uint16_t *domains, uint8_t xi, uint8_t xj) {
  uint16_t dj = domains[xj];
  if (dj == 0u) {
    uint32_t changed = domains[xi] != 0u ? 1u : 0u;
    domains[xi] = 0u;
    return changed;
  }
  uint32_t min_b = 0u;
  while (min_b < 12u && (dj & (1u << min_b)) == 0u)
    ++min_b;
  uint16_t mask = min_b >= 11u ? 0u : (uint16_t)(~((1u << (min_b + 1u)) - 1u));
  uint16_t next = (uint16_t)(domains[xi] & mask);
  uint32_t changed = next != domains[xi] ? 1u : 0u;
  domains[xi] = next;
  return changed;
}

uint32_t revise_arc_table(uint16_t *domains, uint8_t xi, uint8_t xj,
                          const uint16_t *support) {
  uint16_t di = domains[xi];
  uint16_t dj = domains[xj];
  uint16_t keep = 0u;
  for (uint32_t a = 0; a < 12u; ++a) {
    if ((di & (1u << a)) != 0u && (support[a] & dj) != 0u)
      keep |= (uint16_t)(1u << a);
  }
  uint32_t changed = keep != di ? 1u : 0u;
  domains[xi] = keep;
  return changed;
}

uint32_t revise_arc_all_diff_pair(uint16_t *domains, uint8_t xi, uint8_t xj) {
  uint16_t dj = domains[xj];
  uint32_t is_single = dj != 0u && (dj & (uint16_t)(dj - 1u)) == 0u ? 1u : 0u;
  uint16_t clear = is_single != 0u ? dj : 0u;
  uint16_t next = (uint16_t)(domains[xi] & (uint16_t)(~clear));
  uint32_t changed = next != domains[xi] ? 1u : 0u;
  domains[xi] = next;
  return changed;
}

uint32_t ac3_fifo_queue(uint16_t *domains, const struct csp_arc *arcs,
                        size_t narcs) {
  size_t q[128];
  size_t head = 0, tail = 0;
  for (size_t i = 0; i < narcs; ++i)
    q[tail++] = i;
  uint32_t revs = 0u;
  while (head != tail) {
    size_t idx = q[head];
    head = (head + 1u) & 127u;
    struct csp_arc a = arcs[idx];
    ++revs;
    if (revise_arc_ineq(domains, a.src, a.dst, a.op) != 0u) {
      if (domains[a.src] == 0u)
        return revs;
      for (size_t k = 0; k < narcs; ++k) {
        if (arcs[k].dst == a.src && arcs[k].src != a.dst) {
          size_t next_tail = (tail + 1u) & 127u;
          if (next_tail != head) {
            q[tail] = k;
            tail = next_tail;
          }
        }
      }
    }
  }
  return revs;
}

uint32_t ac3_lifo_stack(uint16_t *domains, const struct csp_arc *arcs,
                        size_t narcs) {
  size_t st[128];
  size_t sp = 0;
  for (size_t i = 0; i < narcs; ++i)
    st[sp++] = i;
  uint32_t revs = 0u;
  while (sp > 0u) {
    struct csp_arc a = arcs[st[--sp]];
    ++revs;
    if (revise_arc_ineq(domains, a.src, a.dst, a.op) != 0u) {
      if (domains[a.src] == 0u)
        return revs;
      for (size_t k = 0; k < narcs; ++k) {
        if (arcs[k].dst == a.src && arcs[k].src != a.dst && sp < 128u)
          st[sp++] = k;
      }
    }
  }
  return revs;
}

uint32_t ac3_min_domain_priority(uint16_t *domains, const struct csp_arc *arcs,
                                 size_t narcs) {
  uint32_t pending = narcs < 32u ? ((1u << narcs) - 1u) : 0xffffffffu;
  uint32_t revs = 0u;
  while (pending != 0u) {
    size_t best_k = 0;
    uint32_t best_sz = 32u;
    for (size_t k = 0; k < narcs; ++k) {
      if ((pending & (1u << k)) == 0u)
        continue;
      uint16_t d = domains[arcs[k].dst];
      uint32_t sz = 0u;
      while (d != 0u) {
        d &= (uint16_t)(d - 1u);
        ++sz;
      }
      if (sz < best_sz) {
        best_sz = sz;
        best_k = k;
      }
    }
    pending &= ~(1u << best_k);
    struct csp_arc a = arcs[best_k];
    ++revs;
    if (revise_arc_ineq(domains, a.src, a.dst, a.op) != 0u) {
      if (domains[a.src] == 0u)
        return revs;
      for (size_t k = 0; k < narcs; ++k) {
        if (arcs[k].dst == a.src && arcs[k].src != a.dst)
          pending |= 1u << k;
      }
    }
  }
  return revs;
}

uint32_t ac3_fixpoint_sweep(uint16_t *domains, const struct csp_arc *arcs,
                            size_t narcs) {
  uint32_t revs = 0u;
  uint32_t changed = 1u;
  while (changed != 0u) {
    changed = 0u;
    for (size_t k = 0; k < narcs; ++k) {
      struct csp_arc a = arcs[k];
      ++revs;
      if (revise_arc_ineq(domains, a.src, a.dst, a.op) != 0u) {
        if (domains[a.src] == 0u)
          return revs;
        changed = 1u;
      }
    }
  }
  return revs;
}

uint32_t ac3_bitset_worklist(uint16_t *domains, const struct csp_arc *arcs,
                             size_t narcs) {
  uint32_t work = narcs < 32u ? ((1u << narcs) - 1u) : 0xffffffffu;
  uint32_t revs = 0u;
  while (work != 0u) {
    uint32_t bit = work & (uint32_t)(0u - work);
    work ^= bit;
    size_t idx = 0;
    while (idx < narcs && (1u << idx) != bit)
      ++idx;
    struct csp_arc a = arcs[idx];
    ++revs;
    if (revise_arc_ineq(domains, a.src, a.dst, a.op) != 0u) {
      if (domains[a.src] == 0u)
        return revs;
      for (size_t k = 0; k < narcs; ++k) {
        if (arcs[k].dst == a.src && arcs[k].src != a.dst)
          work |= 1u << k;
      }
    }
  }
  return revs;
}

uint32_t ac3_forward_check_step(uint16_t *domains, const struct csp_arc *arcs,
                                size_t narcs, uint8_t var, uint16_t val_bit) {
  domains[var] = (uint16_t)(domains[var] & val_bit);
  if (domains[var] == 0u)
    return 0u;
  for (size_t k = 0; k < narcs; ++k) {
    if (arcs[k].dst == var) {
      revise_arc_ineq(domains, arcs[k].src, arcs[k].dst, arcs[k].op);
      if (domains[arcs[k].src] == 0u)
        return 0u;
    }
  }
  return 1u;
}

uint32_t count_domain_bits_total(const uint16_t *domains, size_t nvars) {
  uint32_t total = 0u;
  for (size_t i = 0; i < nvars; ++i) {
    uint16_t d = domains[i];
    while (d != 0u) {
      d &= (uint16_t)(d - 1u);
      ++total;
    }
  }
  return total;
}

int main(int argc, char **argv) {
  const size_t nvars = 8;
  uint32_t seed = (uint32_t)argc * 11u + (uint32_t)(unsigned char)argv[0][0];
  struct csp_arc arcs[20];
  size_t narcs = 0;
  for (uint8_t i = 0; i + 1u < (uint8_t)nvars; ++i) {
    uint8_t op = (uint8_t)((i + seed) % 3u);
    arcs[narcs].src = i;
    arcs[narcs].dst = (uint8_t)(i + 1u);
    arcs[narcs].op = op;
    ++narcs;
    arcs[narcs].src = (uint8_t)(i + 1u);
    arcs[narcs].dst = i;
    arcs[narcs].op = op == 1u ? 2u : (op == 2u ? 1u : 0u);
    ++narcs;
  }
  for (uint8_t i = 0; i < 6u; ++i) {
    arcs[narcs].src = i;
    arcs[narcs].dst = (uint8_t)((i + 2u) % nvars);
    arcs[narcs].op = 0u;
    ++narcs;
  }
  uint16_t base[8], d1[8], d2[8], d3[8], d4[8], d5[8], d6[8];
  uint16_t support[12];
  for (size_t i = 0; i < 12u; ++i)
    support[i] = (uint16_t)(0x0fffu & ~(1u << i));
  for (size_t i = 0; i < nvars; ++i) {
    base[i] = (uint16_t)(0x01ffu | (1u << ((i + seed) % 12u)));
    d1[i] = base[i];
    d2[i] = base[i];
    d3[i] = base[i];
    d4[i] = base[i];
    d5[i] = base[i];
    d6[i] = base[i];
  }
  uint32_t r1 = ac3_fifo_queue(d1, arcs, narcs);
  uint32_t r2 = ac3_lifo_stack(d2, arcs, narcs);
  uint32_t r3 = ac3_min_domain_priority(d3, arcs, narcs);
  uint32_t r4 = ac3_fixpoint_sweep(d4, arcs, narcs);
  uint32_t r5 = ac3_bitset_worklist(d5, arcs, narcs);
  uint32_t fc = ac3_forward_check_step(d6, arcs, narcs, 0u, (uint16_t)(1u << (seed % 6u)));
  uint32_t blt = revise_arc_bitmask_lt(d6, 1u, 2u);
  uint32_t bgt = revise_arc_bitmask_gt(d6, 3u, 4u);
  uint32_t tbl = revise_arc_table(d6, 5u, 6u, support);
  uint32_t adf = revise_arc_all_diff_pair(d6, 6u, 0u);
  uint32_t t1 = count_domain_bits_total(d1, nvars);
  uint32_t t2 = count_domain_bits_total(d2, nvars);
  uint32_t t3 = count_domain_bits_total(d3, nvars);
  uint32_t t4 = count_domain_bits_total(d4, nvars);
  uint32_t t5 = count_domain_bits_total(d5, nvars);
  uint32_t t6 = count_domain_bits_total(d6, nvars);
  uint32_t acc = r1 + r2 + r3 + r4 + r5 + fc + blt + bgt + tbl + adf;
  acc ^= t1 + t2 + t3 + t4 + t5 + t6;
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
