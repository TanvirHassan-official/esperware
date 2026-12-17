#include <stddef.h>
#include <stdint.h>

// Small records travel in registers; large records go through memory.
typedef struct {
  uint32_t lo;
  uint32_t hi;
} pair32;

typedef struct {
  uint64_t a;
  uint64_t b;
  uint64_t c;
  uint64_t d;
} quad64;

pair32 pair_swap_by_value(pair32 p) {
  pair32 swapped = {p.hi, p.lo};
  return swapped;
}

quad64 quad_make_by_value(uint64_t seed) {
  quad64 q;
  q.a = seed;
  q.b = seed * 3u + 1u;
  q.c = q.a ^ q.b;
  q.d = q.b + q.c;
  return q;
}

uint64_t quad_sum_by_value(quad64 q) { return q.a + q.b + q.c + q.d; }

uint64_t quad_sum_by_pointer(const quad64 *q) {
  return q->a + q->b + q->c + q->d;
}

uint64_t pair_sum_array(const pair32 *items, size_t count) {
  uint64_t sum = 0;
  for (size_t i = 0; i < count; ++i)
    sum += (uint64_t)items[i].lo + items[i].hi;
  return sum;
}

int main(int argc, char **argv) {
  uint32_t base = (uint32_t)(unsigned char)argv[0][0];
  uint32_t count = (uint32_t)argc;
  pair32 items[64];
  for (size_t i = 0; i < 64; ++i) {
    items[i].lo = (uint32_t)i * count + base;
    items[i].hi = (uint32_t)i ^ base;
  }

  pair32 swapped = pair_swap_by_value(items[5]);
  quad64 q = quad_make_by_value((uint64_t)count + base);

  uint64_t total = (uint64_t)swapped.lo * 3u + swapped.hi;
  total += quad_sum_by_value(q);
  total += quad_sum_by_pointer(&q);
  total += pair_sum_array(items, 64);
  return (int)(total & 0x7fu) + (argv[0][0] == 0);
}