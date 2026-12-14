#include <stddef.h>
#include <stdint.h>

size_t length_index(const char *s) {
  size_t n = 0;
  while (s[n] != '\0')
    ++n;
  return n;
}

size_t length_pointer_walk(const char *s) {
  const char *p = s;
  while (*p != '\0')
    ++p;
  return (size_t)(p - s);
}

int compare_unsigned_bytes(const char *a, const char *b) {
  while (*a != '\0' && *a == *b) {
    ++a;
    ++b;
  }
  return (int)(unsigned char)*a - (int)(unsigned char)*b;
}

// Requires cap > 0; always writes the terminator.
size_t copy_bounded(char *dst, size_t cap, const char *src) {
  size_t i = 0;
  while (i + 1 < cap && src[i] != '\0') {
    dst[i] = src[i];
    ++i;
  }
  dst[i] = '\0';
  return i;
}

uint32_t count_byte_branchless(const char *s, char wanted) {
  uint32_t count = 0;
  for (; *s != '\0'; ++s)
    count += (uint32_t)(*s == wanted);
  return count;
}

int main(int argc, char **argv) {
  unsigned argc_u = (unsigned)argc;
  unsigned key = (unsigned char)argv[0][0];
  char text[64];
  char other[64];
  char small[16];

  for (unsigned i = 0; i < 63; ++i)
    text[i] = (char)('a' + (int)((i * argc_u + key) % 26u));
  text[63] = '\0';
  text[8u + argc_u % 32u] = '\0';

  for (unsigned i = 0; i < 64; ++i)
    other[i] = text[i];
  other[5] = (char)(text[5] + 1);

  size_t copied = copy_bounded(small, sizeof small, text);

  unsigned total = 0;
  total += (unsigned)length_index(text);
  total += (unsigned)length_pointer_walk(other);
  total += (unsigned)compare_unsigned_bytes(text, other);
  total += (unsigned)copied + (unsigned)(unsigned char)small[3];
  total += count_byte_branchless(text, text[0]);
  return (int)(total & 0x7fu) + (argv[0][0] == 0);
}