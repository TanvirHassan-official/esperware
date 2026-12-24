#include <stddef.h>
#include <stdint.h>

// Contrasts naive 8-mul, Strassen 7-mul, Winograd 7-mul, quadrant split/join, and padded recursion.
void strassen_mat_add(const int32_t *a, const int32_t *b, int32_t *out,
                      size_t n) {
  for (size_t i = 0; i < n * n; ++i)
    out[i] = a[i] + b[i];
}

void strassen_mat_sub(const int32_t *a, const int32_t *b, int32_t *out,
                      size_t n) {
  for (size_t i = 0; i < n * n; ++i)
    out[i] = a[i] - b[i];
}

void strassen_mul_2x2_naive(const int32_t *a, const int32_t *b, int32_t *c) {
  c[0] = a[0] * b[0] + a[1] * b[2];
  c[1] = a[0] * b[1] + a[1] * b[3];
  c[2] = a[2] * b[0] + a[3] * b[2];
  c[3] = a[2] * b[1] + a[3] * b[3];
}

void strassen_mul_2x2(const int32_t *a, const int32_t *b, int32_t *c) {
  int32_t m1 = (a[0] + a[3]) * (b[0] + b[3]);
  int32_t m2 = (a[2] + a[3]) * b[0];
  int32_t m3 = a[0] * (b[1] - b[3]);
  int32_t m4 = a[3] * (b[2] - b[0]);
  int32_t m5 = (a[0] + a[1]) * b[3];
  int32_t m6 = (a[2] - a[0]) * (b[0] + b[1]);
  int32_t m7 = (a[1] - a[3]) * (b[2] + b[3]);
  c[0] = m1 + m4 - m5 + m7;
  c[1] = m3 + m5;
  c[2] = m2 + m4;
  c[3] = m1 - m2 + m3 + m6;
}

void strassen_mul_winograd_2x2(const int32_t *a, const int32_t *b, int32_t *c) {
  int32_t s1 = a[2] + a[3];
  int32_t s2 = s1 - a[0];
  int32_t s3 = a[0] - a[2];
  int32_t s4 = a[1] - s2;
  int32_t t1 = b[1] - b[0];
  int32_t t2 = b[3] - t1;
  int32_t t3 = b[3] - b[1];
  int32_t t4 = t2 - b[2];
  int32_t m1 = a[0] * b[0];
  int32_t m2 = a[1] * b[2];
  int32_t m3 = s4 * b[3];
  int32_t m4 = a[3] * t4;
  int32_t m5 = s1 * t1;
  int32_t m6 = s2 * t2;
  int32_t m7 = s3 * t3;
  int32_t u1 = m1 + m2;
  int32_t u2 = m1 + m6;
  int32_t u3 = u2 + m7;
  c[0] = u1;
  c[1] = u2 + m5 + m3;
  c[2] = u3 - m4;
  c[3] = u3 + m5;
}

void strassen_split_quad(const int32_t *src, size_t n, size_t r_off,
                         size_t c_off, int32_t *dst) {
  size_t half = n / 2u;
  for (size_t r = 0; r < half; ++r) {
    for (size_t c = 0; c < half; ++c)
      dst[r * half + c] = src[(r + r_off) * n + (c + c_off)];
  }
}

void strassen_join_quad(const int32_t *src, int32_t *dst, size_t n,
                        size_t r_off, size_t c_off) {
  size_t half = n / 2u;
  for (size_t r = 0; r < half; ++r) {
    for (size_t c = 0; c < half; ++c)
      dst[(r + r_off) * n + (c + c_off)] = src[r * half + c];
  }
}

void strassen_mul_base(const int32_t *a, const int32_t *b, int32_t *c,
                       size_t n) {
  for (size_t i = 0; i < n; ++i) {
    for (size_t j = 0; j < n; ++j) {
      int32_t sum = 0;
      for (size_t k = 0; k < n; ++k)
        sum += a[i * n + k] * b[k * n + j];
      c[i * n + j] = sum;
    }
  }
}

