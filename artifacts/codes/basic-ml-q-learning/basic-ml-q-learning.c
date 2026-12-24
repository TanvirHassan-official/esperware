#include <stddef.h>
#include <stdint.h>

// Contrast: max/argmax lowering, action selection, row/col layouts, Q-learning/SARSA/Expected/Double/trace.
int32_t max_action_branch(const int32_t *row, size_t actions) {
  int32_t best = row[0];
  for (size_t a = 1; a < actions; ++a) {
    if (row[a] > best)
      best = row[a];
  }
  return best;
}

int32_t max_action_branchless(const int32_t *row, size_t actions) {
  int32_t best = row[0];
  for (size_t a = 1; a < actions; ++a)
    best = row[a] > best ? row[a] : best;
  return best;
}

size_t argmax_action_branchless(const int32_t *row, size_t actions) {
  int32_t best = row[0];
  size_t best_idx = 0;
  for (size_t a = 1; a < actions; ++a) {
    int better = row[a] > best;
    best = better ? row[a] : best;
    best_idx = better ? a : best_idx;
  }
  return best_idx;
}

size_t select_action_epsilon_det(const int32_t *row, size_t actions,
                                 uint32_t *seed, uint32_t eps_pct) {
  *seed = *seed * 1664525u + 1013904223u;
  if (((*seed >> 16) % 100u) < eps_pct)
    return (*seed >> 8) % actions;
  return argmax_action_branchless(row, actions);
}

size_t select_action_boltzmann_q8(const int32_t *row, size_t actions,
                                  uint32_t *seed) {
  int32_t floor_q = row[0];
  for (size_t a = 1; a < actions; ++a)
    floor_q = row[a] < floor_q ? row[a] : floor_q;
  uint64_t total = 0;
  uint64_t weights[8];
  for (size_t a = 0; a < actions; ++a) {
    int64_t shifted = (int64_t)row[a] - (int64_t)floor_q + 64;
    weights[a] = (uint64_t)(shifted * shifted);
    total += weights[a];
  }
  *seed = *seed * 1664525u + 1013904223u;
  uint64_t pick = (uint64_t)(*seed >> 8) % (total ? total : 1u);
  uint64_t acc = 0;
  for (size_t a = 0; a < actions; ++a) {
    acc += weights[a];
    if (pick < acc)
      return a;
  }
  return actions - 1;
}

int32_t q_update_qlearning_row(int32_t *q_table, size_t state, size_t action,
                               int32_t reward_q8, size_t next_state,
                               int32_t alpha_q8, int32_t gamma_q8) {
  size_t idx = state * 4u + action;
  int32_t best_next = max_action_branch(q_table + next_state * 4u, 4);
  int64_t target = (int64_t)reward_q8 + ((int64_t)gamma_q8 * best_next) / 256;
  int64_t delta = target - (int64_t)q_table[idx];
  q_table[idx] += (int32_t)(((int64_t)alpha_q8 * delta) / 256);
  return q_table[idx];
}

int32_t q_update_qlearning_col(int32_t *q_col, size_t state, size_t action,
                               int32_t reward_q8, size_t next_state,
                               int32_t alpha_q8, int32_t gamma_q8) {
  int32_t row[4];
  for (size_t a = 0; a < 4; ++a)
    row[a] = q_col[a * 16u + next_state];
  int32_t best_next = max_action_branchless(row, 4);
  size_t idx = action * 16u + state;
  int64_t target = (int64_t)reward_q8 + ((int64_t)gamma_q8 * best_next) / 256;
  int64_t delta = target - (int64_t)q_col[idx];
  q_col[idx] += (int32_t)(((int64_t)alpha_q8 * delta) / 256);
  return q_col[idx];
}

int32_t q_update_sarsa_step(int32_t *q_table, size_t state, size_t action,
                            int32_t reward_q8, size_t next_state,
                            size_t next_action, int32_t alpha_q8,
                            int32_t gamma_q8) {
  size_t idx = state * 4u + action;
  int32_t next_q = q_table[next_state * 4u + next_action];
  int64_t target = (int64_t)reward_q8 + ((int64_t)gamma_q8 * next_q) / 256;
  int64_t delta = target - (int64_t)q_table[idx];
  q_table[idx] += (int32_t)(((int64_t)alpha_q8 * delta) / 256);
  return q_table[idx];
}

