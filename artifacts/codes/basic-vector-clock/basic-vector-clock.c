#include <stddef.h>
#include <stdint.h>

// Contrast: branch vs branchless vs fixed4 merge, early-exit vs xor-or equality, single-pass causal relation, matrix send/recv, sparse delta merge.
void vc_tick(uint32_t *vc, size_t self) { vc[self] += 1u; }

void vc_merge_loop(uint32_t *dst, const uint32_t *src, size_t n) {
  for (size_t i = 0; i < n; ++i) {
    if (src[i] > dst[i])
      dst[i] = src[i];
  }
}

void vc_merge_branchless(uint32_t *dst, const uint32_t *src, size_t n) {
  for (size_t i = 0; i < n; ++i) {
    uint32_t mask = (uint32_t)0 - (uint32_t)(src[i] > dst[i]);
    dst[i] = (dst[i] & ~mask) | (src[i] & mask);
  }
}

void vc_merge_fixed4(uint32_t *dst, const uint32_t *src) {
  if (src[0] > dst[0])
    dst[0] = src[0];
  if (src[1] > dst[1])
    dst[1] = src[1];
  if (src[2] > dst[2])
    dst[2] = src[2];
  if (src[3] > dst[3])
    dst[3] = src[3];
}

int vc_equal_branch(const uint32_t *a, const uint32_t *b, size_t n) {
  for (size_t i = 0; i < n; ++i) {
    if (a[i] != b[i])
      return 0;
  }
  return 1;
}

int vc_equal_xor_or(const uint32_t *a, const uint32_t *b, size_t n) {
  uint32_t diff = 0u;
  for (size_t i = 0; i < n; ++i)
    diff |= a[i] ^ b[i];
  return diff == 0u ? 1 : 0;
}

int vc_happens_before(const uint32_t *a, const uint32_t *b, size_t n) {
  uint32_t strict = 0u;
  for (size_t i = 0; i < n; ++i) {
    if (a[i] > b[i])
      return 0;
    if (a[i] < b[i])
      strict = 1u;
  }
  return (int)strict;
}

int vc_relation_single_pass(const uint32_t *a, const uint32_t *b, size_t n) {
  uint32_t lt = 0u;
  uint32_t gt = 0u;
  for (size_t i = 0; i < n; ++i) {
    lt |= (uint32_t)(a[i] < b[i]);
    gt |= (uint32_t)(a[i] > b[i]);
  }
  if (lt != 0u && gt != 0u)
    return 2;
  if (lt != 0u)
    return -1;
  if (gt != 0u)
    return 1;
  return 0;
}

int vc_are_concurrent(const uint32_t *a, const uint32_t *b, size_t n) {
  uint32_t lt = 0u;
  uint32_t gt = 0u;
  for (size_t i = 0; i < n; ++i) {
    lt |= (uint32_t)(a[i] < b[i]);
    gt |= (uint32_t)(a[i] > b[i]);
  }
  return (int)(lt & gt);
}

void vc_matrix_send_recv(uint32_t *clocks, size_t n_nodes, size_t src,
                         size_t dst) {
  uint32_t *sender = clocks + src * n_nodes;
  uint32_t *receiver = clocks + dst * n_nodes;
  vc_tick(sender, src);
  vc_merge_branchless(receiver, sender, n_nodes);
  vc_tick(receiver, dst);
}

uint32_t vc_count_concurrent_pairs(const uint32_t *events, size_t n_events,
                                   size_t n_nodes) {
  uint32_t pairs = 0u;
  for (size_t i = 0; i < n_events; ++i) {
    const uint32_t *a = events + i * n_nodes;
    for (size_t j = i + 1u; j < n_events; ++j) {
      const uint32_t *b = events + j * n_nodes;
      pairs += (uint32_t)vc_are_concurrent(a, b, n_nodes);
    }
  }
  return pairs;
}

void vc_merge_delta_sparse(uint32_t *dst, const uint8_t *nodes,
                           const uint32_t *vals, size_t delta_count) {
  for (size_t i = 0; i < delta_count; ++i) {
    size_t idx = (size_t)nodes[i];
    if (vals[i] > dst[idx])
      dst[idx] = vals[i];
  }
}

int main(int argc, char **argv) {
  const size_t n = 4u;
  uint32_t clocks[16];
  uint32_t scratch[4];
  uint32_t events[32];
  uint8_t delta_nodes[2];
  uint32_t delta_vals[2];
  uint32_t base = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < n * n; ++i)
    clocks[i] = (base + (uint32_t)i) & 3u;
  for (size_t i = 0; i < n; ++i)
    scratch[i] = clocks[i];

  vc_matrix_send_recv(clocks, n, 0u, 1u);
  vc_matrix_send_recv(clocks, n, 2u, 3u);
  vc_merge_loop(scratch, clocks + 4u, n);
  vc_merge_fixed4(scratch, clocks + 12u);

  delta_nodes[0] = 1u;
  delta_nodes[1] = 3u;
  delta_vals[0] = (base & 7u) + 5u;
  delta_vals[1] = (base & 3u) + 2u;
  vc_merge_delta_sparse(scratch, delta_nodes, delta_vals, 2u);

  for (size_t e = 0; e < 8u; ++e) {
    for (size_t c = 0; c < n; ++c)
      events[e * n + c] = clocks[((e + c) & 3u) * n + c] + (uint32_t)(e == c);
  }

  int eq1 = vc_equal_branch(clocks, scratch, n);
  int eq2 = vc_equal_xor_or(clocks + 4u, scratch, n);
  int hb = vc_happens_before(clocks, clocks + 4u, n);
  int rel = vc_relation_single_pass(clocks + 4u, clocks + 12u, n);
  uint32_t conc = vc_count_concurrent_pairs(events, 8u, n);

  uint32_t acc = conc + (uint32_t)(eq1 + eq2 + hb + rel + 2);
  for (size_t i = 0; i < n; ++i)
    acc += scratch[i] * (uint32_t)(i + 1u);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
