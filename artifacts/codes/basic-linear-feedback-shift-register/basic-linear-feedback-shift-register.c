#include <stddef.h>
#include <stdint.h>

// Contrasts Fibonacci vs Galois LFSRs, branch vs branchless feedback, and bit vs byte stepping.
uint16_t lfsr_fib16_taps(uint16_t state) {
  uint32_t s = state;
  uint32_t bit = ((s >> 0u) ^ (s >> 2u) ^ (s >> 3u) ^ (s >> 5u)) & 1u;
  return (uint16_t)((s >> 1u) | (bit << 15u));
}

uint16_t lfsr_fib16_shift_in(uint16_t state) {
  uint16_t fb = (uint16_t)(((state >> 15u) ^ (state >> 13u) ^ (state >> 12u) ^
                            (state >> 10u)) &
                           1u);
  return (uint16_t)((uint16_t)(state << 1u) | fb);
}

uint16_t lfsr_galois16_branch(uint16_t state, uint16_t poly) {
  uint16_t lsb = state & 1u;
  state >>= 1u;
  if (lsb != 0u)
    state ^= poly;
  return state;
}

uint16_t lfsr_galois16_branchless(uint16_t state, uint16_t poly) {
  uint16_t mask = (uint16_t)(0u - (state & 1u));
  state >>= 1u;
  return (uint16_t)(state ^ (poly & mask));
}

uint32_t lfsr_galois32_step(uint32_t state, uint32_t poly) {
  uint32_t mask = 0u - (state & 1u);
  state >>= 1u;
  return state ^ (poly & mask);
}

uint8_t lfsr_galois16_byte(uint16_t *state, uint16_t poly) {
  uint8_t out = 0u;
  for (uint32_t i = 0u; i < 8u; ++i) {
    out = (uint8_t)((out >> 1u) | (uint8_t)((*state & 1u) << 7u));
    *state = lfsr_galois16_branchless(*state, poly);
  }
  return out;
}

uint32_t lfsr_parity_reduce(uint32_t word) {
  word ^= word >> 16u;
  word ^= word >> 8u;
  word ^= word >> 4u;
  word ^= word >> 2u;
  word ^= word >> 1u;
  return word & 1u;
}

uint32_t lfsr_period_measure(uint16_t seed, uint16_t poly, uint32_t limit) {
  uint16_t s = seed == 0u ? 1u : seed;
  uint16_t start = s;
  for (uint32_t i = 1u; i <= limit; ++i) {
    s = lfsr_galois16_branchless(s, poly);
    if (s == start)
      return i;
  }
  return limit;
}

void lfsr_keystream_xor(const uint8_t *in, uint8_t *out, size_t len,
                        uint16_t seed, uint16_t poly) {
  uint16_t s = seed == 0u ? 1u : seed;
  for (size_t i = 0; i < len; ++i)
    out[i] = (uint8_t)(in[i] ^ lfsr_galois16_byte(&s, poly));
}

uint32_t lfsr_gold_code_step(uint16_t *g1, uint16_t *g2) {
  uint32_t s1 = *g1;
  uint32_t s2 = *g2;
  uint32_t b1 = s1 & 1u;
  uint32_t b2 = s2 & 1u;
  uint32_t fb1 = ((s1 >> 0u) ^ (s1 >> 7u)) & 1u;
  uint32_t fb2 = ((s2 >> 0u) ^ (s2 >> 1u) ^ (s2 >> 2u) ^ (s2 >> 4u) ^
                  (s2 >> 7u) ^ (s2 >> 8u)) &
                 1u;
  *g1 = (uint16_t)((s1 >> 1u) | (fb1 << 9u));
  *g2 = (uint16_t)((s2 >> 1u) | (fb2 << 9u));
  return b1 ^ b2;
}

uint16_t lfsr_reverse_bits16(uint16_t x) {
  uint16_t r = 0u;
  for (uint32_t i = 0u; i < 16u; ++i) {
    r = (uint16_t)(((uint32_t)r << 1u) | (uint32_t)(x & 1u));
    x >>= 1u;
  }
  return r;
}

int main(int argc, char **argv) {
  uint8_t src[32];
  uint8_t dst[32];
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 32u; ++i)
    src[i] = (uint8_t)((seed + (uint32_t)i * 9u) & 0xffu);
  uint16_t s16 = (uint16_t)((seed & 0xfffeu) | 1u);
  uint16_t poly16 = 0xb400u;
  uint16_t f1 = lfsr_fib16_taps(s16);
  uint16_t f2 = lfsr_fib16_shift_in(s16);
  uint16_t g1 = lfsr_galois16_branch(s16, poly16);
  uint16_t g2 = lfsr_galois16_branchless(s16, poly16);
  uint32_t g32 = lfsr_galois32_step(seed | 1u, 0x80200003u);
  uint16_t sb = s16;
  uint8_t byte_out = lfsr_galois16_byte(&sb, poly16);
  uint32_t par = lfsr_parity_reduce(g32 & 0xb400u);
  uint32_t per = lfsr_period_measure(s16, poly16, 1024u);
  lfsr_keystream_xor(src, dst, 32u, s16, poly16);
  uint16_t r1 = 0x3ffu, r2 = (uint16_t)((seed & 0x3feu) | 1u);
  uint32_t gold = 0u;
  for (uint32_t i = 0u; i < 16u; ++i)
    gold = (gold << 1u) | lfsr_gold_code_step(&r1, &r2);
  uint16_t rev = lfsr_reverse_bits16(g2);
  uint32_t sum = (uint32_t)(f1 ^ f2 ^ g1 ^ g2 ^ rev) ^ g32 ^ byte_out ^ par ^
                 per ^ gold ^ dst[31] ^ (uint32_t)(argv[0][0] == 0);
  return (int)(sum & 0x7fu);
}
