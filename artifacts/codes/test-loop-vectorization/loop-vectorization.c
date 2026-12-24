#include <stddef.h>
#include <stdint.h>

uint64_t sum_u32(const uint32_t *values, size_t count) {
  uint64_t sum = 0;
  for (size_t i = 0; i < count; ++i)
    sum += values[i];
  return sum;
}

void add_arrays(uint32_t *out, const uint32_t *left, const uint32_t *right,
                size_t count) {
  for (size_t i = 0; i < count; ++i)
    out[i] = left[i] + right[i];
}

void add_arrays_restrict(uint32_t *restrict out, const uint32_t *restrict left,
                         const uint32_t *restrict right, size_t count) {
  for (size_t i = 0; i < count; ++i)
    out[i] = left[i] + right[i];
}

void scale_f32(float *out, const float *values, float factor, size_t count) {
  for (size_t i = 0; i < count; ++i)
    out[i] = values[i] * factor;
}

void scale_f32_restrict(float *restrict out, const float *restrict values,
                        float factor, size_t count) {
  for (size_t i = 0; i < count; ++i)
    out[i] = values[i] * factor;
}

float dot_f32(const float *left, const float *right, size_t count) {
  float sum = 0.0f;
  for (size_t i = 0; i < count; ++i)
    sum += left[i] * right[i];
  return sum;
}

void fma_arrays(float *restrict out, const float *restrict a,
                const float *restrict b, const float *restrict c,
                size_t count) {
  for (size_t i = 0; i < count; ++i)
    out[i] = a[i] * b[i] + c[i];
}

int main(int argc, char **argv) {
  uint32_t a[128], b[128], out[128], out_restrict[128];
  float x[128], y[128], scaled[128], scaled_restrict[128], fma_out[128];
  for (size_t i = 0; i < 128; ++i) {
    a[i] = (uint32_t)(i + argc);
    b[i] = (uint32_t)(i * 3u + (unsigned char)argv[0][0]);
    x[i] = (float)(i + argc) * 0.125f;
    y[i] = (float)((i * 5u) % 29u) * 0.25f;
  }
  add_arrays(out, a, b, 128);
  add_arrays_restrict(out_restrict, a, b, 128);
  scale_f32(scaled, x, 1.5f, 128);
  scale_f32_restrict(scaled_restrict, x, 1.5f, 128);
  fma_arrays(fma_out, x, y, scaled, 128);
  return (int)((sum_u32(out, 128) + sum_u32(out_restrict, 128) +
                (uint64_t)(dot_f32(scaled, y, 128) +
                           fma_out[(size_t)argc & 127u] + scaled_restrict[0])) &
               0x7fu);
}
