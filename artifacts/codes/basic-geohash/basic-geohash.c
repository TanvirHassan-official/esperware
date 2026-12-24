#include <stddef.h>
#include <stdint.h>

typedef struct {
  int32_t min_lat;
  int32_t max_lat;
  int32_t min_lon;
  int32_t max_lon;
} GeoBox;

// Contrasts iterative bisection vs bit-spread Morton interleaving and integer cell math.
uint32_t geohash_bisect_interleave(int32_t lat, int32_t lon, uint32_t bits) {
  int32_t lat_lo = -90000, lat_hi = 90000;
  int32_t lon_lo = -180000, lon_hi = 180000;
  uint32_t hash = 0u;
  uint32_t is_even = 1u;
  for (uint32_t i = 0u; i < bits; ++i) {
    hash <<= 1u;
    if (is_even) {
      int32_t mid = lon_lo + ((lon_hi - lon_lo) >> 1u);
      if (lon >= mid) {
        hash |= 1u;
        lon_lo = mid;
      } else {
        lon_hi = mid;
      }
    } else {
      int32_t mid = lat_lo + ((lat_hi - lat_lo) >> 1u);
      if (lat >= mid) {
        hash |= 1u;
        lat_lo = mid;
      } else {
        lat_hi = mid;
      }
    }
    is_even ^= 1u;
  }
  return hash;
}

uint32_t geohash_interleave_bitloop(uint16_t lon_q, uint16_t lat_q) {
  uint32_t z = 0u;
  for (uint32_t i = 0u; i < 16u; ++i) {
    z |= ((uint32_t)(lat_q >> i) & 1u) << (2u * i);
    z |= ((uint32_t)(lon_q >> i) & 1u) << (2u * i + 1u);
  }
  return z;
}

static uint32_t geohash_spread16(uint32_t x) {
  x &= 0xffffu;
  x = (x | (x << 8u)) & 0x00ff00ffu;
  x = (x | (x << 4u)) & 0x0f0f0f0fu;
  x = (x | (x << 2u)) & 0x33333333u;
  x = (x | (x << 1u)) & 0x55555555u;
  return x;
}

uint32_t geohash_interleave_magic(uint16_t lon_q, uint16_t lat_q) {
  return (geohash_spread16(lon_q) << 1u) | geohash_spread16(lat_q);
}

static uint16_t geohash_compact16(uint32_t x) {
  x &= 0x55555555u;
  x = (x | (x >> 1u)) & 0x33333333u;
  x = (x | (x >> 2u)) & 0x0f0f0f0fu;
  x = (x | (x >> 4u)) & 0x00ff00ffu;
  x = (x | (x >> 8u)) & 0x0000ffffu;
  return (uint16_t)x;
}

uint32_t geohash_deinterleave_magic(uint32_t z, uint16_t *lon_q,
                                    uint16_t *lat_q) {
  *lat_q = geohash_compact16(z);
  *lon_q = geohash_compact16(z >> 1u);
  return (uint32_t)(*lon_q) ^ (uint32_t)(*lat_q);
}

size_t geohash_encode_base32(uint32_t hash, uint32_t bits, char *out) {
  const char alpha[33] = "0123456789bcdefghjkmnpqrstuvwxyz";
  size_t chars = (size_t)(bits / 5u);
  for (size_t i = 0; i < chars; ++i) {
    uint32_t shift = (uint32_t)(chars - 1u - i) * 5u;
    out[i] = alpha[(hash >> shift) & 31u];
  }
  out[chars] = '\0';
  return chars;
}

int32_t geohash_decode_base32_char(char c) {
  const char alpha[33] = "0123456789bcdefghjkmnpqrstuvwxyz";
  for (int32_t i = 0; i < 32; ++i) {
    if (alpha[i] == c)
      return i;
  }
  return -1;
}

GeoBox geohash_decode_bounds(uint32_t hash, uint32_t bits) {
  GeoBox b = {-90000, 90000, -180000, 180000};
  uint32_t is_even = 1u;
  for (uint32_t i = bits; i > 0u; --i) {
    uint32_t bit = (hash >> (i - 1u)) & 1u;
    if (is_even) {
      int32_t mid = b.min_lon + ((b.max_lon - b.min_lon) >> 1u);
      if (bit)
        b.min_lon = mid;
      else
        b.max_lon = mid;
    } else {
      int32_t mid = b.min_lat + ((b.max_lat - b.min_lat) >> 1u);
      if (bit)
        b.min_lat = mid;
      else
        b.max_lat = mid;
    }
    is_even ^= 1u;
  }
  return b;
}

uint32_t geohash_neighbor_shift(uint32_t z, int32_t dlon, int32_t dlat) {
  uint16_t lon_q = 0u, lat_q = 0u;
  (void)geohash_deinterleave_magic(z, &lon_q, &lat_q);
  uint16_t nlon = (uint16_t)((uint32_t)lon_q + (uint32_t)dlon);
  uint16_t nlat = (uint16_t)((uint32_t)lat_q + (uint32_t)dlat);
  return geohash_interleave_magic(nlon, nlat);
}

uint32_t geohash_common_prefix_bits(uint32_t a, uint32_t b, uint32_t width) {
  uint32_t diff = a ^ b;
  uint32_t prefix = 0u;
  for (uint32_t i = width; i > 0u; --i) {
    if ((diff & (1u << (i - 1u))) != 0u)
      break;
    prefix++;
  }
  return prefix;
}

uint32_t geohash_bbox_contains(GeoBox b, int32_t lat, int32_t lon) {
  return (uint32_t)(lat >= b.min_lat && lat <= b.max_lat && lon >= b.min_lon &&
                    lon <= b.max_lon);
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];
  uint32_t sum = 0u;
  for (uint32_t i = 0u; i < 8u; ++i) {
    int32_t lat = -45000 + (int32_t)((seed + i * 7331u) % 90000u);
    int32_t lon = -90000 + (int32_t)((seed + i * 19381u) % 180000u);
    uint16_t lq = (uint16_t)((seed + i * 409u) & 0xffffu);
    uint16_t tq = (uint16_t)((seed + i * 911u) & 0xffffu);
    uint32_t gh = geohash_bisect_interleave(lat, lon, 30u);
    uint32_t z1 = geohash_interleave_bitloop(lq, tq);
    uint32_t z2 = geohash_interleave_magic(lq, tq);
    uint16_t ul = 0u, ut = 0u;
    uint32_t dv = geohash_deinterleave_magic(z2, &ul, &ut);
    char b32[8];
    size_t cl = geohash_encode_base32(gh, 30u, b32);
    int32_t dc = geohash_decode_base32_char(b32[0]);
    GeoBox box = geohash_decode_bounds(gh, 30u);
    uint32_t nb = geohash_neighbor_shift(z2, 1, -1);
    uint32_t cp = geohash_common_prefix_bits(z1, nb, 32u);
    uint32_t inb = geohash_bbox_contains(box, lat, lon);
    sum ^= gh ^ z1 ^ z2 ^ dv ^ (uint32_t)cl ^ (uint32_t)(dc + 1) ^ nb ^ cp ^
           inb;
  }
  sum ^= (uint32_t)(argv[0][0] == 0);
  return (int)(sum & 0x7fu);
}
