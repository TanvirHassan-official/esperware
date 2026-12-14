#include <stddef.h>
#include <stdint.h>

// Pointer vs reference-like use: by-value, by-pointer, out-parameter, and pointer-to-pointer.
uint32_t add_by_value(uint32_t a, uint32_t b) {
  return a + b;
}

void increment_by_pointer(uint32_t *value, uint32_t delta) {
  *value += delta;
}

void divmod_out_params(uint32_t n, uint32_t d, uint32_t *quot, uint32_t *rem) {
  *quot = n / d;
  *rem = n % d;
}

void swap_by_pointer(uint32_t *a, uint32_t *b) {
  uint32_t tmp = *a;
  *a = *b;
  *b = tmp;
}

const uint32_t *select_by_pointer_to_pointer(const uint32_t *const *slots,
                                             size_t count, size_t index) {
  return slots[index % count];
}

uint32_t sum_through_slots(const uint32_t *const *slots, size_t count) {
  uint32_t sum = 0;
  for (size_t i = 0; i < count; ++i)
    sum += *slots[i];
  return sum;
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;
  if (argv[0][0])
    seed += (unsigned char)argv[0][0];

  uint32_t values[8];
  for (size_t i = 0; i < 8; ++i)
    values[i] = seed * (uint32_t)(i + 1) + 3u;

  const uint32_t *slots[4];
  for (size_t i = 0; i < 4; ++i)
    slots[i] = &values[(i * 3 + (size_t)argc) % 8];

  uint32_t counter = values[0];
  increment_by_pointer(&counter, values[1]);

  uint32_t quot = 0;
  uint32_t rem = 0;
  divmod_out_params(values[2] + 1u, (values[3] & 7u) + 1u, &quot, &rem);

  uint32_t left = values[4];
  uint32_t right = values[5];
  swap_by_pointer(&left, &right);

  uint32_t total = add_by_value(values[6], values[7]);
  total += counter;
  total += quot + rem;
  total += left * 3u + right;
  total += *select_by_pointer_to_pointer(slots, 4, (size_t)argc);
  total += sum_through_slots(slots, 4);

  return (int)(total & 0x7fu) + (argv[0][0] == 0);
}
