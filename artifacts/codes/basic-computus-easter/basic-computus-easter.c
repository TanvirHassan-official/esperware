#include <stddef.h>
#include <stdint.h>

typedef struct {
  uint32_t month;
  uint32_t day;
} EasterDate;

// Variants contrast Meeus, Gauss, Knuth, Butcher, Spencer, Carter, and epact helpers.
EasterDate easter_meeus_jones_butcher(uint32_t year) {
  uint32_t a = year % 19u;
  uint32_t b = year / 100u;
  uint32_t c = year % 100u;
  uint32_t d = b / 4u;
  uint32_t e = b % 4u;
  uint32_t f = (b + 8u) / 25u;
  uint32_t g = (b - f + 1u) / 3u;
  uint32_t h = (19u * a + b - d - g + 15u) % 30u;
  uint32_t i = c / 4u;
  uint32_t k = c % 4u;
  uint32_t l = (32u + 2u * e + 2u * i - h - k) % 7u;
  uint32_t m = (a + 11u * h + 22u * l) / 451u;
  uint32_t sum = h + l + 114u - 7u * m;
  EasterDate out = {sum / 31u, (sum % 31u) + 1u};
  return out;
}

EasterDate easter_gauss_gregorian(uint32_t year) {
  uint32_t a = year % 19u;
  uint32_t b = year % 4u;
  uint32_t c = year % 7u;
  uint32_t k = year / 100u;
  uint32_t p = (13u + 8u * k) / 25u;
  uint32_t q = k / 4u;
  uint32_t m = (15u + k - p - q) % 30u;
  uint32_t n = (4u + k - q) % 7u;
  uint32_t d = (19u * a + m) % 30u;
  uint32_t e = (2u * b + 4u * c + 6u * d + n) % 7u;
  uint32_t day = 22u + d + e;
  uint32_t month = 3u;
  if (day > 31u) {
    month = 4u;
    day = d + e - 9u;
    if (d == 29u && e == 6u)
      day = 19u;
    else if (d == 28u && e == 6u && (11u * m + 11u) % 30u < 19u)
      day = 18u;
  }
  EasterDate out = {month, day};
  return out;
}

EasterDate easter_gauss_julian(uint32_t year) {
  uint32_t a = year % 4u;
  uint32_t b = year % 7u;
  uint32_t c = year % 19u;
  uint32_t d = (19u * c + 15u) % 30u;
  uint32_t e = (2u * a + 4u * b + 6u * d + 6u) % 7u;
  uint32_t f = d + e;
  EasterDate out = {f <= 9u ? 3u : 4u, f <= 9u ? (22u + f) : (f - 9u)};
  return out;
}

EasterDate easter_knuth_gregorian(uint32_t year) {
  uint32_t g = (year % 19u) + 1u;
  uint32_t c = (year / 100u) + 1u;
  uint32_t x = (3u * c) / 4u - 12u;
  uint32_t z = (8u * c + 5u) / 25u - 5u;
  uint32_t d = (5u * year) / 4u - x - 10u;
  int32_t e_raw = (int32_t)(11u * g + 20u + z) - (int32_t)x;
  e_raw %= 30;
  if (e_raw < 0)
    e_raw += 30;
  uint32_t e = (uint32_t)e_raw;
  if ((e == 25u && g > 11u) || e == 24u)
    ++e;
  uint32_t n = 44u - e;
  if (n < 21u)
    n += 30u;
  n = n + 7u - ((d + n) % 7u);
  EasterDate out = {n > 31u ? 4u : 3u, n > 31u ? (n - 31u) : n};
  return out;
}

EasterDate easter_spencer_jones(uint32_t year) {
  uint32_t a = year % 19u;
  uint32_t b = year / 100u;
  uint32_t c = year % 100u;
  uint32_t d = b / 4u;
  uint32_t e = b % 4u;
  uint32_t g = (8u * b + 13u) / 25u;
  uint32_t h = (19u * a + b - d - g + 15u) % 30u;
  uint32_t j = c / 4u;
  uint32_t k = c % 4u;
  uint32_t l = (2u * e + 2u * j - k - h + 32u) % 7u;
  uint32_t m = (a + 11u * h + 19u * l) / 433u;
  uint32_t n = (h + l + 90u - 7u * m) / 25u;
  uint32_t p = (h + l + 33u * n + 19u - 7u * m) % 32u;
  EasterDate out = {n, p};
  return out;
}

