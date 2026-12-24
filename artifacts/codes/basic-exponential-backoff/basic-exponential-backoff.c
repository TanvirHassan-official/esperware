#include <stddef.h>
#include <stdint.h>

// Contrast: shift vs saturating multiply vs lookup table, full/equal/decorrelated jitter, CSMA/CD slot mask, loop vs geometric sum, deadline and AIMD.
uint32_t xorshift32_step(uint32_t state) {
  uint32_t x = state == 0u ? 0x6d2b79f5u : state;
  x ^= x << 13u;
  x ^= x >> 17u;
  x ^= x << 5u;
  return x;
}

uint32_t backoff_shift_clamp(uint32_t base, uint32_t attempt, uint32_t cap) {
  uint32_t shift = attempt > 31u ? 31u : attempt;
  uint64_t delay = (uint64_t)base << shift;
  return delay > (uint64_t)cap ? cap : (uint32_t)delay;
}

uint32_t backoff_mul_saturate(uint32_t base, uint32_t factor, uint32_t attempt,
                              uint32_t cap) {
  uint64_t delay = (uint64_t)base;
  if (delay >= (uint64_t)cap)
    return cap;
  for (uint32_t i = 0; i < attempt; ++i) {
    delay *= (uint64_t)factor;
    if (delay >= (uint64_t)cap)
      return cap;
  }
  return (uint32_t)delay;
}

uint32_t backoff_lookup_table(uint32_t attempt, uint32_t scale) {
  static const uint16_t k_mult[12] = {1u,  2u,  4u,   8u,   16u,   32u,
                                      64u, 128u, 256u, 512u, 1024u, 1024u};
  size_t idx = attempt < 11u ? (size_t)attempt : 11u;
  return (uint32_t)k_mult[idx] * scale;
}

uint32_t jitter_full(uint32_t base, uint32_t attempt, uint32_t cap,
                     uint32_t *rng) {
  uint32_t limit = backoff_shift_clamp(base, attempt, cap);
  *rng = xorshift32_step(*rng);
  if (limit == 0u)
    return 0u;
  return *rng % (limit + 1u);
}

uint32_t jitter_equal(uint32_t base, uint32_t attempt, uint32_t cap,
                      uint32_t *rng) {
  uint32_t limit = backoff_shift_clamp(base, attempt, cap);
  uint32_t half = limit >> 1u;
  *rng = xorshift32_step(*rng);
  return half + (*rng % (half + 1u));
}

uint32_t jitter_decorrelated(uint32_t base, uint32_t prev_delay, uint32_t cap,
                             uint32_t *rng) {
  uint64_t upper = (uint64_t)prev_delay * 3u;
  if (upper < (uint64_t)base)
    upper = (uint64_t)base;
  if (upper > (uint64_t)cap)
    upper = (uint64_t)cap;
  uint32_t span = (uint32_t)(upper - (uint64_t)base) + 1u;
  *rng = xorshift32_step(*rng);
  return base + (*rng % span);
}

uint32_t backoff_csmacd_slot(uint32_t attempt, uint32_t slot_time,
                             uint32_t *rng) {
  uint32_t k = attempt > 10u ? 10u : attempt;
  uint32_t mask = (1u << k) - 1u;
  *rng = xorshift32_step(*rng);
  return (*rng & mask) * slot_time;
}

uint64_t backoff_truncated_retry_sum(uint32_t base, uint32_t retries,
                                     uint32_t cap) {
  uint64_t total = 0;
  for (uint32_t i = 0; i < retries; ++i)
    total += (uint64_t)backoff_shift_clamp(base, i, cap);
  return total;
}

uint64_t backoff_geometric_sum(uint32_t base, uint32_t retries, uint32_t cap) {
  uint32_t uncapped = 0;
  uint64_t cur = (uint64_t)base;
  while (uncapped < retries && cur < (uint64_t)cap) {
    cur <<= 1u;
    ++uncapped;
  }
  uint64_t head = uncapped == 0u
                      ? 0u
                      : (uint64_t)base * ((UINT64_C(1) << uncapped) - 1u);
  uint64_t tail = (uint64_t)(retries - uncapped) * (uint64_t)cap;
  return head + tail;
}

uint32_t backoff_deadline_fit(uint32_t base, uint32_t cap, uint64_t budget) {
  uint64_t used = 0;
  uint32_t attempt = 0;
  while (attempt < 64u) {
    uint64_t d = (uint64_t)backoff_shift_clamp(base, attempt, cap);
    if (d > budget - used)
      break;
    used += d;
    ++attempt;
  }
  return attempt;
}

uint32_t backoff_additive_reset(const uint8_t *events, size_t count,
                                uint32_t base, uint32_t step, uint32_t cap) {
  uint32_t delay = base;
  for (size_t i = 0; i < count; ++i) {
    if (events[i] != 0u) {
      uint64_t doubled = (uint64_t)delay << 1u;
      delay = doubled > (uint64_t)cap ? cap : (uint32_t)doubled;
    } else if (delay > base + step) {
      delay -= step;
    } else {
      delay = base;
    }
  }
  return delay;
}

int main(int argc, char **argv) {
  uint8_t events[24];
  uint32_t rng = 0x13579bdfu ^ (uint32_t)argc ^
                 ((uint32_t)(unsigned char)argv[0][0] << 8u);
  uint32_t base = 10u + ((uint32_t)argc & 7u);
  uint32_t cap = 1000u;

  for (size_t i = 0; i < 24u; ++i) {
    rng = xorshift32_step(rng);
    events[i] = (uint8_t)(rng & 1u);
  }

  uint32_t attempt = 4u + ((uint32_t)argc & 7u);
  uint32_t r1 = backoff_mul_saturate(base, 3u, attempt, cap);
  uint32_t r2 = backoff_lookup_table(attempt, 5u);
  uint32_t r3 = jitter_full(base, attempt, cap, &rng);
  uint32_t r4 = jitter_equal(base, attempt, cap, &rng);
  uint32_t r5 = jitter_decorrelated(base, r3, cap, &rng);
  uint32_t r6 = backoff_csmacd_slot(attempt, 16u, &rng);
  uint64_t r7 = backoff_truncated_retry_sum(base, 12u, cap);
  uint64_t r8 = backoff_geometric_sum(base, 12u, cap);
  uint32_t r9 = backoff_deadline_fit(base, cap, 2500u);
  uint32_t r10 = backoff_additive_reset(events, 24u, base, 15u, cap);

  uint64_t acc = (uint64_t)r1 + r2 + r3 + r4 + r5 + r6 + r7 + r8 + r9 + r10;
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
