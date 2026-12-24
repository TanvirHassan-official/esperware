#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>

typedef struct {
  uint64_t value;
} Message;

static atomic_bool ready = ATOMIC_VAR_INIT(false);
static uint64_t shared_payload;

static void *producer(void *argument) {
  const Message *message = argument;
  shared_payload = message->value;
  atomic_store_explicit(&ready, true, memory_order_release);
  return NULL;
}

int main(int argc, char **argv) {
  Message message = {.value = 0x123456789abcdef0ULL +
                              (unsigned char)argv[0][0] + (unsigned)argc};
  pthread_t thread;
  if (pthread_create(&thread, NULL, producer, &message) != 0)
    return 1;

  while (!atomic_load_explicit(&ready, memory_order_acquire)) {
  }

  uint64_t result = shared_payload;
  if (pthread_join(thread, NULL) != 0)
    return 2;
  return (int)(result & 0x7f);
}
