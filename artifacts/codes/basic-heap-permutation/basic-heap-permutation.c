#include <stddef.h>
#include <stdint.h>

typedef struct {
  uint32_t perm[8];
  uint32_t ctrl[8];
  uint32_t n;
  uint32_t idx;
  uint32_t started;
} HeapPermState;

// Heap's algorithm variants contrasting recursion, iteration, base-case unrolling, and swaps.
static uint32_t hash_perm(const uint32_t *a, uint32_t n) {
  uint32_t h = 0;
  for (uint32_t i = 0; i < n; ++i)
    h = h * 17u + a[i];
  return h;
}

static void swap_u32(uint32_t *a, uint32_t *b) {
  uint32_t t = *a;
  *a = *b;
  *b = t;
}

static uint32_t heap_rec_go(uint32_t *a, uint32_t n, uint32_t size) {
  if (size == 1u)
    return hash_perm(a, n);
  uint32_t acc = 0;
  for (uint32_t i = 0; i < size; ++i) {
    acc ^= heap_rec_go(a, n, size - 1u);
    if ((size & 1u) != 0u)
      swap_u32(&a[0], &a[size - 1u]);
    else
      swap_u32(&a[i], &a[size - 1u]);
  }
  return acc;
}

uint32_t heap_perm_recursive(const uint32_t *src, uint32_t n) {
  uint32_t a[8] = {0};
  if (n == 0u || n > 8u)
    return 0u;
  for (uint32_t i = 0; i < n; ++i)
    a[i] = src[i];
  return heap_rec_go(a, n, n);
}

static uint32_t heap_rec_sel_go(uint32_t *a, uint32_t n, uint32_t size) {
  if (size == 1u)
    return hash_perm(a, n);
  uint32_t acc = 0;
  uint32_t mask = (size & 1u) - 1u;
  for (uint32_t i = 0; i < size; ++i) {
    acc += heap_rec_sel_go(a, n, size - 1u);
    uint32_t pos = i & mask;
    swap_u32(&a[pos], &a[size - 1u]);
  }
  return acc;
}

uint32_t heap_perm_rec_branchless_idx(const uint32_t *src, uint32_t n) {
  uint32_t a[8] = {0};
  if (n == 0u || n > 8u)
    return 0u;
  for (uint32_t i = 0; i < n; ++i)
    a[i] = src[i];
  return heap_rec_sel_go(a, n, n);
}

uint32_t heap_perm_iterative(const uint32_t *src, uint32_t n) {
  uint32_t a[8] = {0};
  uint32_t c[8] = {0};
  if (n == 0u || n > 8u)
    return 0u;
  for (uint32_t i = 0; i < n; ++i)
    a[i] = src[i];
  uint32_t acc = hash_perm(a, n);
  uint32_t i = 0;
  while (i < n) {
    if (c[i] < i) {
      if ((i & 1u) == 0u)
        swap_u32(&a[0], &a[i]);
      else
        swap_u32(&a[c[i]], &a[i]);
      acc ^= hash_perm(a, n);
      ++c[i];
      i = 0u;
    } else {
      c[i] = 0u;
      ++i;
    }
  }
  return acc;
}

uint32_t heap_perm_iter_parity_fold(const uint32_t *src, uint32_t n) {
  uint32_t a[8] = {0};
  uint32_t c[8] = {0};
  if (n == 0u || n > 8u)
    return 0u;
  for (uint32_t i = 0; i < n; ++i)
    a[i] = src[i];
  uint32_t parity = 0u;
  uint32_t acc = hash_perm(a, n);
  uint32_t i = 0;
  while (i < n) {
    if (c[i] < i) {
      uint32_t pos = (i & 1u) == 0u ? 0u : c[i];
      swap_u32(&a[pos], &a[i]);
      parity ^= 1u;
      uint32_t h = hash_perm(a, n);
      acc = parity ? acc - h : acc + h;
      ++c[i];
      i = 0u;
    } else {
      c[i] = 0u;
      ++i;
    }
  }
  return acc;
}

