#include <stddef.h>
#include <stdint.h>

struct cnf_formula {
  uint32_t nvars;
  uint32_t nclauses;
  uint32_t pos[24];
  uint32_t neg[24];
};

// Variants contrast literal-array scans vs bitmask clauses, heuristics, and rec vs trail.
int32_t eval_clause_lits(const int8_t *lits, size_t len, const int8_t *assign) {
  uint32_t has_open = 0u;
  for (size_t i = 0; i < len; ++i) {
    int32_t lit = (int32_t)lits[i];
    size_t v = (size_t)(lit > 0 ? lit - 1 : -lit - 1);
    int32_t val = (int32_t)assign[v];
    if (val == 0) {
      has_open = 1u;
    } else if ((lit > 0 && val > 0) || (lit < 0 && val < 0)) {
      return 1;
    }
  }
  return has_open != 0u ? 0 : -1;
}

int32_t eval_clause_bitmask(uint32_t pos, uint32_t neg, uint32_t true_mask,
                            uint32_t false_mask) {
  if (((pos & true_mask) | (neg & false_mask)) != 0u)
    return 1;
  uint32_t open = (pos & ~false_mask) | (neg & ~true_mask);
  return open == 0u ? -1 : 0;
}

int32_t find_unit_clause_scan(const int8_t *lits, const uint16_t *off,
                              size_t nclauses, const int8_t *assign) {
  for (size_t c = 0; c < nclauses; ++c) {
    uint32_t sat = 0u;
    uint32_t open = 0u;
    int32_t unit_lit = 0;
    for (uint16_t i = off[c]; i < off[c + 1]; ++i) {
      int32_t lit = (int32_t)lits[i];
      size_t v = (size_t)(lit > 0 ? lit - 1 : -lit - 1);
      int32_t val = (int32_t)assign[v];
      if (val == 0) {
        ++open;
        unit_lit = lit;
      } else if ((lit > 0 && val > 0) || (lit < 0 && val < 0)) {
        sat = 1u;
        break;
      }
    }
    if (sat == 0u && open == 1u)
      return unit_lit;
  }
  return 0;
}

int32_t find_unit_clause_bitmask(const struct cnf_formula *f,
                                 uint32_t true_mask, uint32_t false_mask) {
  for (uint32_t c = 0; c < f->nclauses; ++c) {
    if (((f->pos[c] & true_mask) | (f->neg[c] & false_mask)) != 0u)
      continue;
    uint32_t open_pos = f->pos[c] & ~false_mask;
    uint32_t open_neg = f->neg[c] & ~true_mask;
    uint32_t total_open = open_pos | open_neg;
    if (total_open != 0u && (total_open & (total_open - 1u)) == 0u) {
      uint32_t v = 0u;
      while ((total_open & (1u << v)) == 0u)
        ++v;
      return open_pos != 0u ? (int32_t)(v + 1u) : -(int32_t)(v + 1u);
    }
  }
  return 0;
}

uint32_t unit_propagate_bitmask(const struct cnf_formula *f,
                                uint32_t *true_mask, uint32_t *false_mask) {
  uint32_t changed = 1u;
  while (changed != 0u) {
    changed = 0u;
    for (uint32_t c = 0; c < f->nclauses; ++c) {
      uint32_t pos = f->pos[c];
      uint32_t neg = f->neg[c];
      if (((pos & *true_mask) | (neg & *false_mask)) != 0u)
        continue;
      uint32_t open_pos = pos & ~(*false_mask);
      uint32_t open_neg = neg & ~(*true_mask);
      uint32_t open = open_pos | open_neg;
      if (open == 0u)
        return 0u;
      if ((open & (open - 1u)) == 0u) {
        if (open_pos != 0u)
          *true_mask |= open_pos;
        else
          *false_mask |= open_neg;
        changed = 1u;
      }
    }
  }
  return 1u;
}

int32_t find_pure_literal_scan(const struct cnf_formula *f, uint32_t true_mask,
                               uint32_t false_mask) {
  uint32_t seen_pos = 0u;
  uint32_t seen_neg = 0u;
  for (uint32_t c = 0; c < f->nclauses; ++c) {
    if (((f->pos[c] & true_mask) | (f->neg[c] & false_mask)) != 0u)
      continue;
    seen_pos |= f->pos[c] & ~false_mask;
    seen_neg |= f->neg[c] & ~true_mask;
  }
  uint32_t pure_pos = seen_pos & ~seen_neg;
  uint32_t pure_neg = seen_neg & ~seen_pos;
  uint32_t assigned = true_mask | false_mask;
  pure_pos &= ~assigned;
  pure_neg &= ~assigned;
  for (uint32_t v = 0; v < f->nvars; ++v) {
    if ((pure_pos & (1u << v)) != 0u)
      return (int32_t)(v + 1u);
    if ((pure_neg & (1u << v)) != 0u)
      return -(int32_t)(v + 1u);
  }
  return 0;
}

