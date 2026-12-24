#include <stdint.h>

// Disjoint-set union contrasts iterative path halving against recursive full path compression.
typedef struct union_find {
  uint32_t parent[64];
  uint32_t rank[64];
} union_find;

void uf_init(union_find *uf, uint32_t count) {
  uint32_t n = count < 64u ? count : 64u;
  for (uint32_t i = 0u; i < n; ++i) {
    uf->parent[i] = i;
    uf->rank[i] = 0u;
  }
}

uint32_t uf_find_halving(union_find *uf, uint32_t x) {
  while (uf->parent[x] != x) {
    uf->parent[x] = uf->parent[uf->parent[x]];
    x = uf->parent[x];
  }
  return x;
}

uint32_t uf_find_recursive(union_find *uf, uint32_t x) {
  if (uf->parent[x] != x)
    uf->parent[x] = uf_find_recursive(uf, uf->parent[x]);
  return uf->parent[x];
}

int uf_unite(union_find *uf, uint32_t a, uint32_t b) {
  uint32_t ra = uf_find_halving(uf, a);
  uint32_t rb = uf_find_halving(uf, b);
  if (ra == rb)
    return 0;
  if (uf->rank[ra] < uf->rank[rb]) {
    uf->parent[ra] = rb;
  } else if (uf->rank[ra] > uf->rank[rb]) {
    uf->parent[rb] = ra;
  } else {
    uf->parent[rb] = ra;
    uf->rank[ra] += 1u;
  }
  return 1;
}

uint32_t uf_count_components(union_find *uf, uint32_t count) {
  uint32_t n = count < 64u ? count : 64u;
  uint32_t roots = 0u;
  for (uint32_t i = 0u; i < n; ++i) {
    if (uf_find_recursive(uf, i) == i)
      roots += 1u;
  }
  return roots;
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;
  if (argv[0][0])
    seed += (uint32_t)(unsigned char)argv[0][0];

  union_find uf;
  uf_init(&uf, 64u);

  int merges = 0;
  for (uint32_t i = 0u; i < 48u; ++i) {
    uint32_t a = (i * 11u + seed) % 64u;
    uint32_t b = (i * 23u + seed + 7u) % 64u;
    merges += uf_unite(&uf, a, b);
  }

  uint32_t comps = uf_count_components(&uf, 64u);
  uint32_t rep = uf_find_halving(&uf, seed % 64u);
  uint32_t result = (uint32_t)merges + comps + rep;
  return (int)(result & 0x7fu) + (argv[0][0] == 0);
}
