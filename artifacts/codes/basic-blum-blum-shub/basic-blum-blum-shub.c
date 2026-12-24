#include <stddef.h>
#include <stdint.h>

// Contrasts direct squaring, Barrett reduction, parity extractors, and exponent jump.
uint32_t bbs_mod_mul_u64(uint32_t a, uint32_t b, uint32_t m) {
  return (uint32_t)(((uint64_t)a * (uint64_t)b) % (uint64_t)m);
}

uint32_t bbs_mod_pow(uint32_t base, uint32_t exp, uint32_t m) {
  uint32_t result = 1u % m;
  base %= m;
  while (exp > 0u) {
    if ((exp & 1u) != 0u)
      result = bbs_mod_mul_u64(result, base, m);
    exp >>= 1u;
    if (exp > 0u)
      base = bbs_mod_mul_u64(base, base, m);
  }
  return result;
}

uint32_t bbs_step_direct(uint32_t state, uint32_t m) {
  return bbs_mod_mul_u64(state, state, m);
}

uint32_t bbs_step_lsb_bit(uint32_t *state, uint32_t m) {
  *state = bbs_step_direct(*state, m);
  return *state & 1u;
}

uint32_t bbs_step_parity_all(uint32_t *state, uint32_t m) {
  *state = bbs_step_direct(*state, m);
  uint32_t x = *state;
  x ^= x >> 16u;
  x ^= x >> 8u;
  x ^= x >> 4u;
  x ^= x >> 2u;
  x ^= x >> 1u;
  return x & 1u;
}

uint8_t bbs_gen_byte_lsb(uint32_t *state, uint32_t m) {
  uint8_t out = 0u;
  for (uint32_t i = 0u; i < 8u; ++i)
    out = (uint8_t)((out << 1u) | (uint8_t)bbs_step_lsb_bit(state, m));
  return out;
}

uint8_t bbs_gen_byte_parity(uint32_t *state, uint32_t m) {
  uint8_t out = 0u;
  for (uint32_t i = 0u; i < 8u; ++i)
    out = (uint8_t)((out << 1u) | (uint8_t)bbs_step_parity_all(state, m));
  return out;
}

uint32_t bbs_jump_to_index(uint32_t x0, uint32_t k, uint32_t p, uint32_t q) {
  uint32_t m = p * q;
  uint32_t lam = (p - 1u) * (q - 1u) / 2u;
  uint32_t exp = bbs_mod_pow(2u, k, lam);
  return bbs_mod_pow(x0, exp, m);
}

uint32_t bbs_barrett_step(uint32_t state, uint32_t m, uint32_t mu) {
  uint64_t x = (uint64_t)state * (uint64_t)state;
  uint64_t q = (x * (uint64_t)mu) >> 32u;
  uint64_t r = x - q * (uint64_t)m;
  while (r >= (uint64_t)m)
    r -= (uint64_t)m;
  return (uint32_t)r;
}

uint32_t bbs_gcd_u32(uint32_t a, uint32_t b) {
  while (b != 0u) {
    uint32_t t = a % b;
    a = b;
    b = t;
  }
  return a;
}

uint32_t bbs_is_blum_prime(uint32_t n) {
  if (n < 3u || (n & 3u) != 3u)
    return 0u;
  for (uint32_t d = 3u; d * d <= n; d += 2u) {
    if (n % d == 0u)
      return 0u;
  }
  return 1u;
}

int main(int argc, char **argv) {
  const uint32_t p = 383u;
  const uint32_t q = 503u;
  const uint32_t m = p * q;
  const uint32_t mu = (uint32_t)(4294967296ull / (uint64_t)m);
  uint32_t seed = ((uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0]) + 17u;
  while (bbs_gcd_u32(seed, m) != 1u)
    seed++;
  uint32_t x0 = bbs_step_direct(seed, m);
  uint32_t s1 = x0;
  uint32_t s2 = x0;
  uint8_t b1 = bbs_gen_byte_lsb(&s1, m);
  uint8_t b2 = bbs_gen_byte_parity(&s2, m);
  uint32_t jp = bbs_jump_to_index(x0, 12u, p, q);
  uint32_t br = bbs_barrett_step(x0, m, mu);
  uint32_t b_ok = bbs_is_blum_prime(p) & bbs_is_blum_prime(q);
  uint32_t sum = x0 ^ s1 ^ s2 ^ (uint32_t)b1 ^ (uint32_t)b2 ^ jp ^ br ^ b_ok ^
                 (uint32_t)(argv[0][0] == 0);
  return (int)(sum & 0x7fu);
}
