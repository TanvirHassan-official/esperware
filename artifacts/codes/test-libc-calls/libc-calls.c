#include <stdio.h>
#include <string.h>

static const char banner[] = "esperware";

int main(int argc, char **argv) {
  const char *name = argc > 1 ? argv[1] : "ghidra";
  size_t length = strlen(name);
  int same = strcmp(name, banner) == 0;
  printf("%s:%zu:%d\n", name, length, same);
  return (int)((length + (size_t)same) & 0x7fu);
}
