#include <stddef.h>
#include <stdint.h>

// Variants contrast REDC branchy vs masked, multi-limb SOS/CIOS, inverse, and modexp.
uint32_t mont_ninv_u32_newton(uint32_t mod) {
  uint32_t inv = 1u;
  for (unsigned i = 0u; i < 5u; ++i)
    inv *= 2u - mod * inv;
  return 0u - inv;
}

uint32_t mont_ninv_u32_ext_euclid(uint32_t mod) {
  uint32_t r = 0u;
  uint32_t t = 0u;
  uint32_t bit = 1u;
  for (unsigned i = 0u; i < 32u; ++i) {
    if (((t ^ 1u) & 1u) != 0u) {
      t += mod;
      r |= bit;
    }
    t >>= 1u;
    bit <<= 1u;
  }
  return r;
}

uint32_t mont_redc_u32_branch(uint64_t t, uint32_t mod, uint32_t ninv) {
  uint32_t m = (uint32_t)t * ninv;
  uint64_t u = (t + (uint64_t)m * (uint64_t)mod) >> 32u;
  if (u >= (uint64_t)mod)
    u -= (uint64_t)mod;
  return (uint32_t)u;
}

uint32_t mont_redc_u32_branchless(uint64_t t, uint32_t mod, uint32_t ninv) {
  uint32_t m = (uint32_t)t * ninv;
  uint64_t u = (t + (uint64_t)m * (uint64_t)mod) >> 32u;
  uint64_t diff = u - (uint64_t)mod;
  uint64_t borrow = diff >> 63u;
  uint64_t mask = 0u - borrow;
  return (uint32_t)((u & mask) | (diff & ~mask));
}

uint32_t mont_redc_u32_bit_by_bit(uint32_t a, uint32_t b, uint32_t mod) {
  uint64_t t = 0u;
  for (unsigned i = 0u; i < 32u; ++i) {
    if (((a >> i) & 1u) != 0u)
      t += (uint64_t)b;
    if ((t & 1u) != 0u)
      t += (uint64_t)mod;
    t >>= 1u;
  }
  if (t >= (uint64_t)mod)
    t -= (uint64_t)mod;
  return (uint32_t)t;
}

uint32_t mont_redc_u32_sos_words(uint32_t a, uint32_t b, uint32_t mod,
                                 uint32_t ninv16) {
  uint32_t al[2] = {a & 0xffffu, a >> 16u};
  uint32_t bl[2] = {b & 0xffffu, b >> 16u};
  uint32_t nl[2] = {mod & 0xffffu, mod >> 16u};
  uint32_t t[5] = {0u, 0u, 0u, 0u, 0u};
  for (unsigned i = 0u; i < 2u; ++i) {
    uint32_t c = 0u;
    for (unsigned j = 0u; j < 2u; ++j) {
      uint32_t sum = t[i + j] + al[i] * bl[j] + c;
      t[i + j] = sum & 0xffffu;
      c = sum >> 16u;
    }
    t[i + 2u] += c;
  }
  for (unsigned i = 0u; i < 2u; ++i) {
    uint32_t m = (t[i] * ninv16) & 0xffffu;
    uint32_t c = 0u;
    for (unsigned j = 0u; j < 2u; ++j) {
      uint32_t sum = t[i + j] + m * nl[j] + c;
      t[i + j] = sum & 0xffffu;
      c = sum >> 16u;
    }
    for (unsigned j = i + 2u; c != 0u && j < 5u; ++j) {
      uint32_t sum = t[j] + c;
      t[j] = sum & 0xffffu;
      c = sum >> 16u;
    }
  }
  uint32_t res = t[2] | (t[3] << 16u);
  if (t[4] != 0u || res >= mod)
    res -= mod;
  return res;
}

uint32_t mont_redc_u32_cios_words(uint32_t a, uint32_t b, uint32_t mod,
                                  uint32_t ninv16) {
  uint32_t al[2] = {a & 0xffffu, a >> 16u};
  uint32_t bl[2] = {b & 0xffffu, b >> 16u};
  uint32_t nl[2] = {mod & 0xffffu, mod >> 16u};
  uint32_t t[4] = {0u, 0u, 0u, 0u};
  for (unsigned i = 0u; i < 2u; ++i) {
    uint32_t c = 0u;
    for (unsigned j = 0u; j < 2u; ++j) {
      uint32_t sum = t[j] + al[j] * bl[i] + c;
      t[j] = sum & 0xffffu;
      c = sum >> 16u;
    }
    uint32_t sum2 = t[2] + c;
    t[2] = sum2 & 0xffffu;
    t[3] = sum2 >> 16u;
    uint32_t m = (t[0] * ninv16) & 0xffffu;
    c = (t[0] + m * nl[0]) >> 16u;
    uint32_t s1 = t[1] + m * nl[1] + c;
    t[0] = s1 & 0xffffu;
    c = s1 >> 16u;
    uint32_t s2 = t[2] + c;
    t[1] = s2 & 0xffffu;
    t[2] = t[3] + (s2 >> 16u);
    t[3] = 0u;
  }
  uint32_t res = t[0] | (t[1] << 16u);
  if (t[2] != 0u || res >= mod)
    res -= mod;
  return res;
}