EasterDate easter_butcher_table(uint32_t year) {
  uint32_t a = year % 19u;
  uint32_t b = year / 100u;
  uint32_t c = year % 100u;
  uint32_t d = b / 4u;
  uint32_t e = b % 4u;
  uint32_t f = (b + 8u) / 25u;
  uint32_t g = (b - f + 1u) / 3u;
  uint32_t h = (19u * a + b - d - g + 15u) % 30u;
  uint32_t i = c / 4u;
  uint32_t k = c % 4u;
  uint32_t l = (32u + 2u * e + 2u * i - h - k) % 7u;
  uint32_t m = (a + 11u * h + 22u * l) / 451u;
  uint32_t n = (h + l + 114u - 7u * m) / 31u;
  uint32_t p = (h + l + 114u - 7u * m) % 31u;
  EasterDate out = {n, p + 1u};
  return out;
}

EasterDate easter_carter_branchless(uint32_t year) {
  uint32_t b = 225u - 11u * (year % 19u);
  uint32_t d = ((b - 21u) % 30u) + 21u;
  uint32_t is_49 = (uint32_t)(d == 49u);
  d -= is_49;
  uint32_t e = (year + year / 4u + d + 1u) % 7u;
  uint32_t q = d + 7u - e;
  uint32_t is_apr = (uint32_t)(q >= 32u);
  uint32_t month = 3u + is_apr;
  uint32_t day = q - (31u & (0u - is_apr));
  EasterDate out = {month, day};
  return out;
}

uint32_t easter_golden_number_epact(uint32_t year) {
  uint32_t golden = (year % 19u) + 1u;
  uint32_t century = (year / 100u) + 1u;
  uint32_t solar = (3u * century) / 4u - 12u;
  uint32_t lunar = (8u * century + 5u) / 25u - 5u;
  int32_t epact = (int32_t)(11u * golden + 20u + lunar) - (int32_t)solar;
  epact %= 30;
  if (epact < 0)
    epact += 30;
  uint32_t u = (uint32_t)epact;
  if ((u == 25u && golden > 11u) || u == 24u)
    ++u;
  return (golden << 8u) | u;
}

uint32_t easter_lilius_clavius_paschal(uint32_t year) {
  uint32_t packed = easter_golden_number_epact(year);
  uint32_t epact = packed & 0xffu;
  uint32_t n = 44u - epact;
  return n < 21u ? (n + 30u) : n;
}

uint32_t easter_to_day_of_year(uint32_t year) {
  EasterDate ed = easter_meeus_jones_butcher(year);
  uint32_t leap = (year % 4u == 0u && (year % 100u != 0u || year % 400u == 0u)) ? 1u : 0u;
  uint32_t before = ed.month == 3u ? (59u + leap) : (90u + leap);
  return before + ed.day;
}

uint32_t easter_batch_range(uint32_t start_year, size_t count) {
  uint32_t acc = 0u;
  for (size_t i = 0u; i < count; ++i) {
    EasterDate ed = easter_meeus_jones_butcher(start_year + (uint32_t)i);
    acc = acc * 37u + (ed.month << 5u) + ed.day;
  }
  return acc;
}

int main(int argc, char **argv) {
  uint32_t base = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  uint32_t year = 1900u + (base * 13u) % 250u;
  EasterDate r0 = easter_meeus_jones_butcher(year);
  EasterDate r1 = easter_gauss_gregorian(year);
  EasterDate r2 = easter_gauss_julian(year);
  EasterDate r3 = easter_knuth_gregorian(year);
  EasterDate r4 = easter_spencer_jones(year);
  EasterDate r5 = easter_butcher_table(year);
  EasterDate r6 = easter_carter_branchless(year);
  uint32_t r7 = easter_golden_number_epact(year);
  uint32_t r8 = easter_lilius_clavius_paschal(year);
  uint32_t r9 = easter_to_day_of_year(year);
  uint32_t r10 = easter_batch_range(year, 24u);
  uint32_t mix = ((r0.month << 5u) | r0.day) ^
                 ((r1.month << 5u) | r1.day) ^
                 ((r2.month << 5u) | r2.day) ^
                 ((r3.month << 5u) | r3.day) ^
                 ((r4.month << 5u) | r4.day) ^
                 ((r5.month << 5u) | r5.day) ^
                 ((r6.month << 5u) | r6.day) ^
                 r7 ^ r8 ^ r9 ^ r10;
  return (int)(mix & 0x7fu) + (argv[0][0] == 0);
}
