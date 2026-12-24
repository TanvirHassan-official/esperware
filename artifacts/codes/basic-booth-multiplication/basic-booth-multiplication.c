#include <stddef.h>
#include <stdint.h>

struct booth_stats {
  int64_t product;
  uint32_t adds;
  uint32_t subs;
};

static uint64_t asr_u64(uint64_t x, unsigned sh) {
  uint64_t sign = (x >> 63) != 0u ? (0ULL - (1ULL << (64u - sh))) : 0u;
  return (x >> sh) | sign;
}

static uint32_t asr_u32(uint32_t x, unsigned sh) {
  uint32_t sign = (x >> 31) != 0u ? (0u - (1u << (32u - sh))) : 0u;
  return (x >> sh) | sign;
}

// Contrasts radix-2, branchless, unrolled, and radix-4 Booth encodings.
int64_t booth_radix2_32(int32_t m_in, int32_t r_in) {
  uint64_t m = (uint64_t)(int64_t)m_in;
  uint64_t acc = 0u;
  uint32_t q = (uint32_t)r_in;
  uint32_t qm1 = 0u;
  for (unsigned i = 0; i < 32u; ++i) {
    uint32_t q0 = q & 1u;
    if (q0 == 1u && qm1 == 0u)
      acc -= m;
    else if (q0 == 0u && qm1 == 1u)
      acc += m;
    qm1 = q0;
    q = ((uint32_t)(acc & 1u) << 31) | (q >> 1);
    acc = asr_u64(acc, 1u);
  }
  return (int64_t)((acc << 32) | q);
}

int32_t booth_radix2_16(int16_t m_in, int16_t r_in) {
  uint32_t m = (uint32_t)(int32_t)m_in;
  uint32_t acc = 0u;
  uint32_t q = (uint32_t)(uint16_t)r_in;
  uint32_t qm1 = 0u;
  for (unsigned i = 0; i < 16u; ++i) {
    uint32_t q0 = q & 1u;
    if (q0 == 1u && qm1 == 0u)
      acc -= m;
    else if (q0 == 0u && qm1 == 1u)
      acc += m;
    qm1 = q0;
    q = ((acc & 1u) << 15) | (q >> 1);
    acc = asr_u32(acc, 1u);
  }
  return (int32_t)((acc << 16) | (q & 0xffffu));
}

int64_t booth_radix2_branchless(int32_t m_in, int32_t r_in) {
  uint64_t m = (uint64_t)(int64_t)m_in;
  uint64_t acc = 0u;
  uint32_t q = (uint32_t)r_in;
  uint32_t qm1 = 0u;
  for (unsigned i = 0; i < 32u; ++i) {
    uint32_t q0 = q & 1u;
    uint64_t active = 0ULL - (uint64_t)(q0 ^ qm1);
    uint64_t delta = (q0 != 0u) ? (0ULL - m) : m;
    acc += delta & active;
    qm1 = q0;
    q = ((uint32_t)(acc & 1u) << 31) | (q >> 1);
    acc = asr_u64(acc, 1u);
  }
  return (int64_t)((acc << 32) | q);
}

int64_t booth_radix2_early_exit(int32_t m_in, int32_t r_in) {
  uint64_t m = (uint64_t)(int64_t)m_in;
  uint64_t acc = 0u;
  uint32_t q = (uint32_t)r_in;
  uint32_t qm1 = 0u;
  unsigned done = 0u;
  for (unsigned i = 0; i < 32u; ++i) {
    uint32_t q0 = q & 1u;
    if (q0 == 1u && qm1 == 0u)
      acc -= m;
    else if (q0 == 0u && qm1 == 1u)
      acc += m;
    qm1 = q0;
    q = ((uint32_t)(acc & 1u) << 31) | (q >> 1);
    acc = asr_u64(acc, 1u);
    ++done;
    uint32_t rem_bits = 32u - done;
    if (rem_bits > 0u) {
      uint32_t mask = (1u << rem_bits) - 1u;
      uint32_t low = q & mask;
      if ((low == 0u && qm1 == 0u) || (low == mask && qm1 == 1u)) {
        q = (q >> rem_bits) | ((uint32_t)acc << (32u - rem_bits));
        acc = asr_u64(acc, rem_bits);
        break;
      }
    }
  }
  return (int64_t)((acc << 32) | q);
}

int64_t booth_radix2_unrolled_2x(int32_t m_in, int32_t r_in) {
  uint64_t m = (uint64_t)(int64_t)m_in;
  uint64_t acc = 0u;
  uint32_t q = (uint32_t)r_in;
  uint32_t qm1 = 0u;
  for (unsigned i = 0; i < 16u; ++i) {
    uint32_t q0 = q & 1u;
    if (q0 == 1u && qm1 == 0u)
      acc -= m;
    else if (q0 == 0u && qm1 == 1u)
      acc += m;
    qm1 = q0;
    q = ((uint32_t)(acc & 1u) << 31) | (q >> 1);
    acc = asr_u64(acc, 1u);
    q0 = q & 1u;
    if (q0 == 1u && qm1 == 0u)
      acc -= m;
    else if (q0 == 0u && qm1 == 1u)
      acc += m;
    qm1 = q0;
    q = ((uint32_t)(acc & 1u) << 31) | (q >> 1);
    acc = asr_u64(acc, 1u);
  }
  return (int64_t)((acc << 32) | q);
}

