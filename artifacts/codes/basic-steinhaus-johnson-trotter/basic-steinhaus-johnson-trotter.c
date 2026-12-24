#include <stddef.h>
#include <stdint.h>

typedef struct {
  uint32_t perm[8];
  int32_t dir[8];
  uint32_t n;
} SjtState;

// Steinhaus-Johnson-Trotter variants contrasting mobile search, direction encoding, and unranking.
static uint32_t hash_perm(const uint32_t *a, uint32_t n) {
  uint32_t h = 0;
  for (uint32_t i = 0; i < n; ++i)
    h = h * 19u + a[i];
  return h;
}

static void swap_u32(uint32_t *a, uint32_t *b) {
  uint32_t t = *a;
  *a = *b;
  *b = t;
}

static void swap_i32(int32_t *a, int32_t *b) {
  int32_t t = *a;
  *a = *b;
  *b = t;
}

uint32_t sjt_scan_largest_mobile(uint32_t n) {
  if (n == 0u || n > 8u)
    return 0u;
  uint32_t p[8];
  int32_t d[8];
  for (uint32_t i = 0; i < n; ++i) {
    p[i] = i + 1u;
    d[i] = -1;
  }
  uint32_t acc = hash_perm(p, n);
  for (;;) {
    uint32_t best_val = 0u;
    uint32_t best_idx = n;
    for (uint32_t i = 0; i < n; ++i) {
      if (d[i] < 0 && i > 0u && p[i] > p[i - 1u] && p[i] > best_val) {
        best_val = p[i];
        best_idx = i;
      } else if (d[i] > 0 && i + 1u < n && p[i] > p[i + 1u] && p[i] > best_val) {
        best_val = p[i];
        best_idx = i;
      }
    }
    if (best_idx == n)
      break;
    uint32_t nb = d[best_idx] < 0 ? best_idx - 1u : best_idx + 1u;
    swap_u32(&p[best_idx], &p[nb]);
    swap_i32(&d[best_idx], &d[nb]);
    for (uint32_t i = 0; i < n; ++i) {
      if (p[i] > best_val)
        d[i] = -d[i];
    }
    acc ^= hash_perm(p, n);
  }
  return acc;
}

uint32_t sjt_branchless_mobile(uint32_t n) {
  if (n == 0u || n > 8u)
    return 0u;
  uint32_t p[8];
  uint32_t dir[8];
  for (uint32_t i = 0; i < n; ++i) {
    p[i] = i + 1u;
    dir[i] = 0u;
  }
  uint32_t acc = hash_perm(p, n);
  for (;;) {
    uint32_t best_val = 0u;
    uint32_t best_idx = n;
    for (uint32_t i = 0; i < n; ++i) {
      uint32_t can_left = (uint32_t)(dir[i] == 0u && i > 0u && p[i] > p[i - (i > 0u)]);
      uint32_t can_right =
          (uint32_t)(dir[i] == 1u && i + 1u < n && p[i] > p[i + (i + 1u < n)]);
      uint32_t ok = (can_left | can_right) & (uint32_t)(p[i] > best_val);
      uint32_t mask = 0u - ok;
      best_val = (p[i] & mask) | (best_val & ~mask);
      best_idx = (i & mask) | (best_idx & ~mask);
    }
    if (best_idx == n)
      break;
    uint32_t nb = dir[best_idx] == 0u ? best_idx - 1u : best_idx + 1u;
    swap_u32(&p[best_idx], &p[nb]);
    swap_u32(&dir[best_idx], &dir[nb]);
    for (uint32_t i = 0; i < n; ++i)
      dir[i] ^= (uint32_t)(p[i] > best_val);
    acc += hash_perm(p, n);
  }
  return acc;
}

uint32_t sjt_inv_pos_table(uint32_t n) {
  if (n == 0u || n > 8u)
    return 0u;
  uint32_t p[8];
  uint32_t pos[9];
  int32_t d[9];
  for (uint32_t i = 0; i < n; ++i) {
    uint32_t v = i + 1u;
    p[i] = v;
    pos[v] = i;
    d[v] = -1;
  }
  uint32_t acc = hash_perm(p, n);
  for (;;) {
    uint32_t v = n;
    uint32_t moved = 0u;
    while (v >= 1u) {
      uint32_t idx = pos[v];
      if ((d[v] < 0 && idx > 0u && p[idx - 1u] < v) ||
          (d[v] > 0 && idx + 1u < n && p[idx + 1u] < v)) {
        uint32_t nb = d[v] < 0 ? idx - 1u : idx + 1u;
        uint32_t other = p[nb];
        p[idx] = other;
        p[nb] = v;
        pos[v] = nb;
        pos[other] = idx;
        for (uint32_t w = v + 1u; w <= n; ++w)
          d[w] = -d[w];
        moved = 1u;
        break;
      }
      --v;
    }
    if (!moved)
      break;
    acc ^= hash_perm(p, n);
  }
  return acc;
}

