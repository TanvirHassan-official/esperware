#include <stddef.h>
#include <stdint.h>

struct lamport_event {
  uint32_t time;
  uint32_t node;
};

struct lamport_op {
  uint8_t kind;
  uint8_t src;
  uint8_t dst;
  uint8_t msg_id;
};

// Contrast: branch vs branchless vs saturating merge, unrolled batch fold, total-order sort, causal trace replay and verification.
uint32_t clock_tick(uint32_t local) { return local + 1u; }

uint32_t clock_merge_branch(uint32_t local, uint32_t remote) {
  uint32_t max_t = local > remote ? local : remote;
  return max_t + 1u;
}

uint32_t clock_merge_branchless(uint32_t local, uint32_t remote) {
  uint32_t mask = (uint32_t)0 - (uint32_t)(remote > local);
  uint32_t max_t = (local & ~mask) | (remote & mask);
  return max_t + 1u;
}

uint32_t clock_merge_saturate(uint32_t local, uint32_t remote) {
  uint32_t max_t = local > remote ? local : remote;
  return max_t == UINT32_MAX ? UINT32_MAX : max_t + 1u;
}

int clock_compare_total(struct lamport_event a, struct lamport_event b) {
  if (a.time != b.time)
    return a.time < b.time ? -1 : 1;
  if (a.node != b.node)
    return a.node < b.node ? -1 : 1;
  return 0;
}

int clock_happens_before_strict(struct lamport_event a,
                                struct lamport_event b) {
  return a.time < b.time ? 1 : 0;
}

uint32_t clock_sync_send_recv(uint32_t *clocks, size_t src, size_t dst) {
  clocks[src] = clock_tick(clocks[src]);
  uint32_t msg_ts = clocks[src];
  clocks[dst] = clock_merge_branchless(clocks[dst], msg_ts);
  return msg_ts;
}

uint32_t clock_batch_recv_array(uint32_t local, const uint32_t *incoming,
                                size_t count) {
  uint32_t best = local;
  for (size_t i = 0; i < count; ++i) {
    if (incoming[i] > best)
      best = incoming[i];
  }
  return best + 1u;
}

uint32_t clock_batch_recv_unrolled(uint32_t local, const uint32_t *incoming,
                                   size_t count) {
  uint32_t m0 = local;
  uint32_t m1 = 0u;
  uint32_t m2 = 0u;
  uint32_t m3 = 0u;
  size_t i = 0;
  for (; i + 4u <= count; i += 4u) {
    if (incoming[i] > m0)
      m0 = incoming[i];
    if (incoming[i + 1u] > m1)
      m1 = incoming[i + 1u];
    if (incoming[i + 2u] > m2)
      m2 = incoming[i + 2u];
    if (incoming[i + 3u] > m3)
      m3 = incoming[i + 3u];
  }
  uint32_t a = m0 > m1 ? m0 : m1;
  uint32_t b = m2 > m3 ? m2 : m3;
  uint32_t best = a > b ? a : b;
  for (; i < count; ++i) {
    if (incoming[i] > best)
      best = incoming[i];
  }
  return best + 1u;
}

uint32_t clock_trace_simulate(const struct lamport_op *ops, size_t op_count,
                              uint32_t *clocks, size_t n_nodes,
                              uint32_t *msg_ts) {
  uint32_t checksum = 0;
  for (size_t i = 0; i < op_count; ++i) {
    uint8_t s = ops[i].src;
    uint8_t d = ops[i].dst;
    uint8_t m = ops[i].msg_id;
    if (ops[i].kind == 0u) {
      clocks[s] = clock_tick(clocks[s]);
      checksum += clocks[s];
    } else if (ops[i].kind == 1u) {
      clocks[s] = clock_tick(clocks[s]);
      msg_ts[m] = clocks[s];
      checksum += msg_ts[m];
    } else {
      clocks[d] = clock_merge_branch(clocks[d], msg_ts[m]);
      checksum += clocks[d];
    }
  }
  for (size_t n = 0; n < n_nodes; ++n)
    checksum += clocks[n] * (uint32_t)(n + 1u);
  return checksum;
}

void clock_sort_events_insertion(struct lamport_event *events, size_t count) {
  for (size_t i = 1u; i < count; ++i) {
    struct lamport_event key = events[i];
    size_t j = i;
    while (j > 0u && clock_compare_total(events[j - 1u], key) > 0) {
      events[j] = events[j - 1u];
      --j;
    }
    events[j] = key;
  }
}

int clock_is_valid_causal_order(const uint32_t *send_ts,
                                const uint32_t *recv_ts, size_t count) {
  for (size_t i = 0; i < count; ++i) {
    if (recv_ts[i] <= send_ts[i])
      return 0;
  }
  return 1;
}

int main(int argc, char **argv) {
  uint32_t clocks[8];
  uint32_t msg_ts[16];
  uint32_t send_ts[8];
  uint32_t recv_ts[8];
  uint32_t incoming[18];
  struct lamport_op ops[24];
  struct lamport_event events[8];
  uint32_t base = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < 8u; ++i)
    clocks[i] = (base + (uint32_t)i) & 7u;
  for (size_t i = 0; i < 16u; ++i)
    msg_ts[i] = 0u;
  for (size_t i = 0; i < 18u; ++i)
    incoming[i] = ((base * 3u + (uint32_t)i * 7u) & 31u);

  for (size_t i = 0; i < 8u; ++i) {
    ops[i].kind = 1u;
    ops[i].src = (uint8_t)(i & 7u);
    ops[i].dst = (uint8_t)((i + 1u) & 7u);
    ops[i].msg_id = (uint8_t)i;
    ops[i + 8u].kind = 2u;
    ops[i + 8u].src = (uint8_t)(i & 7u);
    ops[i + 8u].dst = (uint8_t)((i + 1u) & 7u);
    ops[i + 8u].msg_id = (uint8_t)i;
    ops[i + 16u].kind = 0u;
    ops[i + 16u].src = (uint8_t)((i + 3u) & 7u);
    ops[i + 16u].dst = 0u;
    ops[i + 16u].msg_id = 0u;
  }

  uint32_t sum = clock_trace_simulate(ops, 24u, clocks, 8u, msg_ts);
  uint32_t hop = clock_sync_send_recv(clocks, 0u, 3u);
  uint32_t sat = clock_merge_saturate(UINT32_MAX - 1u, base);
  uint32_t b1 = clock_batch_recv_array(clocks[1], incoming, 18u);
  uint32_t b2 = clock_batch_recv_unrolled(clocks[2], incoming, 18u);

  for (size_t i = 0; i < 8u; ++i) {
    send_ts[i] = msg_ts[i];
    recv_ts[i] = msg_ts[i] + 1u + (uint32_t)(i & 3u);
    events[i].time = clocks[i];
    events[i].node = (uint32_t)i;
  }
  clock_sort_events_insertion(events, 8u);
  int valid = clock_is_valid_causal_order(send_ts, recv_ts, 8u);
  int hb = clock_happens_before_strict(events[0], events[7]);

  uint32_t acc = sum + hop + sat + b1 + b2 + (uint32_t)valid + (uint32_t)hb +
                 events[3].time + events[3].node;
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