int64_t booth_radix4_modified(int32_t m_in, int32_t r_in) {
  uint64_t m = (uint64_t)(int64_t)m_in;
  uint64_t acc = 0u;
  uint32_t q = (uint32_t)r_in;
  uint32_t qm1 = 0u;
  for (unsigned i = 0; i < 16u; ++i) {
    uint32_t bits = ((q & 3u) << 1) | qm1;
    if (bits == 1u || bits == 2u)
      acc += m;
    else if (bits == 3u)
      acc += m << 1;
    else if (bits == 4u)
      acc -= m << 1;
    else if (bits == 5u || bits == 6u)
      acc -= m;
    qm1 = (q >> 1) & 1u;
    q = ((uint32_t)(acc & 3u) << 30) | (q >> 2);
    acc = asr_u64(acc, 2u);
  }
  return (int64_t)((acc << 32) | q);
}

int64_t booth_radix4_switch(int32_t m_in, int32_t r_in) {
  uint64_t m = (uint64_t)(int64_t)m_in;
  uint64_t acc = 0u;
  uint32_t q = (uint32_t)r_in;
  uint32_t qm1 = 0u;
  for (unsigned i = 0; i < 16u; ++i) {
    switch (((q & 3u) << 1) | qm1) {
    case 1:
    case 2:
      acc += m;
      break;
    case 3:
      acc += m << 1;
      break;
    case 4:
      acc -= m << 1;
      break;
    case 5:
    case 6:
      acc -= m;
      break;
    default:
      break;
    }
    qm1 = (q >> 1) & 1u;
    q = ((uint32_t)(acc & 3u) << 30) | (q >> 2);
    acc = asr_u64(acc, 2u);
  }
  return (int64_t)((acc << 32) | q);
}

int64_t booth_radix4_table(int32_t m_in, int32_t r_in) {
  static const int8_t recode[8] = {0, 1, 1, 2, -2, -1, -1, 0};
  uint64_t m = (uint64_t)(int64_t)m_in;
  uint64_t acc = 0u;
  uint32_t q = (uint32_t)r_in;
  uint32_t qm1 = 0u;
  for (unsigned i = 0; i < 16u; ++i) {
    int64_t f = recode[((q & 3u) << 1) | qm1];
    acc += (uint64_t)f * m;
    qm1 = (q >> 1) & 1u;
    q = ((uint32_t)(acc & 3u) << 30) | (q >> 2);
    acc = asr_u64(acc, 2u);
  }
  return (int64_t)((acc << 32) | q);
}

struct booth_stats booth_count_ops(int32_t m_in, int32_t r_in) {
  struct booth_stats st = {0, 0u, 0u};
  uint64_t m = (uint64_t)(int64_t)m_in;
  uint64_t acc = 0u;
  uint32_t q = (uint32_t)r_in;
  uint32_t qm1 = 0u;
  for (unsigned i = 0; i < 32u; ++i) {
    uint32_t q0 = q & 1u;
    if (q0 == 1u && qm1 == 0u) {
      acc -= m;
      ++st.subs;
    } else if (q0 == 0u && qm1 == 1u) {
      acc += m;
      ++st.adds;
    }
    qm1 = q0;
    q = ((uint32_t)(acc & 1u) << 31) | (q >> 1);
    acc = asr_u64(acc, 1u);
  }
  st.product = (int64_t)((acc << 32) | q);
  return st;
}

int64_t booth_signed_baseline(int32_t a, int32_t b) {
  uint64_t ua = a < 0 ? (0ULL - (uint64_t)(int64_t)a) : (uint64_t)a;
  uint64_t ub = b < 0 ? (0ULL - (uint64_t)(int64_t)b) : (uint64_t)b;
  uint64_t res = 0u;
  while (ub != 0u) {
    if ((ub & 1u) != 0u)
      res += ua;
    ua <<= 1;
    ub >>= 1;
  }
  return ((a < 0) ^ (b < 0)) ? (int64_t)(0ULL - res) : (int64_t)res;
}

int64_t booth_array_dot(const int16_t *a, const int16_t *b, size_t count) {
  int64_t total = 0;
  for (size_t i = 0; i < count; ++i)
    total += booth_radix4_modified(a[i], b[i]);
  return total;
}

int main(int argc, char **argv) {
  int32_t m = -(argc * 137 + (unsigned char)argv[0][0] + 19);
  int32_t r = argc * 251 + 43;
  int16_t va[16], vb[16];
  for (size_t i = 0; i < 16u; ++i) {
    va[i] = (int16_t)((int32_t)(i * 11u) - argc * 5);
    vb[i] = (int16_t)((int32_t)(i * 7u) + argc * 3);
  }

  struct booth_stats st = booth_count_ops(m, r);
  uint64_t acc = (uint64_t)booth_radix2_32(m, r) ^
                 (uint64_t)(int64_t)booth_radix2_16((int16_t)m, (int16_t)r) ^
                 (uint64_t)booth_radix2_branchless(m, r) ^
                 (uint64_t)booth_radix2_early_exit(m, r) ^
                 (uint64_t)booth_radix2_unrolled_2x(m, r) ^
                 (uint64_t)booth_radix4_modified(m, r) ^
                 (uint64_t)booth_radix4_switch(m, r) ^
                 (uint64_t)booth_radix4_table(m, r) ^ (uint64_t)st.product ^
                 st.adds ^ st.subs ^ (uint64_t)booth_signed_baseline(m, r) ^
                 (uint64_t)booth_array_dot(va, vb, 16u);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
