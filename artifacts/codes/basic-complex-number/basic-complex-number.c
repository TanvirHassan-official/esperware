#include <complex.h>
#include <stdint.h>

typedef struct {
  double re;
  double im;
} manual_complex;

uint32_t mul_builtin(double _Complex a, double _Complex b) {
  double _Complex product = a * b;
  return (uint32_t)(int32_t)creal(product) * 31u +
         (uint32_t)(int32_t)cimag(product);
}

uint32_t mul_manual(manual_complex a, manual_complex b) {
  manual_complex product;
  product.re = a.re * b.re - a.im * b.im;
  product.im = a.re * b.im + a.im * b.re;
  return (uint32_t)(int32_t)product.re * 31u + (uint32_t)(int32_t)product.im;
}

// Inputs are positive, so adding 0.5 before the cast rounds correctly.
uint32_t div_builtin(double _Complex a, double _Complex b) {
  double _Complex quotient = a / b;
  return (uint32_t)(int32_t)(creal(quotient) + 0.5) * 31u +
         (uint32_t)(int32_t)(cimag(quotient) + 0.5);
}

uint32_t div_conjugate_manual(manual_complex a, manual_complex b) {
  double denominator = b.re * b.re + b.im * b.im;
  manual_complex quotient;
  quotient.re = (a.re * b.re + a.im * b.im) / denominator;
  quotient.im = (a.im * b.re - a.re * b.im) / denominator;
  return (uint32_t)(int32_t)(quotient.re + 0.5) * 31u +
         (uint32_t)(int32_t)(quotient.im + 0.5);
}

int main(int argc, char **argv) {
  unsigned key = (unsigned)argc;
  if (argv[0][0])
    key += (unsigned char)argv[0][0];

  double ar = (double)(key & 7u) + 1.0;
  double ai = (double)((key >> 3) & 7u) + 1.0;
  double br = (double)((key >> 6) & 3u) + 2.0;
  double bi = (double)((key >> 8) & 3u) + 1.0;
  double qr = (double)(key & 3u) + 1.0;
  double qi = (double)((key >> 2) & 3u) + 1.0;

  double _Complex a = CMPLX(ar, ai);
  double _Complex b = CMPLX(br, bi);
  manual_complex ma = {ar, ai};
  manual_complex mb = {br, bi};

  // Dividend is built as b * q so the exact quotient is q.
  double _Complex dividend = b * CMPLX(qr, qi);
  manual_complex mdividend;
  mdividend.re = br * qr - bi * qi;
  mdividend.im = br * qi + bi * qr;

  uint32_t total = mul_builtin(a, b) + mul_manual(ma, mb) +
                   div_builtin(dividend, b) +
                   div_conjugate_manual(mdividend, mb);
  return (int)(total & 0x7fu) + (argv[0][0] == 0);
}