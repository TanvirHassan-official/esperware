#include <stddef.h>
#include <stdint.h>

// Contrasts power-of-two wraparound, prime modulus, Schrage, Mersenne fold, and jump-ahead.
uint32_t lcg_step_mod_pow2(uint32_t state) {
  return state * 1664525u + 1013904223u;
}

uint32_t lcg_step_mod_prime(uint32_t state) {
  uint64_t prod = (uint64_t)state * 48271ull;
  return (uint32_t)(prod % 2147483647ull);
}

uint32_t lcg_step_schrage(uint32_t state) {
  const uint32_t a = 48271u;
  const uint32_t m = 2147483647u;
  const uint32_t q = 44488u;
  const uint32_t r = 3399u;
  uint32_t hi = state / q;
  uint32_t lo = state - hi * q;
  int32_t t = (int32_t)(a * lo) - (int32_t)(r * hi);
  return t > 0 ? (uint32_t)t : (uint32_t)t + m;
}

uint32_t lcg_step_mersenne_fold(uint32_t state) {
  const uint32_t m = 0x7fffffffu;
  uint64_t prod = (uint64_t)state * 48271ull;
  uint32_t sum = (uint32_t)(prod & m) + (uint32_t)(prod >> 31u);
  if (sum >= m)
    sum -= m;
  return sum;
}

uint32_t lcg_jump_linear(uint32_t state, uint32_t steps) {
  for (uint32_t i = 0; i < steps; ++i)
    state = state * 1664525u + 1013904223u;
  return state;
}

uint32_t lcg_jump_ahead_pow(uint32_t state, uint32_t steps) {
  uint32_t acc_mult = 1u;
  uint32_t acc_plus = 0u;
  uint32_t cur_mult = 1664525u;
  uint32_t cur_plus = 1013904223u;
  while (steps > 0u) {
    if ((steps & 1u) != 0u) {
      acc_mult *= cur_mult;
      acc_plus = acc_plus * cur_mult + cur_plus;
    }
    cur_plus = (cur_mult + 1u) * cur_plus;
    cur_mult *= cur_mult;
    steps >>= 1u;
  }
  return acc_mult * state + acc_plus;
}

uint32_t lcg_high_bits(uint32_t *state) {
  *state = *state * 1664525u + 1013904223u;
  return *state >> 16u;
}

uint32_t lcg_bounded_modulo(uint32_t *state, uint32_t bound) {
  *state = *state * 1664525u + 1013904223u;
  return *state % bound;
}

uint32_t lcg_bounded_lemire(uint32_t *state, uint32_t bound) {
  *state = *state * 1664525u + 1013904223u;
  uint64_t wide = (uint64_t)(*state) * (uint64_t)bound;
  return (uint32_t)(wide >> 32u);
}

void lcg_fill_unrolled4(uint32_t *state, uint32_t *out, size_t count) {
  uint32_t s = *state;
  size_t i = 0;
  for (; i + 4u <= count; i += 4u) {
    s = s * 1664525u + 1013904223u;
    out[i] = s;
    s = s * 1664525u + 1013904223u;
    out[i + 1u] = s;
    s = s * 1664525u + 1013904223u;
    out[i + 2u] = s;
    s = s * 1664525u + 1013904223u;
    out[i + 3u] = s;
  }
  for (; i < count; ++i) {
    s = s * 1664525u + 1013904223u;
    out[i] = s;
  }
  *state = s;
}

uint32_t lcg_lowbit_changes(uint32_t state, size_t steps) {
  uint32_t prev = state & 1u;
  uint32_t flips = 0u;
  for (size_t i = 0; i < steps; ++i) {
    state = lcg_step_mod_pow2(state);
    uint32_t bit = state & 1u;
    flips += bit ^ prev;
    prev = bit;
  }
  return flips;
}

int main(int argc, char **argv) {
  uint32_t buf[32];
  uint32_t seed = ((uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0]) | 1u;
  uint32_t s1 = lcg_step_mod_pow2(seed);
  uint32_t s2 = lcg_step_mod_prime(seed);
  uint32_t s3 = lcg_step_schrage(seed);
  uint32_t s4 = lcg_step_mersenne_fold(seed);
  uint32_t jl = lcg_jump_linear(seed, 25u);
  uint32_t jp = lcg_jump_ahead_pow(seed, 25u);
  uint32_t st = seed;
  uint32_t hb = lcg_high_bits(&st);
  uint32_t bm = lcg_bounded_modulo(&st, 100u);
  uint32_t bl = lcg_bounded_lemire(&st, 100u);
  lcg_fill_unrolled4(&st, buf, 32u);
  uint32_t flips = lcg_lowbit_changes(seed, 32u);
  uint32_t sum = s1 ^ s2 ^ s3 ^ s4 ^ jl ^ jp ^ hb ^ bm ^ bl ^ flips ^ buf[31] ^
                 (uint32_t)(argv[0][0] == 0);
  return (int)(sum & 0x7fu);
}
