#include <stddef.h>
#include <stdint.h>

// Tuple-like results: register pair, out-parameter, packed integer, hidden return buffer.
typedef struct {
  uint32_t quot;
  uint32_t rem;
} DivMod;

typedef struct {
  uint64_t min;
  uint64_t max;
  uint64_t sum;
  uint64_t count;
} Stats;

DivMod divmod_struct_return(uint32_t n, uint32_t d) {
  DivMod result = {n / d, n % d};
  return result;
}

uint32_t divmod_out_param(uint32_t n, uint32_t d, uint32_t *rem) {
  *rem = n % d;
  return n / d;
}

uint64_t divmod_packed(uint32_t n, uint32_t d) {
  return ((uint64_t)(n % d) << 32) | (uint64_t)(n / d);
}

Stats stats_struct_return(const uint32_t *values, size_t count) {
  Stats stats = {UINT64_MAX, 0, 0, 0};
  for (size_t i = 0; i < count; ++i) {
    uint64_t v = values[i];
    if (v < stats.min)
      stats.min = v;
    if (v > stats.max)
      stats.max = v;
    stats.sum += v;
    stats.count += 1;
  }
  return stats;
}

int main(int argc, char **argv) {
  uint32_t values[64];
  for (size_t i = 0; i < 64; ++i)
    values[i] = (uint32_t)i * 7u + (uint32_t)argc;

  uint32_t n = 1000003u * (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  uint32_t d = (uint32_t)argc | 1u;

  DivMod pair = divmod_struct_return(n, d);
  uint32_t rem = 0;
  uint32_t quot = divmod_out_param(n, d, &rem);
  uint64_t packed = divmod_packed(n, d);
  Stats stats = stats_struct_return(values, 64);

  uint64_t total = (uint64_t)pair.quot + pair.rem + quot + rem + packed +
                   stats.min + stats.max + stats.sum + stats.count;
  return (int)(total & 0x7fu) + (argv[0][0] == 0);
}