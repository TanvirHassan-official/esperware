#include <stdatomic.h>
#include <stdint.h>

static atomic_uint counter;
static atomic_uint published_value;

uint32_t relaxed_increment(void) {
  return atomic_fetch_add_explicit(&counter, 1, memory_order_relaxed);
}

uint32_t sequential_increment(void) {
  return atomic_fetch_add_explicit(&counter, 1, memory_order_seq_cst);
}

void publish_release(uint32_t value) {
  atomic_store_explicit(&published_value, value, memory_order_release);
}

uint32_t read_acquire(void) {
  return atomic_load_explicit(&published_value, memory_order_acquire);
}

void publish_seq_cst(uint32_t value) {
  atomic_store_explicit(&published_value, value, memory_order_seq_cst);
}

int compare_exchange(uint32_t *expected, uint32_t desired) {
  return atomic_compare_exchange_strong_explicit(&published_value, expected,
                                                 desired, memory_order_acq_rel,
                                                 memory_order_acquire);
}

int main(int argc, char **argv) {
  uint32_t value = (uint32_t)argc + (unsigned char)argv[0][0];
  publish_release(value);
  publish_seq_cst(value + 1);
  uint32_t expected = value + 1;
  compare_exchange(&expected, value + 2);
  return (int)((relaxed_increment() + sequential_increment() + read_acquire()) &
               0x7fu);
}
