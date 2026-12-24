#include <stddef.h>
#include <stdint.h>

struct bgcd_stats {
  uint64_t value;
  uint32_t shifts;
  uint32_t subs;
};

static unsigned ctz32_loop(uint32_t x) {
  unsigned n = 0;
  while ((x & 1u) == 0u) {
    x >>= 1;
    ++n;
  }
  return n;
}

static unsigned ctz32_debruijn(uint32_t x) {
  static const uint8_t table[32] = {
      0,  1,  28, 2,  29, 14, 24, 3, 30, 22, 20, 15, 25, 17, 4,  8,
      31, 27, 13, 23, 21, 19, 16, 7, 26, 12, 18, 6,  11, 5,  10, 9};
  uint32_t lsb = x & (0u - x);
  return table[(lsb * 0x077cb531u) >> 27];
}

// Contrasts iterative, recursive, CTZ-assisted, branchless, and tabled Stein GCD.
uint64_t bgcd_classic_iter(uint64_t u, uint64_t v) {
  if (u == 0u)
    return v;
  if (v == 0u)
    return u;
  unsigned shift = 0;
  while (((u | v) & 1u) == 0u) {
    u >>= 1;
    v >>= 1;
    ++shift;
  }
  while ((u & 1u) == 0u)
    u >>= 1;
  do {
    while ((v & 1u) == 0u)
      v >>= 1;
    if (u > v) {
      uint64_t tmp = u;
      u = v;
      v = tmp;
    }
    v -= u;
  } while (v != 0u);
  return u << shift;
}

uint64_t bgcd_recursive(uint64_t u, uint64_t v) {
  if (u == v)
    return u;
  if (u == 0u)
    return v;
  if (v == 0u)
    return u;
  if ((u & 1u) == 0u) {
    if ((v & 1u) != 0u)
      return bgcd_recursive(u >> 1, v);
    return bgcd_recursive(u >> 1, v >> 1) << 1;
  }
  if ((v & 1u) == 0u)
    return bgcd_recursive(u, v >> 1);
  if (u > v)
    return bgcd_recursive((u - v) >> 1, v);
  return bgcd_recursive((v - u) >> 1, u);
}

uint32_t bgcd_ctz_loop(uint32_t u, uint32_t v) {
  if (u == 0u)
    return v;
  if (v == 0u)
    return u;
  unsigned shift = ctz32_loop(u | v);
  u >>= ctz32_loop(u);
  do {
    v >>= ctz32_loop(v);
    if (u > v) {
      uint32_t tmp = u;
      u = v;
      v = tmp;
    }
    v -= u;
  } while (v != 0u);
  return u << shift;
}

uint32_t bgcd_ctz_debruijn(uint32_t u, uint32_t v) {
  if (u == 0u)
    return v;
  if (v == 0u)
    return u;
  unsigned shift = ctz32_debruijn(u | v);
  u >>= ctz32_debruijn(u);
  do {
    v >>= ctz32_debruijn(v);
    if (u > v) {
      uint32_t tmp = u;
      u = v;
      v = tmp;
    }
    v -= u;
  } while (v != 0u);
  return u << shift;
}

uint32_t bgcd_branchless_swap(uint32_t u, uint32_t v) {
  if (u == 0u)
    return v;
  if (v == 0u)
    return u;
  unsigned shift = ctz32_debruijn(u | v);
  u >>= ctz32_debruijn(u);
  do {
    v >>= ctz32_debruijn(v);
    uint32_t swap_mask = 0u - (uint32_t)(u > v);
    uint32_t diff = (u ^ v) & swap_mask;
    u ^= diff;
    v ^= diff;
    v -= u;
  } while (v != 0u);
  return u << shift;
}

uint32_t bgcd_branchless_step(uint32_t u, uint32_t v) {
  if (u == 0u)
    return v;
  if (v == 0u)
    return u;
  unsigned shift = ctz32_debruijn(u | v);
  u >>= ctz32_debruijn(u);
  do {
    v >>= ctz32_debruijn(v);
    uint32_t mn = u < v ? u : v;
    uint32_t d = u < v ? (v - u) : (u - v);
    u = mn;
    v = d;
  } while (v != 0u);
  return u << shift;
}