uint32_t choose_var_sequential(uint32_t nvars, uint32_t assigned_mask) {
  for (uint32_t v = 0; v < nvars; ++v) {
    if ((assigned_mask & (1u << v)) == 0u)
      return v;
  }
  return nvars;
}

uint32_t choose_var_moms_bitmask(const struct cnf_formula *f,
                                 uint32_t true_mask, uint32_t false_mask) {
  uint32_t min_len = f->nvars + 1u;
  uint32_t counts[16];
  for (uint32_t v = 0; v < f->nvars; ++v)
    counts[v] = 0u;
  for (uint32_t c = 0; c < f->nclauses; ++c) {
    if (((f->pos[c] & true_mask) | (f->neg[c] & false_mask)) != 0u)
      continue;
    uint32_t open = (f->pos[c] & ~false_mask) | (f->neg[c] & ~true_mask);
    uint32_t tmp = open, len = 0u;
    while (tmp != 0u) {
      tmp &= tmp - 1u;
      ++len;
    }
    if (len < min_len) {
      min_len = len;
      for (uint32_t v = 0; v < f->nvars; ++v)
        counts[v] = 0u;
    }
    if (len == min_len) {
      for (uint32_t v = 0; v < f->nvars; ++v) {
        if ((open & (1u << v)) != 0u)
          counts[v]++;
      }
    }
  }
  uint32_t best = choose_var_sequential(f->nvars, true_mask | false_mask);
  uint32_t best_cnt = 0u;
  for (uint32_t v = 0; v < f->nvars; ++v) {
    if (counts[v] > best_cnt) {
      best_cnt = counts[v];
      best = v;
    }
  }
  return best;
}

uint32_t dpll_solve_naive_rec(const struct cnf_formula *f, uint32_t true_mask,
                              uint32_t false_mask, uint32_t *model_out) {
  uint32_t all_sat = 1u;
  for (uint32_t c = 0; c < f->nclauses; ++c) {
    int32_t st = eval_clause_bitmask(f->pos[c], f->neg[c], true_mask, false_mask);
    if (st < 0)
      return 0u;
    if (st == 0)
      all_sat = 0u;
  }
  if (all_sat != 0u) {
    *model_out = true_mask;
    return 1u;
  }
  uint32_t v = choose_var_sequential(f->nvars, true_mask | false_mask);
  if (v >= f->nvars)
    return 0u;
  uint32_t bit = 1u << v;
  if (dpll_solve_naive_rec(f, true_mask | bit, false_mask, model_out) != 0u)
    return 1u;
  return dpll_solve_naive_rec(f, true_mask, false_mask | bit, model_out);
}

uint32_t dpll_solve_unit_rec(const struct cnf_formula *f, uint32_t true_mask,
                             uint32_t false_mask, uint32_t *model_out) {
  if (unit_propagate_bitmask(f, &true_mask, &false_mask) == 0u)
    return 0u;
  uint32_t all_sat = 1u;
  for (uint32_t c = 0; c < f->nclauses; ++c) {
    if (((f->pos[c] & true_mask) | (f->neg[c] & false_mask)) == 0u) {
      all_sat = 0u;
      break;
    }
  }
  if (all_sat != 0u) {
    *model_out = true_mask;
    return 1u;
  }
  uint32_t v = choose_var_sequential(f->nvars, true_mask | false_mask);
  if (v >= f->nvars)
    return 0u;
  uint32_t bit = 1u << v;
  if (dpll_solve_unit_rec(f, true_mask | bit, false_mask, model_out) != 0u)
    return 1u;
  return dpll_solve_unit_rec(f, true_mask, false_mask | bit, model_out);
}

uint32_t dpll_solve_full_rec(const struct cnf_formula *f, uint32_t true_mask,
                             uint32_t false_mask, uint32_t *model_out) {
  if (unit_propagate_bitmask(f, &true_mask, &false_mask) == 0u)
    return 0u;
  int32_t pure = find_pure_literal_scan(f, true_mask, false_mask);
  while (pure != 0) {
    uint32_t v = (uint32_t)(pure > 0 ? pure - 1 : -pure - 1);
    if (pure > 0)
      true_mask |= 1u << v;
    else
      false_mask |= 1u << v;
    pure = find_pure_literal_scan(f, true_mask, false_mask);
  }
  uint32_t all_sat = 1u;
  for (uint32_t c = 0; c < f->nclauses; ++c) {
    if (((f->pos[c] & true_mask) | (f->neg[c] & false_mask)) == 0u) {
      all_sat = 0u;
      break;
    }
  }
  if (all_sat != 0u) {
    *model_out = true_mask;
    return 1u;
  }
  uint32_t v = choose_var_moms_bitmask(f, true_mask, false_mask);
  if (v >= f->nvars)
    return 0u;
  uint32_t bit = 1u << v;
  if (dpll_solve_full_rec(f, true_mask | bit, false_mask, model_out) != 0u)
    return 1u;
  return dpll_solve_full_rec(f, true_mask, false_mask | bit, model_out);
}

