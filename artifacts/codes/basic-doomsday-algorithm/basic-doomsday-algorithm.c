#include <stddef.h>
#include <stdint.h>

typedef struct {
  uint32_t year;
  uint32_t month;
  uint32_t day;
} Date;

// Variants contrast century anchors, odd+11 vs divide-by-12, LUT vs switch, and mod 7.
uint32_t doomsday_century_anchor_lut(uint32_t year) {
  const uint32_t anchors[4] = {2u, 0u, 5u, 3u};
  return anchors[(year / 100u) & 3u];
}

uint32_t doomsday_century_anchor_arith(uint32_t year) {
  uint32_t c = year / 100u;
  return (5u * (c & 3u) + 2u) % 7u;
}

uint32_t doomsday_year_classic(uint32_t year) {
  uint32_t anchor = doomsday_century_anchor_lut(year);
  uint32_t y = year % 100u;
  uint32_t a = y / 12u;
  uint32_t b = y % 12u;
  uint32_t c = b / 4u;
  return (anchor + a + b + c) % 7u;
}

uint32_t doomsday_year_odd_plus_11(uint32_t year) {
  uint32_t anchor = doomsday_century_anchor_arith(year);
  uint32_t y = year % 100u;
  if ((y & 1u) != 0u)
    y += 11u;
  y >>= 1u;
  if ((y & 1u) != 0u)
    y += 11u;
  uint32_t rem = y % 7u;
  return (anchor + (7u - rem)) % 7u;
}

uint32_t doomsday_year_odd_plus_11_masked(uint32_t year) {
  uint32_t anchor = doomsday_century_anchor_arith(year);
  uint32_t y = year % 100u;
  y += 11u & (0u - (y & 1u));
  y >>= 1u;
  y += 11u & (0u - (y & 1u));
  uint32_t rem = y % 7u;
  return (anchor + (7u - rem)) % 7u;
}

uint32_t doomsday_year_direct(uint32_t year) {
  uint32_t anchor = doomsday_century_anchor_lut(year);
  uint32_t y = year % 100u;
  return (anchor + y + (y >> 2u)) % 7u;
}

uint32_t doomsday_month_lut(uint32_t year, uint32_t month) {
  const uint32_t base[12] = {3u, 28u, 14u, 4u, 9u, 6u, 11u, 8u, 5u, 10u, 7u, 12u};
  uint32_t leap = (year % 4u == 0u && (year % 100u != 0u || year % 400u == 0u)) ? 1u : 0u;
  uint32_t d = base[(month - 1u) % 12u];
  if (leap != 0u && (month == 1u || month == 2u))
    d += 1u;
  return d;
}

uint32_t doomsday_month_switch(uint32_t year, uint32_t month) {
  uint32_t leap = (year % 4u == 0u && (year % 100u != 0u || year % 400u == 0u)) ? 1u : 0u;
  switch (month) {
  case 1u:
    return 3u + leap;
  case 2u:
    return 28u + leap;
  case 3u:
    return 14u;
  case 4u:
    return 4u;
  case 5u:
    return 9u;
  case 6u:
    return 6u;
  case 7u:
    return 11u;
  case 8u:
    return 8u;
  case 9u:
    return 5u;
  case 10u:
    return 10u;
  case 11u:
    return 7u;
  case 12u:
    return 12u;
  default:
    return 1u;
  }
}

uint32_t doomsday_weekday_full(uint32_t year, uint32_t month, uint32_t day) {
  uint32_t yd = doomsday_year_odd_plus_11_masked(year);
  uint32_t ref = doomsday_month_lut(year, month);
  int32_t diff = (int32_t)day - (int32_t)ref;
  int32_t raw = ((int32_t)yd + diff) % 7;
  if (raw < 0)
    raw += 7;
  return (uint32_t)raw;
}

uint32_t doomsday_fast_mod7_weekday(uint32_t year, uint32_t month, uint32_t day) {
  uint32_t yd = doomsday_year_direct(year);
  uint32_t ref = doomsday_month_lut(year, month);
  uint32_t shifted = yd + day + 35u - ref;
  // Reciprocal multiply approximation of floor(shifted / 7) for small inputs.
  uint32_t q = (shifted * 9363u) >> 16u;
  uint32_t r = shifted - q * 7u;
  return r >= 7u ? (r - 7u) : r;
}

uint32_t doomsday_batch_dates(const Date *dates, size_t count) {
  uint32_t acc = 0u;
  for (size_t i = 0u; i < count; ++i)
    acc = acc * 11u + doomsday_weekday_full(dates[i].year, dates[i].month,
                                            dates[i].day);
  return acc;
}

int main(int argc, char **argv) {
  Date dates[32];
  uint32_t base = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0u; i < 32u; ++i) {
    dates[i].year = 1800u + ((base * 9u + (uint32_t)i * 13u) % 400u);
    dates[i].month = ((base + (uint32_t)i * 7u) % 12u) + 1u;
    dates[i].day = ((base + (uint32_t)i * 5u) % 28u) + 1u;
  }
  uint32_t y = dates[0].year;
  uint32_t m = dates[0].month;
  uint32_t d = dates[0].day;
  uint32_t mix = doomsday_century_anchor_lut(y) ^
                 (doomsday_century_anchor_arith(y) << 1u) ^
                 (doomsday_year_classic(y) << 2u) ^
                 (doomsday_year_odd_plus_11(y) << 3u) ^
                 (doomsday_year_odd_plus_11_masked(y) << 4u) ^
                 doomsday_year_direct(y) ^
                 doomsday_month_lut(y, m) ^
                 doomsday_month_switch(y, m) ^
                 doomsday_weekday_full(y, m, d) ^
                 doomsday_fast_mod7_weekday(y, m, d) ^
                 doomsday_batch_dates(dates, 32u);
  return (int)(mix & 0x7fu) + (argv[0][0] == 0);
}