uint32_t bgcd_shift_table_4bit(uint32_t u, uint32_t v) {
  static const uint8_t ctz4[16] = {4, 0, 1, 0, 2, 0, 1, 0,
                                   3, 0, 1, 0, 2, 0, 1, 0};
  if (u == 0u)
    return v;
  if (v == 0u)
    return u;
  unsigned shift = 0;
  while (((u | v) & 1u) == 0u) {
    unsigned s = ctz4[(u | v) & 0x0fu];
    u >>= s;
    v >>= s;
    shift += s;
  }
  while ((u & 1u) == 0u)
    u >>= ctz4[u & 0x0fu];
  do {
    while ((v & 1u) == 0u)
      v >>= ctz4[v & 0x0fu];
    if (u > v) {
      uint32_t tmp = u;
      u = v;
      v = tmp;
    }
    v -= u;
  } while (v != 0u);
  return u << shift;
}

uint64_t bgcd_64bit_iter(uint64_t u, uint64_t v) {
  if (u == 0u)
    return v;
  if (v == 0u)
    return u;
  unsigned shift = 0;
  while (((u | v) & 1u) == 0u) {
    u >>= 1;
    v >>= 1;
    ++shift;
  }
  while ((u & 1u) == 0u)
    u >>= 1;
  while (v != 0u) {
    while ((v & 1u) == 0u)
      v >>= 1;
    uint64_t mn = u < v ? u : v;
    uint64_t mx = u < v ? v : u;
    u = mn;
    v = mx - mn;
  }
  return u << shift;
}

uint64_t bgcd_signed_safe(int64_t a, int64_t b) {
  uint64_t u = a < 0 ? (0ULL - (uint64_t)a) : (uint64_t)a;
  uint64_t v = b < 0 ? (0ULL - (uint64_t)b) : (uint64_t)b;
  return bgcd_classic_iter(u, v);
}

uint64_t bgcd_array_fold(const uint64_t *values, size_t count) {
  if (count == 0u)
    return 0u;
  uint64_t g = values[0];
  for (size_t i = 1u; i < count && g != 1u; ++i)
    g = bgcd_classic_iter(g, values[i]);
  return g;
}

struct bgcd_stats bgcd_sub_vs_shift_count(uint64_t u, uint64_t v) {
  struct bgcd_stats s = {0u, 0u, 0u};
  if (u == 0u) {
    s.value = v;
    return s;
  }
  if (v == 0u) {
    s.value = u;
    return s;
  }
  unsigned shift = 0;
  while (((u | v) & 1u) == 0u) {
    u >>= 1;
    v >>= 1;
    ++shift;
    ++s.shifts;
  }
  while ((u & 1u) == 0u) {
    u >>= 1;
    ++s.shifts;
  }
  do {
    while ((v & 1u) == 0u) {
      v >>= 1;
      ++s.shifts;
    }
    if (u > v) {
      uint64_t tmp = u;
      u = v;
      v = tmp;
    }
    v -= u;
    ++s.subs;
  } while (v != 0u);
  s.value = u << shift;
  return s;
}

int main(int argc, char **argv) {
  uint32_t a = (uint32_t)argc * 18u + (unsigned char)argv[0][0] + 6u;
  uint32_t b = a * 3u + 24u;
  uint64_t values[16];
  for (size_t i = 0; i < 16u; ++i)
    values[i] = 6u * ((uint64_t)i + 1u) + ((uint64_t)(unsigned)argc & 6u);

  struct bgcd_stats st = bgcd_sub_vs_shift_count(a, b);
  uint64_t total =
      bgcd_classic_iter(a, b) + bgcd_recursive(a, b) + bgcd_ctz_loop(a, b) +
      bgcd_ctz_debruijn(a, b) + bgcd_branchless_swap(a, b) +
      bgcd_branchless_step(a, b) + bgcd_shift_table_4bit(a, b) +
      bgcd_64bit_iter((uint64_t)a << 8, (uint64_t)b << 8) +
      bgcd_signed_safe(-(int64_t)a, (int64_t)b) + bgcd_array_fold(values, 16u) +
      st.value + st.shifts + st.subs;
  return (int)(total & 0x7fu) + (argv[0][0] == 0);
}
