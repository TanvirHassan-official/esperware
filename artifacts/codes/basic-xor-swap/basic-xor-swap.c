#include <stddef.h>
#include <stdint.h>

// Contrasts XOR swap lowering against temp, add-sub, and branchless forms.
void xor_swap_pair(uint32_t *a, uint32_t *b) {
  if (a != b) {
    *a ^= *b;
    *b ^= *a;
    *a ^= *b;
  }
}

void xor_swap_unchecked(uint32_t *a, uint32_t *b) {
  *a ^= *b;
  *b ^= *a;
  *a ^= *b;
}

void temp_swap_pair(uint32_t *a, uint32_t *b) {
  uint32_t tmp = *a;
  *a = *b;
  *b = tmp;
}

void add_sub_swap_pair(uint32_t *a, uint32_t *b) {
  if (a != b) {
    *a += *b;
    *b = *a - *b;
    *a -= *b;
  }
}

void xor_swap_branchless_cond(uint32_t *a, uint32_t *b, uint32_t cond) {
  uint32_t mask = 0u - (uint32_t)(cond != 0u);
  uint32_t diff = (*a ^ *b) & mask;
  *a ^= diff;
  *b ^= diff;
}

void xor_swap_branch_cond(uint32_t *a, uint32_t *b, uint32_t cond) {
  if (cond != 0u && a != b) {
    *a ^= *b;
    *b ^= *a;
    *a ^= *b;
  }
}

void xor_swap_array_index(uint32_t *data, size_t count) {
  for (size_t i = 0; i < count / 2u; ++i) {
    size_t j = count - 1u - i;
    data[i] ^= data[j];
    data[j] ^= data[i];
    data[i] ^= data[j];
  }
}

void xor_swap_array_pointer(uint32_t *data, size_t count) {
  if (count < 2u)
    return;
  uint32_t *lo = data;
  uint32_t *hi = data + count - 1u;
  while (lo < hi) {
    *lo ^= *hi;
    *hi ^= *lo;
    *lo ^= *hi;
    ++lo;
    --hi;
  }
}

void xor_swap_masked_bits(uint32_t *a, uint32_t *b, uint32_t mask) {
  uint32_t diff = (*a ^ *b) & mask;
  *a ^= diff;
  *b ^= diff;
}

uint32_t xor_swap_adjacent_fields(uint32_t value, unsigned pos_a,
                                  unsigned pos_b, unsigned width) {
  uint32_t field_mask = (width >= 32u) ? 0xffffffffu : ((1u << width) - 1u);
  uint32_t diff = ((value >> pos_a) ^ (value >> pos_b)) & field_mask;
  return value ^ (diff << pos_a) ^ (diff << pos_b);
}

void xor_swap_triple_cycle(uint32_t *a, uint32_t *b, uint32_t *c) {
  if (a != b) {
    *a ^= *b;
    *b ^= *a;
    *a ^= *b;
  }
  if (b != c) {
    *b ^= *c;
    *c ^= *b;
    *b ^= *c;
  }
}

void xor_swap_slice_blocks(uint32_t *left, uint32_t *right, size_t len) {
  for (size_t i = 0; i < len; ++i) {
    uint32_t diff = left[i] ^ right[i];
    left[i] ^= diff;
    right[i] ^= diff;
  }
}

int main(int argc, char **argv) {
  uint32_t a = (uint32_t)argc * 0x9e3779b1u + (unsigned char)argv[0][0];
  uint32_t b = a ^ 0x5f3759dfu;
  uint32_t c = (a << 3) | (b >> 5);
  uint32_t arr[16];
  for (size_t i = 0; i < 16u; ++i)
    arr[i] = (a + (uint32_t)(i * 17u)) ^ (b >> (i & 7u));

  xor_swap_pair(&a, &b);
  xor_swap_unchecked(&b, &c);
  temp_swap_pair(&a, &c);
  add_sub_swap_pair(&a, &b);
  xor_swap_branchless_cond(&a, &b, (uint32_t)argc & 1u);
  xor_swap_branch_cond(&b, &c, (uint32_t)argc & 2u);
  xor_swap_array_index(arr, 16u);
  xor_swap_array_pointer(arr, 16u);
  xor_swap_masked_bits(&a, &c, 0x0f0f0f0fu);
  uint32_t swapped_fields = xor_swap_adjacent_fields(a, 0u, 8u, 8u);
  xor_swap_triple_cycle(&a, &b, &c);
  xor_swap_slice_blocks(arr, arr + 8u, 8u);

  uint32_t acc = a ^ b ^ c ^ swapped_fields;
  for (size_t i = 0; i < 16u; ++i)
    acc ^= arr[i] + (uint32_t)i;
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