static uint32_t heap_base3_go(uint32_t *a, uint32_t n, uint32_t size) {
  if (size == 3u) {
    uint32_t acc = hash_perm(a, n);
    swap_u32(&a[0], &a[1]);
    acc ^= hash_perm(a, n);
    swap_u32(&a[0], &a[2]);
    acc ^= hash_perm(a, n);
    swap_u32(&a[0], &a[1]);
    acc ^= hash_perm(a, n);
    swap_u32(&a[0], &a[2]);
    acc ^= hash_perm(a, n);
    swap_u32(&a[0], &a[1]);
    acc ^= hash_perm(a, n);
    return acc;
  }
  if (size < 3u)
    return heap_rec_go(a, n, size);
  uint32_t acc = 0;
  for (uint32_t i = 0; i < size; ++i) {
    acc ^= heap_base3_go(a, n, size - 1u);
    if ((size & 1u) != 0u)
      swap_u32(&a[0], &a[size - 1u]);
    else
      swap_u32(&a[i], &a[size - 1u]);
  }
  return acc;
}

uint32_t heap_perm_unrolled_base3(const uint32_t *src, uint32_t n) {
  uint32_t a[8] = {0};
  if (n == 0u || n > 8u)
    return 0u;
  for (uint32_t i = 0; i < n; ++i)
    a[i] = src[i];
  return heap_base3_go(a, n, n);
}

static uint32_t heap_base2_go(uint32_t *a, uint32_t n, uint32_t size) {
  if (size == 2u) {
    uint32_t acc = hash_perm(a, n);
    swap_u32(&a[0], &a[1]);
    acc += hash_perm(a, n);
    return acc;
  }
  if (size == 1u)
    return hash_perm(a, n);
  uint32_t acc = 0;
  for (uint32_t i = 0; i < size; ++i) {
    acc += heap_base2_go(a, n, size - 1u);
    swap_u32(&a[(size & 1u) ? 0u : i], &a[size - 1u]);
  }
  return acc;
}

uint32_t heap_perm_base2_fast(const uint32_t *src, uint32_t n) {
  uint32_t a[8] = {0};
  if (n == 0u || n > 8u)
    return 0u;
  for (uint32_t i = 0; i < n; ++i)
    a[i] = src[i];
  return heap_base2_go(a, n, n);
}

uint32_t heap_perm_first_k_iter(const uint32_t *src, uint32_t n, uint32_t limit) {
  uint32_t a[8] = {0};
  uint32_t c[8] = {0};
  if (n == 0u || n > 8u || limit == 0u)
    return 0u;
  for (uint32_t i = 0; i < n; ++i)
    a[i] = src[i];
  uint32_t acc = hash_perm(a, n);
  uint32_t emitted = 1u;
  uint32_t i = 0u;
  while (i < n && emitted < limit) {
    if (c[i] < i) {
      swap_u32(&a[(i & 1u) == 0u ? 0u : c[i]], &a[i]);
      acc = acc * 31u + hash_perm(a, n);
      ++emitted;
      ++c[i];
      i = 0u;
    } else {
      c[i] = 0u;
      ++i;
    }
  }
  return acc;
}

static uint32_t heap_dot_go(uint32_t *a, const uint32_t *weights,
                            uint32_t n, uint32_t size) {
  if (size == 1u) {
    uint32_t dot = 0;
    for (uint32_t i = 0; i < n; ++i)
      dot += a[i] * weights[i];
    return dot;
  }
  uint32_t best = 0;
  for (uint32_t i = 0; i < size; ++i) {
    uint32_t cand = heap_dot_go(a, weights, n, size - 1u);
    if (cand > best)
      best = cand;
    swap_u32(&a[(size & 1u) ? 0u : i], &a[size - 1u]);
  }
  return best;
}

uint32_t heap_perm_match_target_sum(const uint32_t *src, const uint32_t *weights,
                                    uint32_t n) {
  uint32_t a[8] = {0};
  if (n == 0u || n > 8u)
    return 0u;
  for (uint32_t i = 0; i < n; ++i)
    a[i] = src[i];
  return heap_dot_go(a, weights, n, n);
}

uint32_t heap_perm_fixed_prefix(const uint32_t *src, uint32_t n, uint32_t fixed) {
  uint32_t a[8] = {0};
  if (n == 0u || n > 8u || fixed >= n)
    return 0u;
  for (uint32_t i = 0; i < n; ++i)
    a[i] = src[i];
  return heap_rec_go(a + fixed, n - fixed, n - fixed);
}