int32_t q_update_expected_sarsa(int32_t *q_table, size_t state, size_t action,
                                int32_t reward_q8, size_t next_state,
                                int32_t alpha_q8, int32_t gamma_q8,
                                int32_t eps_q8) {
  const int32_t *nrow = q_table + next_state * 4u;
  size_t greedy = argmax_action_branchless(nrow, 4);
  int64_t expected = 0;
  for (size_t a = 0; a < 4; ++a) {
    int64_t prob = eps_q8 / 4 + (a == greedy ? (256 - eps_q8) : 0);
    expected += prob * (int64_t)nrow[a];
  }
  expected /= 256;
  size_t idx = state * 4u + action;
  int64_t target = (int64_t)reward_q8 + ((int64_t)gamma_q8 * expected) / 256;
  int64_t delta = target - (int64_t)q_table[idx];
  q_table[idx] += (int32_t)(((int64_t)alpha_q8 * delta) / 256);
  return q_table[idx];
}

int32_t q_update_double_q(int32_t *q_a, int32_t *q_b, size_t state,
                          size_t action, int32_t reward_q8, size_t next_state,
                          int32_t alpha_q8, int32_t gamma_q8) {
  size_t idx = state * 4u + action;
  size_t best = argmax_action_branchless(q_a + next_state * 4u, 4);
  int32_t eval = q_b[next_state * 4u + best];
  int64_t target = (int64_t)reward_q8 + ((int64_t)gamma_q8 * eval) / 256;
  int64_t delta = target - (int64_t)q_a[idx];
  q_a[idx] += (int32_t)(((int64_t)alpha_q8 * delta) / 256);
  return q_a[idx];
}

int64_t q_update_eligibility_trace(int32_t *q_table, int32_t *trace,
                                   size_t entries, size_t active_idx,
                                   int32_t delta_q8, int32_t alpha_q8,
                                   int32_t decay_q8) {
  trace[active_idx] += 256;
  int64_t sum = 0;
  for (size_t i = 0; i < entries; ++i) {
    q_table[i] +=
        (int32_t)(((int64_t)alpha_q8 * delta_q8 * trace[i]) / (256 * 256));
    trace[i] = (int32_t)(((int64_t)trace[i] * decay_q8) / 256);
    sum += q_table[i];
  }
  return sum;
}

int32_t run_qlearning_episode(int32_t *q_table, size_t start_state,
                              uint32_t *seed) {
  size_t state = start_state & 15u;
  int32_t total = 0;
  for (size_t step = 0; step < 16; ++step) {
    size_t action = select_action_epsilon_det(q_table + state * 4u, 4, seed, 25);
    size_t row = state / 4u;
    size_t col = state % 4u;
    if (action == 0 && row > 0)
      --row;
    else if (action == 1 && row < 3)
      ++row;
    else if (action == 2 && col > 0)
      --col;
    else if (action == 3 && col < 3)
      ++col;
    size_t next = row * 4u + col;
    int32_t reward_q8 = next == 15u ? 2560 : -256;
    total += q_update_qlearning_row(q_table, state, action, reward_q8, next, 64,
                                    230);
    state = next;
    if (state == 15u)
      break;
  }
  return total;
}

int main(int argc, char **argv) {
  int32_t q_row[64], q_col[64], q_sarsa[64], q_exp[64], q_a[64], q_b[64];
  int32_t trace[64] = {0};
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < 64; ++i) {
    seed = seed * 1664525u + 1013904223u;
    int32_t init = (int32_t)((seed >> 16) & 0x7fu) - 64;
    q_row[i] = q_col[i] = q_sarsa[i] = q_exp[i] = q_a[i] = q_b[i] = init;
  }

  uint64_t digest = 0;
  for (size_t ep = 0; ep < 8; ++ep) {
    digest = digest * 31u + (uint64_t)run_qlearning_episode(q_row, ep, &seed);
    size_t s = (seed + ep) & 15u;
    size_t a = select_action_boltzmann_q8(q_sarsa + s * 4u, 4, &seed);
    size_t ns = (s + 1u) & 15u;
    int32_t r = ns == 15u ? 2560 : -256;
    size_t na = argmax_action_branchless(q_sarsa + ns * 4u, 4);
    digest = digest * 31u + (uint32_t)q_update_qlearning_col(q_col, s, a, r, ns, 64, 230);
    digest = digest * 31u + (uint32_t)q_update_sarsa_step(q_sarsa, s, a, r, ns, na, 64, 230);
    digest = digest * 31u + (uint32_t)q_update_expected_sarsa(q_exp, s, a, r, ns, 64, 230, 51);
    digest = digest * 31u + (uint32_t)q_update_double_q(q_a, q_b, s, a, r, ns, 64, 230);
    digest = digest * 31u + (uint64_t)q_update_eligibility_trace(q_row, trace, 64, s * 4u + a, r / 4, 32, 180);
  }
  for (size_t i = 0; i < 64; ++i)
    digest = digest * 31u + (uint32_t)q_row[i] + (uint32_t)q_col[i] +
             (uint32_t)q_exp[i] + (uint32_t)q_a[i];
  return (int)(digest & 0x7fu) + (argv[0][0] == 0);
}
