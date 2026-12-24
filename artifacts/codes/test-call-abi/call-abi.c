#include <stdarg.h>
#include <stdint.h>

#if defined(__clang__)
#define NOINLINE __attribute__((noinline))
#elif defined(__GNUC__)
#define NOINLINE __attribute__((noinline, noipa))
#else
#define NOINLINE
#endif

typedef struct {
  uint64_t low, high;
} Pair;
typedef struct {
  uint64_t a, b, c;
} Triple;
typedef struct {
  double low, high;
} FloatPair;

NOINLINE uint64_t six_integers(uint64_t a, uint64_t b, uint64_t c, uint64_t d,
                               uint64_t e, uint64_t f) {
  return a + 3 * b + 5 * c + 7 * d + 11 * e + 13 * f;
}

NOINLINE uint64_t seven_integers(uint64_t a, uint64_t b, uint64_t c, uint64_t d,
                                 uint64_t e, uint64_t f, uint64_t g) {
  return six_integers(a, b, c, d, e, f) + 17 * g;
}

NOINLINE double mixed_arguments(int a, double b, int c, double d, int e,
                                double f, int g, double h) {
  return a + b + c + d + e + f + g + h;
}

NOINLINE Pair make_pair(uint64_t value) {
  return (Pair){value, value ^ 0x55aa55aa55aa55aaULL};
}

NOINLINE Triple make_triple(uint64_t value) {
  return (Triple){value, value + 1, value + 2};
}

NOINLINE FloatPair make_float_pair(double value) {
  return (FloatPair){value, value * 2.0};
}

NOINLINE double consume_float_pair(FloatPair pair) {
  return pair.low + pair.high;
}

NOINLINE uint64_t consume_pair(Pair pair) { return pair.low ^ pair.high; }
NOINLINE uint64_t consume_triple(Triple triple) {
  return triple.a + triple.b + triple.c;
}
NOINLINE uint64_t transform(uint64_t value) { return value * 9 + 7; }

NOINLINE uint64_t indirect_call(uint64_t (*volatile function)(uint64_t),
                                uint64_t value) {
  return function(value);
}

NOINLINE uint64_t tail_target(uint64_t value) { return value ^ (value >> 7); }
NOINLINE uint64_t tail_forward(uint64_t value) { return tail_target(value); }

NOINLINE double sum_variadic_doubles(unsigned count, ...) {
  va_list arguments;
  va_start(arguments, count);
  double sum = 0.0;
  for (unsigned i = 0; i < count; ++i)
    sum += va_arg(arguments, double);
  va_end(arguments);
  return sum;
}

int main(int argc, char **argv) {
  uint64_t seed = (uint64_t)argc + (unsigned char)argv[0][0];
  Pair pair = make_pair(seed);
  Triple triple = make_triple(seed + 3);
  FloatPair float_pair = make_float_pair((double)seed + 0.5);
  double mixed =
      mixed_arguments(argc, 0.25, argc + 1, 0.5, argc + 2, 0.75, argc + 3, 1.0);
  uint64_t result = six_integers(1, 2, 3, 4, 5, seed);
  result += seven_integers(1, 2, 3, 4, 5, 6, seed);
  result += consume_pair(pair) + consume_triple(triple);
  result += indirect_call(transform, seed) + tail_forward(seed);
  mixed += consume_float_pair(float_pair);
  mixed += sum_variadic_doubles(4, 0.125, 0.25, 0.5, 1.0);
  return (int)((result + (uint64_t)mixed) & 0x7fu);
}
