#include <math.h>

double weighted_sum(const double *values, unsigned count) {
  double sum = 0.0;
  for (unsigned i = 0; i < count; ++i)
    sum += values[i] * 0.125;
  return sum;
}

double checked_sqrt(double value) { return value < 0.0 ? 0.0 : sqrt(value); }

int ordered_less(double left, double right) { return left < right; }

int main(int argc, char **argv) {
  double values[8];
  for (unsigned i = 0; i < 8; ++i)
    values[i] = (double)((int)i - argc) + (unsigned char)argv[0][0] / 17.0;
  double sum = weighted_sum(values, 8);
  return (int)(fmod(sum, 97.0) + checked_sqrt(sum * sum) +
               ordered_less(sum, 100.0));
}
