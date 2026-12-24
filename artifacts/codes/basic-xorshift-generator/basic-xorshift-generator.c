#include <stddef.h>
#include <stdint.h>

typedef struct {
  uint32_t x;
  uint32_t y;
  uint32_t z;
  uint32_t w;
} Xor128State;

typedef struct {
  uint64_t s0;
  uint64_t s1;
} Xor128PlusState;

// Contrasts 32/64/128-bit xorshift state updates, star/plus output mixes, and seeding.
uint32_t xorshift32_nonzero_guard(uint32_t seed) {
  return seed == 0u ? 0x6d2b79f5u : seed;
}

uint32_t xorshift32_next(uint32_t *state) {
  uint32_t x = *state;
  x ^= x << 13u;
  x ^= x >> 17u;
  x ^= x << 5u;
  *state = x;
  return x;
}

uint64_t xorshift64_next(uint64_t *state) {
  uint64_t x = *state;
  x ^= x << 13u;
  x ^= x >> 7u;
  x ^= x << 17u;
  *state = x;
  return x;
}

uint64_t xorshift64star_next(uint64_t *state) {
  uint64_t x = *state;
  x ^= x >> 12u;
  x ^= x << 25u;
  x ^= x >> 27u;
  *state = x;
  return x * 0x2545f4914f6cdd1dull;
}

uint32_t xorshift128_next(Xor128State *s) {
  uint32_t t = s->w;
  uint32_t u = s->x;
  s->w = s->z;
  s->z = s->y;
  s->y = u;
  t ^= t << 11u;
  t ^= t >> 8u;
  s->x = t ^ u ^ (u >> 19u);
  return s->x;
}

uint64_t xorshift128plus_next(Xor128PlusState *s) {
  uint64_t s1 = s->s0;
  uint64_t s0 = s->s1;
  uint64_t result = s0 + s1;
  s->s0 = s0;
  s1 ^= s1 << 23u;
  s->s1 = s1 ^ s0 ^ (s1 >> 18u) ^ (s0 >> 5u);
  return result;
}

Xor128State xorshift128_seed_splitmix(uint64_t seed) {
  Xor128State out;
  uint64_t vals[2];
  for (size_t i = 0; i < 2u; ++i) {
    seed += 0x9e3779b97f4a7c15ull;
    uint64_t z = seed;
    z = (z ^ (z >> 30u)) * 0xbf58476d1ce4e5b9ull;
    z = (z ^ (z >> 27u)) * 0x94d049bb133111ebull;
    vals[i] = z ^ (z >> 31u);
  }
  out.x = (uint32_t)vals[0];
  out.y = (uint32_t)(vals[0] >> 32u);
  out.z = (uint32_t)vals[1];
  out.w = (uint32_t)(vals[1] >> 32u);
  return out;
}

void xorshift32_fill_stream(uint32_t seed, uint32_t *out, size_t count) {
  uint32_t s = xorshift32_nonzero_guard(seed);
  for (size_t i = 0; i < count; ++i)
    out[i] = xorshift32_next(&s);
}

uint32_t xorshift32_bit_count(const uint32_t *data, size_t count) {
  uint32_t bits = 0u;
  for (size_t i = 0; i < count; ++i) {
    uint32_t v = data[i];
    v = v - ((v >> 1u) & 0x55555555u);
    v = (v & 0x33333333u) + ((v >> 2u) & 0x33333333u);
    v = (v + (v >> 4u)) & 0x0f0f0f0fu;
    bits += (v * 0x01010101u) >> 24u;
  }
  return bits;
}

uint64_t xorshift64_jump_poly(uint64_t state, uint64_t jump_lo, uint64_t jump_hi) {
  uint64_t acc = 0ull;
  for (uint32_t b = 0u; b < 64u; ++b) {
    if (((jump_lo >> b) & 1ull) != 0ull)
      acc ^= state;
    (void)xorshift64_next(&state);
  }
  for (uint32_t b = 0u; b < 64u; ++b) {
    if (((jump_hi >> b) & 1ull) != 0ull)
      acc ^= state;
    (void)xorshift64_next(&state);
  }
  return acc;
}

uint32_t xorshift32_serial_xor(uint32_t seed, size_t steps) {
  uint32_t s = xorshift32_nonzero_guard(seed);
  uint32_t acc = 0u;
  for (size_t i = 0; i < steps; ++i)
    acc ^= xorshift32_next(&s);
  return acc;
}

int main(int argc, char **argv) {
  uint32_t stream[32];
  uint32_t seed32 = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];
  uint32_t s32 = xorshift32_nonzero_guard(seed32);
  uint32_t r1 = xorshift32_next(&s32);
  uint64_t s64 = ((uint64_t)s32 << 32u) | (uint64_t)xorshift32_nonzero_guard(seed32 + 1u);
  uint64_t r2 = xorshift64_next(&s64);
  uint64_t r3 = xorshift64star_next(&s64);
  Xor128State st128 = xorshift128_seed_splitmix(s64);
  uint32_t r4 = xorshift128_next(&st128);
  Xor128PlusState sp = {r2 | 1ull, r3 | 1ull};
  uint64_t r5 = xorshift128plus_next(&sp);
  xorshift32_fill_stream(seed32, stream, 32u);
  uint32_t pop = xorshift32_bit_count(stream, 32u);
  uint64_t jp = xorshift64_jump_poly(s64 | 1ull, 0x13579bdfull, 0x2468ace0ull);
  uint32_t sx = xorshift32_serial_xor(seed32, 32u);
  uint32_t sum = r1 ^ (uint32_t)(r2 ^ (r2 >> 32u)) ^
                 (uint32_t)(r3 ^ (r3 >> 32u)) ^ r4 ^
                 (uint32_t)(r5 ^ (r5 >> 32u)) ^ pop ^
                 (uint32_t)(jp ^ (jp >> 32u)) ^ sx ^
                 (uint32_t)(argv[0][0] == 0);
  return (int)(sum & 0x7fu);
}
