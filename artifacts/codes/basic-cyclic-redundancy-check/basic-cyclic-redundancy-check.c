#include <stddef.h>
#include <stdint.h>

// Contrasts bitwise, nibble, table-driven, and slicing-by-4 CRC lowering.
uint8_t crc8_bitwise_msb(const uint8_t *data, size_t len, uint8_t poly) {
  uint8_t crc = 0u;
  for (size_t i = 0; i < len; ++i) {
    crc ^= data[i];
    for (uint32_t b = 0; b < 8u; ++b) {
      if ((crc & 0x80u) != 0u)
        crc = (uint8_t)((crc << 1u) ^ poly);
      else
        crc = (uint8_t)(crc << 1u);
    }
  }
  return crc;
}

void crc8_table_init(uint8_t table[256], uint8_t poly) {
  for (uint32_t i = 0; i < 256u; ++i) {
    uint8_t c = (uint8_t)i;
    for (uint32_t b = 0; b < 8u; ++b)
      c = (c & 0x80u) ? (uint8_t)((c << 1u) ^ poly) : (uint8_t)(c << 1u);
    table[i] = c;
  }
}

uint8_t crc8_table_lookup(const uint8_t *data, size_t len,
                          const uint8_t table[256]) {
  uint8_t crc = 0u;
  for (size_t i = 0; i < len; ++i)
    crc = table[crc ^ data[i]];
  return crc;
}

uint16_t crc16_ccitt_bitwise(const uint8_t *data, size_t len) {
  uint16_t crc = 0xffffu;
  for (size_t i = 0; i < len; ++i) {
    crc ^= (uint16_t)((uint16_t)data[i] << 8u);
    for (uint32_t b = 0; b < 8u; ++b) {
      uint16_t mask = (uint16_t)(0u - (uint32_t)((crc >> 15u) & 1u));
      crc = (uint16_t)(((uint32_t)crc << 1u) ^ (0x1021u & mask));
    }
  }
  return crc;
}

uint16_t crc16_modbus_bitwise(const uint8_t *data, size_t len) {
  uint16_t crc = 0xffffu;
  for (size_t i = 0; i < len; ++i) {
    crc ^= data[i];
    for (uint32_t b = 0; b < 8u; ++b) {
      uint16_t mask = (uint16_t)(0u - (uint32_t)(crc & 1u));
      crc = (uint16_t)((crc >> 1u) ^ (0xa001u & mask));
    }
  }
  return crc;
}

void crc16_table_init(uint16_t table[256], uint16_t poly_ref) {
  for (uint32_t i = 0; i < 256u; ++i) {
    uint16_t c = (uint16_t)i;
    for (uint32_t b = 0; b < 8u; ++b)
      c = (c & 1u) ? (uint16_t)((c >> 1u) ^ poly_ref) : (uint16_t)(c >> 1u);
    table[i] = c;
  }
}

uint16_t crc16_table_lookup(const uint8_t *data, size_t len,
                            const uint16_t table[256]) {
  uint16_t crc = 0xffffu;
  for (size_t i = 0; i < len; ++i)
    crc = (uint16_t)((crc >> 8u) ^ table[(crc ^ data[i]) & 0xffu]);
  return crc;
}

uint32_t crc32_bitwise_reflected(const uint8_t *data, size_t len) {
  uint32_t crc = 0xffffffffu;
  for (size_t i = 0; i < len; ++i) {
    crc ^= data[i];
    for (uint32_t b = 0; b < 8u; ++b) {
      uint32_t mask = 0u - (crc & 1u);
      crc = (crc >> 1u) ^ (0xedb88320u & mask);
    }
  }
  return ~crc;
}

