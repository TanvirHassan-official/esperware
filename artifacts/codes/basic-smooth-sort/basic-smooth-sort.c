#include <stddef.h>
#include <stdint.h>

// leonardo[k] is the node count of a Leonardo tree of order k.
size_t leonardo_sift_down_loop(uint32_t *values, const size_t *leonardo,
                               size_t root, unsigned order) {
  uint32_t value = values[root];
  while (order >= 2u) {
    size_t right = root - 1;
    size_t left = right - leonardo[order - 2u];
    size_t child = left;
    unsigned child_order = order - 1u;
    if (values[right] > values[left]) {
      child = right;
      child_order = order - 2u;
    }
    if (values[child] <= value)
      break;
    values[root] = values[child];
    root = child;
    order = child_order;
  }
  values[root] = value;
  return root;
}

size_t leonardo_sift_down_tail(uint32_t *values, const size_t *leonardo,
                               size_t root, unsigned order) {
  if (order < 2u)
    return root;
  size_t right = root - 1;
  size_t left = right - leonardo[order - 2u];
  int take_right = values[right] > values[left];
  size_t child = take_right ? right : left;
  if (values[child] <= values[root])
    return root;
  uint32_t value = values[root];
  values[root] = values[child];
  values[child] = value;
  return leonardo_sift_down_tail(values, leonardo, child,
                                 order - (take_right ? 2u : 1u));
}

size_t leonardo_trinkle(uint32_t *values, const size_t *leonardo,
                        const unsigned *orders, size_t depth, size_t root) {
  uint32_t value = values[root];
  unsigned order = orders[--depth];
  while (depth > 0) {
    size_t stepson = root - leonardo[order];
    if (values[stepson] <= value)
      break;
    if (order >= 2u) {
      size_t right = root - 1;
      size_t left = right - leonardo[order - 2u];
      if (values[right] >= values[stepson] || values[left] >= values[stepson])
        break;
    }
    values[root] = values[stepson];
    root = stepson;
    order = orders[--depth];
  }
  values[root] = value;
  return leonardo_sift_down_loop(values, leonardo, root, order);
}

// The fixed order stack is sized for count <= 64.
uint32_t smooth_sort_order_stack(uint32_t *values, const size_t *leonardo,
                                 size_t count) {
  unsigned orders[16];
  size_t depth = 0;
  for (size_t i = 0; i < count; ++i) {
    if (depth >= 2 && orders[depth - 2] == orders[depth - 1] + 1u) {
      --depth;
      ++orders[depth - 1];
    } else {
      orders[depth] = depth > 0 && orders[depth - 1] == 1u ? 0u : 1u;
      ++depth;
    }
    leonardo_trinkle(values, leonardo, orders, depth, i);
  }
  for (size_t end = count; end > 1; --end) {
    unsigned order = orders[--depth];
    if (order >= 2u) {
      size_t right = end - 2;
      size_t left = right - leonardo[order - 2u];
      orders[depth++] = order - 1u;
      leonardo_trinkle(values, leonardo, orders, depth, left);
      orders[depth++] = order - 2u;
      leonardo_trinkle(values, leonardo, orders, depth, right);
    }
  }
  return count == 0 ? 0u : values[count / 2];
}

uint32_t leonardo_forest_mask(size_t count) {
  uint32_t mask = 0;
  for (size_t i = 0; i < count; ++i) {
    uint32_t lowest = mask & (0u - mask);
    if (mask & (lowest << 1))
      mask = (mask & ~(lowest | (lowest << 1))) | (lowest << 2);
    else
      mask |= (mask & 2u) ? 1u : 2u;
  }
  return mask;
}

int main(int argc, char **argv) {
  size_t leonardo[10] = {1, 1};
  for (size_t k = 2; k < 10; ++k)
    leonardo[k] = leonardo[k - 1] + leonardo[k - 2] + 1;

  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  uint32_t values[64];
  for (size_t i = 0; i < 64; ++i)
    values[i] = ((uint32_t)i * 37u + seed * 11u) % 101u;

  const unsigned orders[2] = {5u, 4u};
  size_t loop_slot = leonardo_sift_down_loop(values, leonardo, 14, orders[0]);
  size_t tail_slot =
      leonardo_sift_down_tail(values + 15, leonardo, 8, orders[1]);
  size_t trinkle_slot = leonardo_trinkle(values, leonardo, orders, 2, 23);
  uint32_t median = smooth_sort_order_stack(values, leonardo, 64);
  uint32_t mask = leonardo_forest_mask((size_t)(seed % 64u) + 1u);

  uint32_t slots = (uint32_t)(loop_slot + tail_slot + trinkle_slot);
  return (int)((median + values[0] + values[63] + slots + mask) & 0x7fu) +
         (argv[0][0] == 0);
}