uint32_t sjt_packed_dir(uint32_t n) {
  if (n == 0u || n > 8u)
    return 0u;
  uint32_t entry[8];
  for (uint32_t i = 0; i < n; ++i)
    entry[i] = (i + 1u) << 1u;
  uint32_t acc = 0;
  for (;;) {
    uint32_t best_val = 0u;
    uint32_t best_idx = n;
    for (uint32_t i = 0; i < n; ++i) {
      uint32_t v = entry[i] >> 1u;
      uint32_t right = entry[i] & 1u;
      if (!right && i > 0u && v > (entry[i - 1u] >> 1u) && v > best_val) {
        best_val = v;
        best_idx = i;
      } else if (right && i + 1u < n && v > (entry[i + 1u] >> 1u) && v > best_val) {
        best_val = v;
        best_idx = i;
      }
    }
    if (best_idx == n)
      break;
    uint32_t nb = (entry[best_idx] & 1u) ? best_idx + 1u : best_idx - 1u;
    swap_u32(&entry[best_idx], &entry[nb]);
    for (uint32_t i = 0; i < n; ++i) {
      if ((entry[i] >> 1u) > best_val)
        entry[i] ^= 1u;
    }
    uint32_t h = 0;
    for (uint32_t i = 0; i < n; ++i)
      h = h * 19u + (entry[i] >> 1u);
    acc += h;
  }
  return acc;
}

uint32_t sjt_even_odd_step(uint32_t n) {
  if (n == 0u || n > 8u)
    return 0u;
  uint32_t p[8];
  int32_t d[8];
  for (uint32_t i = 0; i < n; ++i) {
    p[i] = i + 1u;
    d[i] = (i == 0u) ? 0 : -1;
  }
  uint32_t acc = hash_perm(p, n);
  for (;;) {
    uint32_t best_val = 0u;
    uint32_t best_idx = n;
    for (uint32_t i = 0; i < n; ++i) {
      if (d[i] != 0 && p[i] > best_val) {
        best_val = p[i];
        best_idx = i;
      }
    }
    if (best_idx == n)
      break;
    int32_t step = d[best_idx];
    uint32_t nb = step < 0 ? best_idx - 1u : best_idx + 1u;
    swap_u32(&p[best_idx], &p[nb]);
    swap_i32(&d[best_idx], &d[nb]);
    if (nb == 0u || nb + 1u == n ||
        p[step < 0 ? nb - 1u : nb + 1u] > best_val)
      d[nb] = 0;
    for (uint32_t i = 0; i < n; ++i) {
      if (p[i] > best_val)
        d[i] = (i < nb) ? 1 : -1;
    }
    acc ^= hash_perm(p, n);
  }
  return acc;
}

static uint32_t sjt_step(SjtState *st) {
  uint32_t n = st->n;
  uint32_t best_val = 0u;
  uint32_t best_idx = n;
  for (uint32_t i = 0; i < n; ++i) {
    uint32_t v = st->perm[i];
    if (st->dir[i] < 0 && i > 0u && v > st->perm[i - 1u] && v > best_val) {
      best_val = v;
      best_idx = i;
    } else if (st->dir[i] > 0 && i + 1u < n && v > st->perm[i + 1u] && v > best_val) {
      best_val = v;
      best_idx = i;
    }
  }
  if (best_idx == n)
    return 0u;
  uint32_t nb = st->dir[best_idx] < 0 ? best_idx - 1u : best_idx + 1u;
  swap_u32(&st->perm[best_idx], &st->perm[nb]);
  swap_i32(&st->dir[best_idx], &st->dir[nb]);
  for (uint32_t i = 0; i < n; ++i) {
    if (st->perm[i] > best_val)
      st->dir[i] = -st->dir[i];
  }
  return 1u;
}

uint32_t sjt_stepper_struct(uint32_t n) {
  if (n == 0u || n > 8u)
    return 0u;
  SjtState st = {{0}, {0}, n};
  for (uint32_t i = 0; i < n; ++i) {
    st.perm[i] = i + 1u;
    st.dir[i] = -1;
  }
  uint32_t acc = hash_perm(st.perm, n);
  while (sjt_step(&st))
    acc += hash_perm(st.perm, n);
  return acc;
}

uint32_t sjt_track_swap_pos(uint32_t n) {
  if (n == 0u || n > 8u)
    return 0u;
  uint32_t p[8];
  int32_t d[8];
  for (uint32_t i = 0; i < n; ++i) {
    p[i] = i + 1u;
    d[i] = -1;
  }
  uint32_t acc = 0;
  for (;;) {
    uint32_t best_val = 0u;
    uint32_t best_idx = n;
    for (uint32_t i = 0; i < n; ++i) {
      if ((d[i] < 0 && i > 0u && p[i] > p[i - 1u]) ||
          (d[i] > 0 && i + 1u < n && p[i] > p[i + 1u])) {
        if (p[i] > best_val) {
          best_val = p[i];
          best_idx = i;
        }
      }
    }
    if (best_idx == n)
      break;
    uint32_t nb = d[best_idx] < 0 ? best_idx - 1u : best_idx + 1u;
    uint32_t left = best_idx < nb ? best_idx : nb;
    acc = acc * 13u + left + 1u;
    swap_u32(&p[best_idx], &p[nb]);
    swap_i32(&d[best_idx], &d[nb]);
    for (uint32_t i = 0; i < n; ++i) {
      if (p[i] > best_val)
        d[i] = -d[i];
    }
  }
  return acc;
}

