#include <stddef.h>
#include <stdint.h>

// Contrast: dot-product loops, activation shapes, online/batch/mini-batch/averaged/pocket/Adaline updates.
int32_t score_index(const int32_t *weights, int32_t bias, const int32_t *x,
                    size_t dims) {
  int64_t acc = bias;
  for (size_t d = 0; d < dims; ++d)
    acc += (int64_t)weights[d] * (int64_t)x[d];
  return (int32_t)acc;
}

int32_t score_pointer(const int32_t *weights, int32_t bias, const int32_t *x,
                      size_t dims) {
  int64_t acc = bias;
  const int32_t *end = weights + dims;
  while (weights != end)
    acc += (int64_t)*weights++ * (int64_t)*x++;
  return (int32_t)acc;
}

int32_t score_unrolled4(const int32_t *w, int32_t bias, const int32_t *x) {
  int64_t acc = bias;
  acc += (int64_t)w[0] * (int64_t)x[0];
  acc += (int64_t)w[1] * (int64_t)x[1];
  acc += (int64_t)w[2] * (int64_t)x[2];
  acc += (int64_t)w[3] * (int64_t)x[3];
  return (int32_t)acc;
}

int32_t activate_branch(int32_t score) {
  if (score >= 0)
    return 1;
  return -1;
}

int32_t activate_branchless(int32_t score) {
  return (int32_t)(score >= 0) * 2 - 1;
}

int32_t activate_ramp_clipped(int32_t score, int32_t limit) {
  int32_t low = score < -limit ? -limit : score;
  return low > limit ? limit : low;
}

size_t train_online(int32_t *weights, int32_t *bias, const int32_t *samples,
                    const int8_t *labels, size_t count, size_t dims,
                    int32_t step) {
  size_t updates = 0;
  for (size_t i = 0; i < count; ++i) {
    const int32_t *x = samples + i * dims;
    int32_t pred = activate_branch(score_index(weights, *bias, x, dims));
    if (pred != labels[i]) {
      for (size_t d = 0; d < dims; ++d)
        weights[d] += step * (int32_t)labels[i] * x[d];
      *bias += step * (int32_t)labels[i];
      ++updates;
    }
  }
  return updates;
}

size_t train_batch(int32_t *weights, int32_t *bias, const int32_t *samples,
                   const int8_t *labels, size_t count, size_t dims,
                   int32_t step) {
  int64_t dw[8] = {0};
  int64_t db = 0;
  size_t errors = 0;
  for (size_t i = 0; i < count; ++i) {
    const int32_t *x = samples + i * dims;
    int32_t pred = activate_branchless(score_pointer(weights, *bias, x, dims));
    if (pred != labels[i]) {
      for (size_t d = 0; d < dims; ++d)
        dw[d] += (int64_t)labels[i] * (int64_t)x[d];
      db += labels[i];
      ++errors;
    }
  }
  for (size_t d = 0; d < dims; ++d)
    weights[d] += (int32_t)((step * dw[d]) / (int64_t)count);
  *bias += (int32_t)((step * db) / (int64_t)count);
  return errors;
}

size_t train_mini_batch(int32_t *weights, int32_t *bias, const int32_t *samples,
                        const int8_t *labels, size_t count, size_t dims,
                        size_t batch_size, int32_t step) {
  size_t errors = 0;
  for (size_t start = 0; start < count; start += batch_size) {
    size_t len = count - start < batch_size ? count - start : batch_size;
    int64_t dw[8] = {0};
    int64_t db = 0;
    for (size_t j = 0; j < len; ++j) {
      const int32_t *x = samples + (start + j) * dims;
      int32_t pred = activate_branchless(score_unrolled4(weights, *bias, x));
      if (pred != labels[start + j]) {
        for (size_t d = 0; d < dims; ++d)
          dw[d] += (int64_t)labels[start + j] * (int64_t)x[d];
        db += labels[start + j];
        ++errors;
      }
    }
    for (size_t d = 0; d < dims; ++d)
      weights[d] += (int32_t)((step * dw[d]) / (int64_t)len);
    *bias += (int32_t)((step * db) / (int64_t)len);
  }
  return errors;
}

size_t train_averaged(int32_t *weights, int32_t *bias, int64_t *avg_w,
                      int64_t *avg_b, const int32_t *samples,
                      const int8_t *labels, size_t count, size_t dims) {
  size_t updates = 0;
  for (size_t i = 0; i < count; ++i) {
    const int32_t *x = samples + i * dims;
    if (activate_branchless(score_index(weights, *bias, x, dims)) !=
        labels[i]) {
      for (size_t d = 0; d < dims; ++d)
        weights[d] += (int32_t)labels[i] * x[d];
      *bias += (int32_t)labels[i];
      ++updates;
    }
    for (size_t d = 0; d < dims; ++d)
      avg_w[d] += weights[d];
    *avg_b += *bias;
  }
  return updates;
}

