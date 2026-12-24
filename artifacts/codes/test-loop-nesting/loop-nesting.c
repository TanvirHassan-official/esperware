#include <stddef.h>
#include <stdint.h>

uint64_t sum_2d(const uint32_t *grid, size_t side) {
  uint64_t sum = 0;
  for (size_t row = 0; row < side; ++row)
    for (size_t col = 0; col < side; ++col)
      sum += grid[row * side + col];
  return sum;
}

uint64_t sum_3d(const uint32_t *cube, size_t side) {
  uint64_t sum = 0;
  for (size_t z = 0; z < side; ++z)
    for (size_t y = 0; y < side; ++y)
      for (size_t x = 0; x < side; ++x)
        sum += cube[(z * side + y) * side + x];
  return sum;
}

int main(int argc, char **argv) {
  uint32_t data[8 * 8 * 8];
  for (size_t i = 0; i < 8 * 8 * 8; ++i)
    data[i] = (uint32_t)(i + argc + (unsigned char)argv[0][0]);
  size_t side = 2u + (((unsigned char)argv[0][0] + (unsigned)argc) & 3u);
  return (int)((sum_2d(data, side) + sum_3d(data, side)) & 0x7fu);
}
