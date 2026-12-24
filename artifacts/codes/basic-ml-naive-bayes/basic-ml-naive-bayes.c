#include <stddef.h>
#include <stdint.h>

struct bernoulli_nb {
  uint32_t class_count[2];
  uint32_t feat_on[2][4];
  uint32_t feat_off[2][4];
};

struct multi_nb {
  uint32_t class_count[4];
  uint32_t feat_sum[4][4];
  uint32_t total_words[4];
};

struct gauss_nb {
  uint32_t class_count[2];
  int32_t mean[2][4];
  int32_t var[2][4];
};

// Contrast: Bernoulli/multinomial/Gaussian models, branch/branchless fit, product/log/LUT scoring.
int32_t log2_q8(uint32_t value) {
  if (value == 0)
    return 0;
  uint32_t msb = 0;
  uint32_t tmp = value;
  while (tmp > 1u) {
    tmp >>= 1u;
    ++msb;
  }
  uint32_t base = 1u << msb;
  uint32_t frac = ((value - base) << 8u) >> msb;
  return (int32_t)((msb << 8u) + frac);
}

void fit_bernoulli_branch(struct bernoulli_nb *model, const uint8_t *features,
                          const uint8_t *labels, size_t count) {
  for (size_t i = 0; i < count; ++i) {
    uint8_t c = labels[i] & 1u;
    ++model->class_count[c];
    for (size_t f = 0; f < 4; ++f) {
      if (features[i * 4u + f])
        ++model->feat_on[c][f];
      else
        ++model->feat_off[c][f];
    }
  }
}

void fit_bernoulli_branchless(struct bernoulli_nb *model,
                              const uint8_t *features, const uint8_t *labels,
                              size_t count) {
  for (size_t i = 0; i < count; ++i) {
    uint8_t c = labels[i] & 1u;
    ++model->class_count[c];
    for (size_t f = 0; f < 4; ++f) {
      uint32_t on = (uint32_t)(features[i * 4u + f] != 0u);
      model->feat_on[c][f] += on;
      model->feat_off[c][f] += 1u - on;
    }
  }
}

uint8_t predict_bernoulli_product(const struct bernoulli_nb *model,
                                  const uint8_t features[4]) {
  uint64_t score[2];
  for (size_t c = 0; c < 2; ++c) {
    uint64_t prod = (uint64_t)model->class_count[c] + 1u;
    uint32_t denom = model->class_count[c] + 2u;
    for (size_t f = 0; f < 4; ++f) {
      uint32_t num =
          (features[f] ? model->feat_on[c][f] : model->feat_off[c][f]) + 1u;
      prod *= (num * 1024u) / denom;
    }
    score[c] = prod;
  }
  return (uint8_t)(score[1] > score[0]);
}

uint8_t predict_bernoulli_log(const struct bernoulli_nb *model,
                              const uint8_t features[4]) {
  int32_t score[2];
  for (size_t c = 0; c < 2; ++c) {
    int32_t acc = log2_q8(model->class_count[c] + 1u);
    int32_t log_denom = log2_q8(model->class_count[c] + 2u);
    for (size_t f = 0; f < 4; ++f) {
      uint32_t num =
          (features[f] ? model->feat_on[c][f] : model->feat_off[c][f]) + 1u;
      acc += log2_q8(num) - log_denom;
    }
    score[c] = acc;
  }
  return (uint8_t)(score[1] > score[0]);
}

uint8_t predict_bernoulli_log_odds_lut(const struct bernoulli_nb *model,
                                       const uint8_t features[4]) {
  int32_t lut[4][2];
  for (size_t f = 0; f < 4; ++f) {
    lut[f][0] = log2_q8(model->feat_off[1][f] + 1u) -
                log2_q8(model->feat_off[0][f] + 1u);
    lut[f][1] =
        log2_q8(model->feat_on[1][f] + 1u) - log2_q8(model->feat_on[0][f] + 1u);
  }
  int32_t odds = log2_q8(model->class_count[1] + 1u) -
                 log2_q8(model->class_count[0] + 1u) +
                 4 * (log2_q8(model->class_count[0] + 2u) -
                      log2_q8(model->class_count[1] + 2u));
  for (size_t f = 0; f < 4; ++f)
    odds += lut[f][features[f] != 0u];
  return (uint8_t)(odds > 0);
}

void fit_multinomial(struct multi_nb *model, const uint8_t *counts,
                     const uint8_t *labels, size_t n) {
  for (size_t i = 0; i < n; ++i) {
    uint8_t c = labels[i] & 3u;
    ++model->class_count[c];
    for (size_t f = 0; f < 4; ++f) {
      uint32_t val = counts[i * 4u + f];
      model->feat_sum[c][f] += val;
      model->total_words[c] += val;
    }
  }
}

uint8_t predict_multiclass_argmax(const int32_t *scores, size_t classes) {
  int32_t best = scores[0];
  uint8_t best_id = 0;
  for (size_t c = 1; c < classes; ++c) {
    int better = scores[c] > best;
    best = better ? scores[c] : best;
    best_id = better ? (uint8_t)c : best_id;
  }
  return best_id;
}

uint8_t predict_multinomial_log(const struct multi_nb *model,
                                const uint8_t counts[4]) {
  int32_t scores[4];
  for (size_t c = 0; c < 4; ++c) {
    int32_t acc = log2_q8(model->class_count[c] + 1u);
    int32_t log_denom = log2_q8(model->total_words[c] + 4u);
    for (size_t f = 0; f < 4; ++f)
      acc += (int32_t)counts[f] * (log2_q8(model->feat_sum[c][f] + 1u) - log_denom);
    scores[c] = acc;
  }
  return predict_multiclass_argmax(scores, 4);
}