uint32_t crc32_nibble_lookup(const uint8_t *data, size_t len) {
  static const uint32_t lut[16] = {
      0x00000000u, 0x1db71064u, 0x3b6e20c8u, 0x26d930acu,
      0x76dc4190u, 0x6b6b51f4u, 0x4db26158u, 0x5005713cu,
      0xedb88320u, 0xf00f9344u, 0xd6d6a3e8u, 0xcb61b38cu,
      0x9b64c2b0u, 0x86d3d2d4u, 0xa00ae278u, 0xbdbdf21cu};
  uint32_t crc = 0xffffffffu;
  for (size_t i = 0; i < len; ++i) {
    crc = lut[(crc ^ data[i]) & 0xfu] ^ (crc >> 4u);
    crc = lut[(crc ^ (data[i] >> 4u)) & 0xfu] ^ (crc >> 4u);
  }
  return ~crc;
}

void crc32_table_init(uint32_t table[256], uint32_t poly_ref) {
  for (uint32_t i = 0; i < 256u; ++i) {
    uint32_t c = i;
    for (uint32_t b = 0; b < 8u; ++b)
      c = (c & 1u) ? ((c >> 1u) ^ poly_ref) : (c >> 1u);
    table[i] = c;
  }
}

uint32_t crc32_table_lookup(const uint8_t *data, size_t len,
                            const uint32_t table[256]) {
  uint32_t crc = 0xffffffffu;
  for (size_t i = 0; i < len; ++i)
    crc = table[(crc ^ data[i]) & 0xffu] ^ (crc >> 8u);
  return ~crc;
}

void crc32_slice4_init(uint32_t *tables, const uint32_t base[256]) {
  for (uint32_t i = 0; i < 256u; ++i)
    tables[i] = base[i];
  for (uint32_t s = 1u; s < 4u; ++s) {
    for (uint32_t i = 0; i < 256u; ++i) {
      uint32_t prev = tables[(s - 1u) * 256u + i];
      tables[s * 256u + i] = (prev >> 8u) ^ base[prev & 0xffu];
    }
  }
}

uint32_t crc32_slice4_lookup(const uint8_t *data, size_t len,
                             const uint32_t *tables) {
  uint32_t crc = 0xffffffffu;
  size_t i = 0;
  for (; i + 4u <= len; i += 4u) {
    uint32_t w = (uint32_t)data[i] | ((uint32_t)data[i + 1u] << 8u) |
                 ((uint32_t)data[i + 2u] << 16u) |
                 ((uint32_t)data[i + 3u] << 24u);
    crc ^= w;
    crc = tables[3u * 256u + (crc & 0xffu)] ^
          tables[2u * 256u + ((crc >> 8u) & 0xffu)] ^
          tables[1u * 256u + ((crc >> 16u) & 0xffu)] ^
          tables[0u * 256u + ((crc >> 24u) & 0xffu)];
  }
  for (; i < len; ++i)
    crc = tables[(crc ^ data[i]) & 0xffu] ^ (crc >> 8u);
  return ~crc;
}

int main(int argc, char **argv) {
  uint8_t data[64];
  uint8_t t8[256];
  uint16_t t16[256];
  uint32_t t32[256];
  uint32_t s4[1024];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0] * 11u;
  for (size_t i = 0; i < 64u; ++i)
    data[i] = (uint8_t)((seed + (uint32_t)i * 19u) & 0xffu);
  crc8_table_init(t8, 0x07u);
  crc16_table_init(t16, 0xa001u);
  crc32_table_init(t32, 0xedb88320u);
  crc32_slice4_init(s4, t32);
  uint32_t acc = 0u;
  acc ^= crc8_bitwise_msb(data, 64u, 0x07u);
  acc ^= crc8_table_lookup(data, 64u, t8);
  acc ^= crc16_ccitt_bitwise(data, 64u);
  acc ^= crc16_modbus_bitwise(data, 64u);
  acc ^= crc16_table_lookup(data, 64u, t16);
  acc ^= crc32_bitwise_reflected(data, 64u);
  acc ^= crc32_nibble_lookup(data, 64u);
  acc ^= crc32_table_lookup(data, 64u, t32);
  acc ^= crc32_slice4_lookup(data, 64u, s4);
  return (int)((acc ^ (uint32_t)(argv[0][0] == 0)) & 0x7fu);
}