static uint32_t mont_r2_mod(uint32_t mod) {
  uint32_t r = 1u % mod;
  for (unsigned i = 0u; i < 64u; ++i) {
    uint64_t dbl = (uint64_t)r << 1u;
    r = (uint32_t)(dbl >= (uint64_t)mod ? (dbl - (uint64_t)mod) : dbl);
  }
  return r;
}

uint32_t mont_to_space_u32(uint32_t a, uint32_t mod, uint32_t ninv) {
  uint32_t r2 = mont_r2_mod(mod);
  return mont_redc_u32_branchless((uint64_t)(a % mod) * (uint64_t)r2, mod, ninv);
}

uint32_t mont_from_space_u32(uint32_t a_mont, uint32_t mod, uint32_t ninv) {
  return mont_redc_u32_branchless((uint64_t)a_mont, mod, ninv);
}

uint32_t mont_powmod_u32_binary(uint32_t base, uint32_t exp, uint32_t mod) {
  if (mod <= 1u)
    return 0u;
  uint32_t ninv = mont_ninv_u32_newton(mod);
  uint32_t acc = mont_to_space_u32(1u, mod, ninv);
  uint32_t b = mont_to_space_u32(base, mod, ninv);
  while (exp != 0u) {
    if ((exp & 1u) != 0u)
      acc = mont_redc_u32_branchless((uint64_t)acc * (uint64_t)b, mod, ninv);
    b = mont_redc_u32_branchless((uint64_t)b * (uint64_t)b, mod, ninv);
    exp >>= 1u;
  }
  return mont_from_space_u32(acc, mod, ninv);
}

uint32_t mont_powmod_u32_ladder(uint32_t base, uint32_t exp, uint32_t mod) {
  if (mod <= 1u)
    return 0u;
  uint32_t ninv = mont_ninv_u32_newton(mod);
  uint32_t r0 = mont_to_space_u32(1u, mod, ninv);
  uint32_t r1 = mont_to_space_u32(base, mod, ninv);
  for (int i = 31; i >= 0; --i) {
    uint32_t bit = (exp >> (unsigned)i) & 1u;
    uint32_t mask = 0u - bit;
    uint32_t x0 = (r1 & mask) | (r0 & ~mask);
    uint32_t x1 = (r0 & mask) | (r1 & ~mask);
    uint32_t prod = mont_redc_u32_branchless((uint64_t)x0 * (uint64_t)x1, mod, ninv);
    uint32_t sq = mont_redc_u32_branchless((uint64_t)x0 * (uint64_t)x0, mod, ninv);
    r0 = (prod & mask) | (sq & ~mask);
    r1 = (sq & mask) | (prod & ~mask);
  }
  return mont_from_space_u32(r0, mod, ninv);
}

int main(int argc, char **argv) {
  uint32_t base = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  uint32_t mod = (base * 131u) | 0x10001u;
  uint32_t a = (base * 2654435761u) % mod;
  uint32_t b = (base * 40503u + 17u) % mod;
  uint32_t exp = (base * 173u) & 0xffffu;
  uint32_t ninv = mont_ninv_u32_newton(mod);
  uint32_t ninv_euclid = mont_ninv_u32_ext_euclid(mod);
  uint32_t ninv16 = ninv & 0xffffu;
  uint64_t t = (uint64_t)a * (uint64_t)b;
  uint32_t mix = ninv ^ ninv_euclid ^
                 mont_redc_u32_branch(t, mod, ninv) ^
                 mont_redc_u32_branchless(t, mod, ninv) ^
                 mont_redc_u32_bit_by_bit(a, b, mod) ^
                 mont_redc_u32_sos_words(a, b, mod, ninv16) ^
                 mont_redc_u32_cios_words(a, b, mod, ninv16) ^
                 mont_to_space_u32(a, mod, ninv) ^
                 mont_from_space_u32(b, mod, ninv) ^
                 mont_powmod_u32_binary(a, exp, mod) ^
                 mont_powmod_u32_ladder(a, exp, mod);
  return (int)(mix & 0x7fu) + (argv[0][0] == 0);
}