void strassen_mul_recursive(const int32_t *a, const int32_t *b, int32_t *c,
                            size_t n) {
  if (n <= 2u) {
    if (n == 2u)
      strassen_mul_2x2(a, b, c);
    else if (n == 1u)
      c[0] = a[0] * b[0];
    return;
  }
  size_t h = n / 2u;
  int32_t a11[16], a12[16], a21[16], a22[16];
  int32_t b11[16], b12[16], b21[16], b22[16];
  int32_t m1[16], m2[16], m3[16], m4[16], m5[16], m6[16], m7[16];
  int32_t t1[16], t2[16], c11[16], c12[16], c21[16], c22[16];
  strassen_split_quad(a, n, 0u, 0u, a11);
  strassen_split_quad(a, n, 0u, h, a12);
  strassen_split_quad(a, n, h, 0u, a21);
  strassen_split_quad(a, n, h, h, a22);
  strassen_split_quad(b, n, 0u, 0u, b11);
  strassen_split_quad(b, n, 0u, h, b12);
  strassen_split_quad(b, n, h, 0u, b21);
  strassen_split_quad(b, n, h, h, b22);
  strassen_mat_add(a11, a22, t1, h);
  strassen_mat_add(b11, b22, t2, h);
  strassen_mul_recursive(t1, t2, m1, h);
  strassen_mat_add(a21, a22, t1, h);
  strassen_mul_recursive(t1, b11, m2, h);
  strassen_mat_sub(b12, b22, t2, h);
  strassen_mul_recursive(a11, t2, m3, h);
  strassen_mat_sub(b21, b11, t2, h);
  strassen_mul_recursive(a22, t2, m4, h);
  strassen_mat_add(a11, a12, t1, h);
  strassen_mul_recursive(t1, b22, m5, h);
  strassen_mat_sub(a21, a11, t1, h);
  strassen_mat_add(b11, b12, t2, h);
  strassen_mul_recursive(t1, t2, m6, h);
  strassen_mat_sub(a12, a22, t1, h);
  strassen_mat_add(b21, b22, t2, h);
  strassen_mul_recursive(t1, t2, m7, h);
  strassen_mat_add(m1, m4, t1, h);
  strassen_mat_sub(t1, m5, t2, h);
  strassen_mat_add(t2, m7, c11, h);
  strassen_mat_add(m3, m5, c12, h);
  strassen_mat_add(m2, m4, c21, h);
  strassen_mat_sub(m1, m2, t1, h);
  strassen_mat_add(t1, m3, t2, h);
  strassen_mat_add(t2, m6, c22, h);
  strassen_join_quad(c11, c, n, 0u, 0u);
  strassen_join_quad(c12, c, n, 0u, h);
  strassen_join_quad(c21, c, n, h, 0u);
  strassen_join_quad(c22, c, n, h, h);
}

void strassen_pad_and_mul(const int32_t *a, const int32_t *b, int32_t *c,
                          size_t n) {
  size_t p = 1u;
  while (p < n && p < 8u)
    p <<= 1u;
  int32_t pa[64], pb[64], pc[64];
  for (size_t i = 0; i < p * p; ++i) {
    pa[i] = 0;
    pb[i] = 0;
  }
  for (size_t r = 0; r < n; ++r) {
    for (size_t col = 0; col < n; ++col) {
      pa[r * p + col] = a[r * n + col];
      pb[r * p + col] = b[r * n + col];
    }
  }
  strassen_mul_recursive(pa, pb, pc, p);
  for (size_t r = 0; r < n; ++r) {
    for (size_t col = 0; col < n; ++col)
      c[r * n + col] = pc[r * p + col];
  }
}

int main(int argc, char **argv) {
  int32_t a8[64], b8[64], c_rec[64], c_base[64];
  int32_t a5[25], b5[25], c5[25];
  int32_t c2_n[4], c2_s[4], c2_w[4];
  int32_t seed = (int32_t)(argc & 15);
  for (size_t i = 0; i < 64u; ++i) {
    a8[i] = (int32_t)((i * 3u + (size_t)seed) & 7u) - 3;
    b8[i] = (int32_t)((i * 5u + (size_t)seed) & 7u) - 2;
  }
  for (size_t i = 0; i < 25u; ++i) {
    a5[i] = a8[i];
    b5[i] = b8[i];
  }
  strassen_mul_2x2_naive(a8, b8, c2_n);
  strassen_mul_2x2(a8, b8, c2_s);
  strassen_mul_winograd_2x2(a8, b8, c2_w);
  strassen_mul_base(a8, b8, c_base, 8u);
  strassen_mul_recursive(a8, b8, c_rec, 8u);
  strassen_pad_and_mul(a5, b5, c5, 5u);
  uint32_t sum = (uint32_t)(argv[0][0] == 0);
  for (size_t i = 0; i < 64u; ++i)
    sum += (uint32_t)c_rec[i] ^ (uint32_t)c_base[i];
  for (size_t i = 0; i < 25u; ++i)
    sum += (uint32_t)c5[i];
  for (size_t i = 0; i < 4u; ++i)
    sum += (uint32_t)c2_n[i] + (uint32_t)c2_s[i] + (uint32_t)c2_w[i];
  return (int)(sum & 0x7fu);
}
