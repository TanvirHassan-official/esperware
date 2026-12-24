#include <stdint.h>

// Dense cases often become a jump table; sparse cases often become compares.
int dense_switch(unsigned key, int value) {
  switch (key) {
  case 0:
    return value + 11;
  case 1:
    return value - 7;
  case 2:
    return value * 3;
  case 3:
    return value ^ 0x55;
  case 4:
    return value + 29;
  case 5:
    return value / 3;
  case 6:
    return value | 0x100;
  case 7:
    return value & 0xff;
  default:
    return -1;
  }
}

int sparse_switch(unsigned key, int value) {
  switch (key) {
  case 2:
    return value + 11;
  case 17:
    return value - 7;
  case 91:
    return value * 3;
  case 240:
    return value ^ 0x55;
  default:
    return -1;
  }
}

unsigned constant_switch(unsigned key) {
  switch (key) {
  case 0:
    return 41;
  case 1:
    return 17;
  case 2:
    return 99;
  case 3:
    return 5;
  case 4:
    return 72;
  case 5:
    return 28;
  case 6:
    return 63;
  case 7:
    return 12;
  default:
    return 0;
  }
}

int main(int argc, char **argv) {
  unsigned key = (unsigned)argc;
  if (argv[0][0])
    key += (unsigned char)argv[0][0];
  return dense_switch(key & 7u, argc) + sparse_switch(key, argc) +
         (int)constant_switch(key & 7u);
}