size_t eval_accuracy_pointer(const int32_t *weights, int32_t bias,
                             const int32_t *samples, const int8_t *labels,
                             size_t count, size_t dims) {
  size_t correct = 0;
  const int32_t *x = samples;
  for (size_t i = 0; i < count; ++i, x += dims) {
    int32_t pred = activate_branchless(score_pointer(weights, bias, x, dims));
    correct += (size_t)(pred == labels[i]);
  }
  return correct;
}

size_t train_pocket(int32_t *best_w, int32_t *best_b, int32_t *work_w,
                    int32_t *work_b, const int32_t *samples,
                    const int8_t *labels, size_t count, size_t dims) {
  size_t best_acc =
      eval_accuracy_pointer(best_w, *best_b, samples, labels, count, dims);
  for (size_t i = 0; i < count; ++i) {
    const int32_t *x = samples + i * dims;
    if (activate_branch(score_unrolled4(work_w, *work_b, x)) != labels[i]) {
      for (size_t d = 0; d < dims; ++d)
        work_w[d] += (int32_t)labels[i] * x[d];
      *work_b += (int32_t)labels[i];
      size_t acc =
          eval_accuracy_pointer(work_w, *work_b, samples, labels, count, dims);
      if (acc > best_acc) {
        best_acc = acc;
        for (size_t d = 0; d < dims; ++d)
          best_w[d] = work_w[d];
        *best_b = *work_b;
      }
    }
  }
  return best_acc;
}

int64_t train_adaline_lms(int32_t *weights, int32_t *bias,
                          const int32_t *samples, const int8_t *labels,
                          size_t count, size_t dims) {
  int64_t sq_err_sum = 0;
  for (size_t i = 0; i < count; ++i) {
    const int32_t *x = samples + i * dims;
    int32_t raw = score_index(weights, *bias, x, dims);
    int32_t target = (int32_t)labels[i] * 256;
    int64_t err = (int64_t)target - (int64_t)activate_ramp_clipped(raw, 1024);
    for (size_t d = 0; d < dims; ++d)
      weights[d] += (int32_t)((err * (int64_t)x[d]) / 2048);
    *bias += (int32_t)(err / 256);
    sq_err_sum += (err * err) / 256;
  }
  return sq_err_sum;
}

int main(int argc, char **argv) {
  int32_t samples[64 * 4];
  int8_t labels[64];
  int32_t w_on[4] = {0};
  int32_t w_ba[4] = {0};
  int32_t w_mb[4] = {0};
  int32_t w_av[4] = {0};
  int32_t w_pk[4] = {0};
  int32_t w_wk[4] = {0};
  int32_t w_ad[4] = {0};
  int64_t avg_w[4] = {0};
  int32_t b_on = 0, b_ba = 0, b_mb = 0, b_av = 0, b_pk = 0, b_wk = 0, b_ad = 0;
  int64_t avg_b = 0;
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < 64; ++i) {
    int32_t sum = 0;
    for (size_t d = 0; d < 4; ++d) {
      seed = seed * 1664525u + 1013904223u;
      int32_t v = (int32_t)((seed >> 16) & 0x1fu) - 16;
      samples[i * 4 + d] = v;
      sum += v * (d < 2 ? 1 : -1);
    }
    labels[i] = sum >= 0 ? 1 : -1;
  }

  uint64_t digest = 0;
  for (size_t ep = 0; ep < 3; ++ep) {
    digest = digest * 31u + train_online(w_on, &b_on, samples, labels, 64, 4, 1);
    digest = digest * 31u + train_batch(w_ba, &b_ba, samples, labels, 64, 4, 2);
    digest = digest * 31u +
             train_mini_batch(w_mb, &b_mb, samples, labels, 64, 4, 8, 2);
    digest = digest * 31u +
             train_averaged(w_av, &b_av, avg_w, &avg_b, samples, labels, 64, 4);
    digest = digest * 31u +
             train_pocket(w_pk, &b_pk, w_wk, &b_wk, samples, labels, 64, 4);
    digest =
        digest * 31u + (uint64_t)train_adaline_lms(w_ad, &b_ad, samples, labels, 64, 4);
  }
  digest = digest * 31u + eval_accuracy_pointer(w_on, b_on, samples, labels, 64, 4);
  digest = digest * 31u + eval_accuracy_pointer(w_ba, b_ba, samples, labels, 64, 4);
  digest = digest * 31u + eval_accuracy_pointer(w_mb, b_mb, samples, labels, 64, 4);
  digest = digest * 31u + (uint64_t)(avg_w[0] + avg_b);
  digest = digest * 31u + (uint64_t)w_ad[0];
  return (int)(digest & 0x7fu) + (argv[0][0] == 0);
}