void fit_gaussian_two_pass(struct gauss_nb *model, const int32_t *values,
                           const uint8_t *labels, size_t n) {
  int64_t sum[2][4] = {{0}};
  int64_t sq[2][4] = {{0}};
  for (size_t i = 0; i < n; ++i) {
    uint8_t c = labels[i] & 1u;
    ++model->class_count[c];
    for (size_t f = 0; f < 4; ++f)
      sum[c][f] += values[i * 4u + f];
  }
  for (size_t c = 0; c < 2; ++c) {
    int64_t denom = (int64_t)(model->class_count[c] ? model->class_count[c] : 1u);
    for (size_t f = 0; f < 4; ++f)
      model->mean[c][f] = (int32_t)(sum[c][f] / denom);
  }
  for (size_t i = 0; i < n; ++i) {
    uint8_t c = labels[i] & 1u;
    for (size_t f = 0; f < 4; ++f) {
      int64_t diff = (int64_t)values[i * 4u + f] - (int64_t)model->mean[c][f];
      sq[c][f] += diff * diff;
    }
  }
  for (size_t c = 0; c < 2; ++c) {
    int64_t denom = (int64_t)(model->class_count[c] ? model->class_count[c] : 1u);
    for (size_t f = 0; f < 4; ++f) {
      int32_t v = (int32_t)(sq[c][f] / denom);
      model->var[c][f] = v < 1 ? 1 : v;
    }
  }
}

void fit_gaussian_one_pass(struct gauss_nb *model, const int32_t *values,
                           const uint8_t *labels, size_t n) {
  int64_t sum[2][4] = {{0}};
  int64_t sq[2][4] = {{0}};
  for (size_t i = 0; i < n; ++i) {
    uint8_t c = labels[i] & 1u;
    ++model->class_count[c];
    for (size_t f = 0; f < 4; ++f) {
      int64_t v = values[i * 4u + f];
      sum[c][f] += v;
      sq[c][f] += v * v;
    }
  }
  for (size_t c = 0; c < 2; ++c) {
    int64_t denom = (int64_t)(model->class_count[c] ? model->class_count[c] : 1u);
    for (size_t f = 0; f < 4; ++f) {
      int64_t mu = sum[c][f] / denom;
      int64_t v = sq[c][f] / denom - mu * mu;
      model->mean[c][f] = (int32_t)mu;
      model->var[c][f] = v < 1 ? 1 : (int32_t)v;
    }
  }
}

uint8_t predict_gaussian_score(const struct gauss_nb *model,
                               const int32_t sample[4]) {
  int32_t scores[2];
  for (size_t c = 0; c < 2; ++c) {
    int32_t acc = log2_q8(model->class_count[c] + 1u);
    for (size_t f = 0; f < 4; ++f) {
      int64_t diff = (int64_t)sample[f] - (int64_t)model->mean[c][f];
      int32_t quad = (int32_t)((diff * diff * 256) / model->var[c][f]);
      acc -= quad + log2_q8((uint32_t)model->var[c][f]);
    }
    scores[c] = acc;
  }
  return predict_multiclass_argmax(scores, 2);
}

int main(int argc, char **argv) {
  uint8_t bits[64 * 4];
  uint8_t counts[64 * 4];
  int32_t reals[64 * 4];
  uint8_t labels2[64];
  uint8_t labels4[64];
  struct bernoulli_nb mb1 = {{0}, {{0}}, {{0}}};
  struct bernoulli_nb mb2 = {{0}, {{0}}, {{0}}};
  struct multi_nb mm = {{0}, {{0}}, {0}};
  struct gauss_nb mg1 = {{0}, {{0}}, {{0}}};
  struct gauss_nb mg2 = {{0}, {{0}}, {{0}}};
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];

  for (size_t i = 0; i < 64; ++i) {
    uint32_t bsum = 0;
    for (size_t f = 0; f < 4; ++f) {
      seed = seed * 1664525u + 1013904223u;
      bits[i * 4u + f] = (uint8_t)((seed >> 20) & 1u);
      counts[i * 4u + f] = (uint8_t)((seed >> 16) & 7u);
      reals[i * 4u + f] = (int32_t)((seed >> 12) & 0x3fu) - 32;
      bsum += bits[i * 4u + f];
    }
    labels2[i] = (uint8_t)(bsum >= 2u);
    labels4[i] = (uint8_t)(bsum & 3u);
  }

  fit_bernoulli_branch(&mb1, bits, labels2, 64);
  fit_bernoulli_branchless(&mb2, bits, labels2, 64);
  fit_multinomial(&mm, counts, labels4, 64);
  fit_gaussian_two_pass(&mg1, reals, labels2, 64);
  fit_gaussian_one_pass(&mg2, reals, labels2, 64);

  uint32_t digest = 0;
  for (size_t q = 0; q < 16; ++q) {
    uint8_t bq[4];
    uint8_t cq[4];
    int32_t rq[4];
    for (size_t f = 0; f < 4; ++f) {
      bq[f] = (uint8_t)((q >> f) & 1u);
      cq[f] = counts[(q + f) * 4u + f];
      rq[f] = reals[q * 4u + f];
    }
    digest = digest * 31u + predict_bernoulli_product(&mb1, bq);
    digest = digest * 31u + predict_bernoulli_log(&mb2, bq);
    digest = digest * 31u + predict_bernoulli_log_odds_lut(&mb1, bq);
    digest = digest * 31u + predict_multinomial_log(&mm, cq);
    digest = digest * 31u + predict_gaussian_score(&mg1, rq);
    digest = digest * 31u + predict_gaussian_score(&mg2, rq);
  }
  return (int)(digest & 0x7fu) + (argv[0][0] == 0);
}
