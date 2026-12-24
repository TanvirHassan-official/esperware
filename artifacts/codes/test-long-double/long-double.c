#include <stdint.h>

#if defined(__clang__)
#define NOINLINE __attribute__((noinline))
#elif defined(__GNUC__)
#define NOINLINE __attribute__((noinline, noipa))
#else
#define NOINLINE
#endif

NOINLINE long double cancellation_long_double(long double value) {
  return (value + 1.0L) - value;
}

NOINLINE double cancellation_double(double value) {
  return (value + 1.0) - value;
}

int main(int argc, char **argv) {
  long double extended =
      (long double)((unsigned char)argv[0][0] + (unsigned)argc) * 0x1p54L;
  double ordinary = (double)extended;
  return (int)(cancellation_long_double(extended) +
               cancellation_double(ordinary)) &
         0x7f;
}