uint32_t dpll_solve_iter_trail(const struct cnf_formula *f,
                               uint32_t *model_out) {
  uint32_t st_true[16], st_false[16], st_var[16], st_branch[16];
  size_t sp = 0;
  st_true[0] = 0u;
  st_false[0] = 0u;
  st_branch[0] = 0u;
  st_var[0] = f->nvars;
  for (;;) {
    uint32_t t = st_true[sp];
    uint32_t fl = st_false[sp];
    if (st_branch[sp] == 0u) {
      if (unit_propagate_bitmask(f, &t, &fl) == 0u) {
        if (sp == 0u)
          return 0u;
        --sp;
        continue;
      }
      uint32_t v = choose_var_moms_bitmask(f, t, fl);
      if (v >= f->nvars) {
        *model_out = t;
        return 1u;
      }
      st_true[sp] = t;
      st_false[sp] = fl;
      st_var[sp] = v;
      st_branch[sp] = 1u;
      if (sp + 1u < 16u) {
        ++sp;
        st_true[sp] = t | (1u << v);
        st_false[sp] = fl;
        st_branch[sp] = 0u;
      }
    } else if (st_branch[sp] == 1u) {
      uint32_t v = st_var[sp];
      st_branch[sp] = 2u;
      if (sp + 1u < 16u) {
        ++sp;
        st_true[sp] = t;
        st_false[sp] = fl | (1u << v);
        st_branch[sp] = 0u;
      }
    } else {
      if (sp == 0u)
        return 0u;
      --sp;
    }
  }
}

int main(int argc, char **argv) {
  struct cnf_formula f;
  f.nvars = 8u;
  f.nclauses = 14u;
  uint32_t seed = (uint32_t)argc * 19u + (uint32_t)(unsigned char)argv[0][0];
  int8_t lits[48];
  uint16_t off[15];
  size_t pos_idx = 0;
  for (uint32_t c = 0; c < f.nclauses; ++c) {
    off[c] = (uint16_t)pos_idx;
    f.pos[c] = 0u;
    f.neg[c] = 0u;
    for (uint32_t k = 0; k < 3u; ++k) {
      uint32_t v = (c * 3u + k + seed) % f.nvars;
      uint32_t is_neg = ((c + k * 2u + (seed >> k)) & 1u);
      if ((f.pos[c] | f.neg[c]) & (1u << v))
        continue;
      if (is_neg != 0u) {
        f.neg[c] |= 1u << v;
        lits[pos_idx++] = (int8_t)(-(int32_t)(v + 1u));
      } else {
        f.pos[c] |= 1u << v;
        lits[pos_idx++] = (int8_t)(v + 1u);
      }
    }
  }
  off[f.nclauses] = (uint16_t)pos_idx;
  int8_t assign[8] = {1, 0, -1, 0, 1, 0, 0, 0};
  uint32_t tm = 0x11u, fm = 0x04u;
  int32_t e1 = eval_clause_lits(lits, (size_t)off[1], assign);
  int32_t e2 = eval_clause_bitmask(f.pos[0], f.neg[0], tm, fm);
  int32_t u1 = find_unit_clause_scan(lits, off, f.nclauses, assign);
  int32_t u2 = find_unit_clause_bitmask(&f, tm, fm);
  int32_t p1 = find_pure_literal_scan(&f, 0u, 0u);
  uint32_t v1 = choose_var_sequential(f.nvars, tm | fm);
  uint32_t v2 = choose_var_moms_bitmask(&f, 0u, 0u);
  uint32_t m1 = 0u, m2 = 0u, m3 = 0u, m4 = 0u;
  uint32_t r1 = dpll_solve_naive_rec(&f, 0u, 0u, &m1);
  uint32_t r2 = dpll_solve_unit_rec(&f, 0u, 0u, &m2);
  uint32_t r3 = dpll_solve_full_rec(&f, 0u, 0u, &m3);
  uint32_t r4 = dpll_solve_iter_trail(&f, &m4);
  uint32_t pt = tm, pf = fm;
  uint32_t pr = unit_propagate_bitmask(&f, &pt, &pf);
  uint32_t acc = (uint32_t)(e1 + e2 + u1 + u2 + p1) + v1 + v2 + pr + pt + pf;
  acc ^= r1 + r2 + r3 + r4 + m1 + m2 + m3 + m4;
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