static uint32_t heap_state_next(HeapPermState *st) {
  if (!st->started) {
    st->started = 1u;
    return 1u;
  }
  while (st->idx < st->n) {
    uint32_t i = st->idx;
    if (st->ctrl[i] < i) {
      swap_u32(&st->perm[(i & 1u) == 0u ? 0u : st->ctrl[i]], &st->perm[i]);
      ++st->ctrl[i];
      st->idx = 0u;
      return 1u;
    }
    st->ctrl[i] = 0u;
    ++st->idx;
  }
  return 0u;
}

uint32_t heap_perm_struct_state(const uint32_t *src, uint32_t n) {
  if (n == 0u || n > 8u)
    return 0u;
  HeapPermState st = {{0}, {0}, n, 0u, 0u};
  for (uint32_t i = 0; i < n; ++i)
    st.perm[i] = src[i];
  uint32_t acc = 0;
  while (heap_state_next(&st))
    acc += hash_perm(st.perm, n);
  return acc;
}

uint32_t heap_perm_derangement_count(uint32_t n) {
  uint32_t a[8] = {0};
  uint32_t c[8] = {0};
  if (n == 0u || n > 8u)
    return 0u;
  for (uint32_t i = 0; i < n; ++i)
    a[i] = i;
  uint32_t count = 0;
  uint32_t i = 0;
  while (i < n) {
    if (c[i] < i) {
      swap_u32(&a[(i & 1u) == 0u ? 0u : c[i]], &a[i]);
      uint32_t ok = 1u;
      for (uint32_t k = 0; k < n; ++k) {
        if (a[k] == k) {
          ok = 0u;
          break;
        }
      }
      count += ok;
      ++c[i];
      i = 0u;
    } else {
      c[i] = 0u;
      ++i;
    }
  }
  return count;
}

static uint32_t heap_ptr_go(uint32_t *base, uint32_t n, uint32_t *end) {
  uint32_t size = (uint32_t)(end - base);
  if (size == 1u)
    return hash_perm(base, n);
  uint32_t acc = 0;
  uint32_t *last = end - 1;
  for (uint32_t *p = base; p != end; ++p) {
    acc ^= heap_ptr_go(base, n, last);
    if ((size & 1u) != 0u)
      swap_u32(base, last);
    else
      swap_u32(p, last);
  }
  return acc;
}

uint32_t heap_perm_pointer_swap(const uint32_t *src, uint32_t n) {
  uint32_t a[8] = {0};
  if (n == 0u || n > 8u)
    return 0u;
  for (uint32_t i = 0; i < n; ++i)
    a[i] = src[i];
  return heap_ptr_go(a, n, a + n);
}

int main(int argc, char **argv) {
  uint32_t src[8];
  uint32_t weights[8];
  for (uint32_t i = 0; i < 8u; ++i) {
    src[i] = (i + (uint32_t)(unsigned)argc) % 13u + 1u;
    weights[i] = (i * 3u + (uint32_t)(unsigned)argc) % 11u + 1u;
  }
  uint32_t n = 5u + ((uint32_t)(unsigned)argc & 1u);
  uint32_t acc = 0;
  acc ^= heap_perm_recursive(src, n);
  acc += heap_perm_rec_branchless_idx(src, n);
  acc ^= heap_perm_iterative(src, n);
  acc += heap_perm_iter_parity_fold(src, n);
  acc ^= heap_perm_unrolled_base3(src, n);
  acc += heap_perm_base2_fast(src, n);
  acc ^= heap_perm_first_k_iter(src, n, 25u + ((uint32_t)(unsigned)argc & 7u));
  acc += heap_perm_match_target_sum(src, weights, n);
  acc ^= heap_perm_fixed_prefix(src, n, 1u);
  acc += heap_perm_struct_state(src, n);
  acc ^= heap_perm_derangement_count(n);
  acc += heap_perm_pointer_swap(src, n);
  return (int)((acc + (uint32_t)(unsigned char)argv[0][0]) & 0x7fu);
}
