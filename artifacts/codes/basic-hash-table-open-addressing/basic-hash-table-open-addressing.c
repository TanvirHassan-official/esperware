#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define CAPACITY 64u
#define MASK (CAPACITY - 1u)

enum slot_state { SLOT_EMPTY, SLOT_FULL, SLOT_DELETED };

struct hash_table {
  uint32_t keys[CAPACITY];
  uint8_t states[CAPACITY];
};

static uint32_t home_slot(uint32_t key) {
  return (key * UINT32_C(2654435769)) >> 26;
}

static uint32_t probe_distance(uint32_t key, uint32_t slot) {
  return (slot - home_slot(key)) & MASK;
}

uint32_t linear_probe_insert(struct hash_table *table, uint32_t key) {
  uint32_t slot = home_slot(key);
  uint32_t target = CAPACITY;
  for (uint32_t probe = 0; probe < CAPACITY; ++probe) {
    if (table->states[slot] == SLOT_FULL && table->keys[slot] == key)
      return slot + 1u;
    if (table->states[slot] != SLOT_FULL && target == CAPACITY)
      target = slot;
    if (table->states[slot] == SLOT_EMPTY)
      break;
    slot = (slot + 1u) & MASK;
  }
  if (target == CAPACITY)
    return 0;
  table->keys[target] = key;
  table->states[target] = SLOT_FULL;
  return target + 1u;
}

uint32_t linear_probe_find(const struct hash_table *table, uint32_t key) {
  uint32_t slot = home_slot(key);
  for (uint32_t probe = 0; probe < CAPACITY; ++probe) {
    if (table->states[slot] == SLOT_EMPTY)
      break;
    if (table->states[slot] == SLOT_FULL && table->keys[slot] == key)
      return slot + 1u;
    slot = (slot + 1u) & MASK;
  }
  return 0;
}

uint32_t quadratic_probe_insert(struct hash_table *table, uint32_t key) {
  uint32_t slot = home_slot(key);
  // Triangular steps visit every slot when capacity is a power of two.
  for (uint32_t step = 1; step <= CAPACITY; ++step) {
    if (table->states[slot] == SLOT_EMPTY) {
      table->keys[slot] = key;
      table->states[slot] = SLOT_FULL;
      return step;
    }
    if (table->keys[slot] == key)
      return step;
    slot = (slot + step) & MASK;
  }
  return 0;
}

uint32_t double_hash_insert(struct hash_table *table, uint32_t key) {
  uint32_t slot = home_slot(key);
  // An odd stride is coprime with the power-of-two capacity.
  uint32_t stride = ((key ^ (key >> 16)) & MASK) | 1u;
  for (uint32_t probe = 1; probe <= CAPACITY; ++probe) {
    if (table->states[slot] == SLOT_EMPTY) {
      table->keys[slot] = key;
      table->states[slot] = SLOT_FULL;
      return probe;
    }
    if (table->keys[slot] == key)
      return probe;
    slot = (slot + stride) & MASK;
  }
  return 0;
}

bool robin_hood_insert(struct hash_table *table, uint32_t key) {
  uint32_t slot = home_slot(key);
  uint32_t distance = 0;
  for (uint32_t probe = 0; probe < CAPACITY; ++probe) {
    if (table->states[slot] == SLOT_EMPTY) {
      table->keys[slot] = key;
      table->states[slot] = SLOT_FULL;
      return true;
    }
    if (table->keys[slot] == key)
      return true;
    uint32_t resident = probe_distance(table->keys[slot], slot);
    if (resident < distance) {
      uint32_t evicted = table->keys[slot];
      table->keys[slot] = key;
      key = evicted;
      distance = resident;
    }
    slot = (slot + 1u) & MASK;
    ++distance;
  }
  return false;
}

uint32_t robin_hood_find(const struct hash_table *table, uint32_t key) {
  uint32_t slot = home_slot(key);
  for (uint32_t distance = 0; distance < CAPACITY; ++distance) {
    if (table->states[slot] == SLOT_EMPTY ||
        probe_distance(table->keys[slot], slot) < distance)
      break;
    if (table->keys[slot] == key)
      return slot + 1u;
    slot = (slot + 1u) & MASK;
  }
  return 0;
}

bool tombstone_erase(struct hash_table *table, uint32_t key) {
  uint32_t found = linear_probe_find(table, key);
  if (found == 0)
    return false;
  table->states[found - 1u] = SLOT_DELETED;
  return true;
}

bool backward_shift_erase(struct hash_table *table, uint32_t key) {
  uint32_t found = robin_hood_find(table, key);
  if (found == 0)
    return false;
  uint32_t hole = found - 1u;
  for (uint32_t probe = 1; probe < CAPACITY; ++probe) {
    uint32_t next = (hole + 1u) & MASK;
    if (table->states[next] == SLOT_EMPTY ||
        probe_distance(table->keys[next], next) == 0)
      break;
    table->keys[hole] = table->keys[next];
    hole = next;
  }
  table->states[hole] = SLOT_EMPTY;
  return true;
}

int main(int argc, char **argv) {
  struct hash_table linear = {{0}, {0}};
  struct hash_table quadratic = {{0}, {0}};
  struct hash_table doubled = {{0}, {0}};
  struct hash_table robin = {{0}, {0}};
  uint32_t seed = (uint32_t)argc + (unsigned char)argv[0][0];
  uint32_t total = 0;

  for (uint32_t i = 0; i < 48u; ++i) {
    uint32_t key = seed + i * 37u;
    total += linear_probe_insert(&linear, key);
    total += quadratic_probe_insert(&quadratic, key);
    total += double_hash_insert(&doubled, key);
    total += robin_hood_insert(&robin, key);
  }

  for (uint32_t i = 0; i < 48u; i += 3u) {
    uint32_t key = seed + i * 37u;
    total += tombstone_erase(&linear, key);
    total += backward_shift_erase(&robin, key);
  }

  for (uint32_t i = 0; i < 64u; ++i) {
    uint32_t key = seed + i * 37u;
    total += linear_probe_find(&linear, key);
    total += robin_hood_find(&robin, key);
  }

  return (int)(total & 0x7fu) + (argv[0][0] == 0);
}