uint32_t sjt_alternating_sign(uint32_t n) {
  if (n == 0u || n > 8u)
    return 0u;
  SjtState st = {{0}, {0}, n};
  for (uint32_t i = 0; i < n; ++i) {
    st.perm[i] = i + 1u;
    st.dir[i] = -1;
  }
  uint32_t sign = 0u;
  uint32_t acc = hash_perm(st.perm, n);
  while (sjt_step(&st)) {
    sign ^= 1u;
    uint32_t h = hash_perm(st.perm, n);
    acc = sign ? acc - h : acc + h;
  }
  return acc;
}

uint32_t sjt_bounded_k(uint32_t n, uint32_t limit) {
  if (n == 0u || n > 8u || limit == 0u)
    return 0u;
  SjtState st = {{0}, {0}, n};
  for (uint32_t i = 0; i < n; ++i) {
    st.perm[i] = i + 1u;
    st.dir[i] = -1;
  }
  uint32_t acc = hash_perm(st.perm, n);
  for (uint32_t k = 1u; k < limit; ++k) {
    if (!sjt_step(&st))
      break;
    acc = acc * 31u + hash_perm(st.perm, n);
  }
  return acc;
}

uint32_t sjt_count_fixed_points(uint32_t n) {
  if (n == 0u || n > 8u)
    return 0u;
  SjtState st = {{0}, {0}, n};
  for (uint32_t i = 0; i < n; ++i) {
    st.perm[i] = i + 1u;
    st.dir[i] = -1;
  }
  uint32_t with_fixed = 0;
  for (;;) {
    uint32_t hit = 0u;
    for (uint32_t i = 0; i < n; ++i) {
      if (st.perm[i] == i + 1u) {
        hit = 1u;
        break;
      }
    }
    with_fixed += hit;
    if (!sjt_step(&st))
      break;
  }
  return with_fixed;
}

static uint32_t sjt_rec_go(const uint32_t *prev, uint32_t cur, uint32_t n,
                           uint32_t *dir) {
  if (cur > n)
    return hash_perm(prev, n);
  if (cur > 8u)
    return 0u;
  uint32_t acc = 0;
  uint32_t m = cur - 1u;
  uint32_t buf[8] = {0};
  for (uint32_t s = 0; s < cur; ++s) {
    uint32_t insert_at = dir[cur] ? s : m - s;
    for (uint32_t i = 0; i < insert_at; ++i)
      buf[i] = prev[i];
    buf[insert_at] = cur;
    for (uint32_t i = insert_at; i < m; ++i)
      buf[i + 1u] = prev[i];
    acc ^= sjt_rec_go(buf, cur + 1u, n, dir);
  }
  dir[cur] ^= 1u;
  return acc;
}

uint32_t sjt_recursive_embed(uint32_t n) {
  if (n == 0u || n > 8u)
    return 0u;
  uint32_t out[8] = {1u, 0};
  uint32_t dir[9] = {0};
  return sjt_rec_go(out, 2u, n, dir);
}

uint32_t sjt_unrank_factoradic(uint32_t n, uint32_t rank) {
  if (n == 0u || n > 8u)
    return 0u;
  uint32_t out[8] = {0};
  uint32_t fact[9];
  fact[0] = 1u;
  for (uint32_t i = 1u; i <= n; ++i)
    fact[i] = fact[i - 1u] * i;
  uint32_t r = rank % fact[n];
  uint32_t digits[9] = {0};
  for (uint32_t i = n; i >= 1u; --i) {
    uint32_t block = r / i;
    uint32_t rem = r % i;
    digits[i] = (block & 1u) ? rem : (i - 1u - rem);
    r = block;
  }
  for (uint32_t v = n; v >= 1u; --v) {
    uint32_t empty = 0;
    for (uint32_t i = 0; i < n; ++i) {
      if (out[i] == 0u) {
        if (empty == digits[v]) {
          out[i] = v;
          break;
        }
        ++empty;
      }
    }
  }
  return hash_perm(out, n);
}

int main(int argc, char **argv) {
  uint32_t n = 5u + ((uint32_t)(unsigned)argc & 1u);
  uint32_t acc = 0;
  acc ^= sjt_scan_largest_mobile(n);
  acc += sjt_branchless_mobile(n);
  acc ^= sjt_inv_pos_table(n);
  acc += sjt_packed_dir(n);
  acc ^= sjt_even_odd_step(n);
  acc += sjt_stepper_struct(n);
  acc ^= sjt_track_swap_pos(n);
  acc += sjt_alternating_sign(n);
  acc ^= sjt_bounded_k(n, 20u + ((uint32_t)(unsigned)argc & 7u));
  acc += sjt_count_fixed_points(n);
  acc ^= sjt_recursive_embed(n);
  acc += sjt_unrank_factoradic(n, (uint32_t)(unsigned)argc * 17u + 5u);
  return (int)((acc + (uint32_t)(unsigned char)argv[0][0]) & 0x7fu);
}
