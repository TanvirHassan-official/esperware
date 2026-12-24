#include <stddef.h>
#include <stdint.h>

typedef struct {
  uint32_t year;
  uint32_t month;
  uint32_t day;
} Date;

// Variants contrast branch vs branchless adjustment, LUTs, switch, and calendar rules.
uint32_t zeller_gregorian_branch(uint32_t y, uint32_t m, uint32_t d) {
  if (m < 3u) {
    m += 12u;
    y -= 1u;
  }
  uint32_t k = y % 100u;
  uint32_t j = y / 100u;
  uint32_t h = (d + (13u * (m + 1u)) / 5u + k + k / 4u + j / 4u + 5u * j) % 7u;
  return h;
}

uint32_t zeller_gregorian_branchless(uint32_t y, uint32_t m, uint32_t d) {
  uint32_t a = (14u - m) / 12u;
  uint32_t adj_y = y - a;
  uint32_t adj_m = m + 12u * a;
  uint32_t k = adj_y % 100u;
  uint32_t j = adj_y / 100u;
  return (d + (13u * (adj_m + 1u)) / 5u + k + k / 4u + j / 4u + 5u * j) % 7u;
}

uint32_t zeller_gregorian_iso_mon(uint32_t y, uint32_t m, uint32_t d) {
  uint32_t h = zeller_gregorian_branchless(y, m, d);
  return (h + 5u) % 7u;
}

uint32_t zeller_julian_branch(uint32_t y, uint32_t m, uint32_t d) {
  if (m < 3u) {
    m += 12u;
    y -= 1u;
  }
  uint32_t k = y % 100u;
  uint32_t j = y / 100u;
  return (d + (13u * (m + 1u)) / 5u + k + k / 4u + 5u + 6u * j) % 7u;
}

uint32_t zeller_sakamoto_lut(uint32_t y, uint32_t m, uint32_t d) {
  const uint32_t t[12] = {0u, 3u, 2u, 5u, 0u, 3u, 5u, 1u, 4u, 6u, 2u, 4u};
  if (m < 3u)
    y -= 1u;
  return (y + y / 4u - y / 100u + y / 400u + t[(m - 1u) % 12u] + d) % 7u;
}

uint32_t zeller_gauss_lut(uint32_t y, uint32_t m, uint32_t d) {
  const uint32_t off[12] = {0u, 3u, 3u, 6u, 1u, 4u, 6u, 2u, 5u, 0u, 3u, 5u};
  uint32_t ym = y - 1u;
  uint32_t jan1 = (1u + 5u * (ym % 4u) + 4u * (ym % 100u) + 6u * (ym % 400u)) % 7u;
  uint32_t leap = (y % 4u == 0u && (y % 100u != 0u || y % 400u == 0u)) ? 1u : 0u;
  uint32_t adj = (m > 2u) ? leap : 0u;
  return (jan1 + off[(m - 1u) % 12u] + d - 1u + adj) % 7u;
}

uint32_t zeller_schwerdtfeger(uint32_t y, uint32_t m, uint32_t d) {
  const uint32_t c_tab[4] = {0u, 5u, 3u, 1u};
  const uint32_t m_tab[12] = {0u, 3u, 2u, 5u, 0u, 3u, 5u, 1u, 4u, 6u, 2u, 4u};
  uint32_t adj_y = m >= 3u ? y : (y - 1u);
  uint32_t g = adj_y % 100u;
  uint32_t c = adj_y / 100u;
  uint32_t f = m_tab[(m - 1u) % 12u];
  uint32_t e = c_tab[c & 3u];
  return (d + f + e + g + g / 4u) % 7u;
}

uint32_t zeller_key_value_method(uint32_t y, uint32_t m, uint32_t d) {
  const uint32_t key[12] = {1u, 4u, 4u, 0u, 2u, 5u, 0u, 3u, 6u, 1u, 4u, 6u};
  const uint32_t cent[4] = {6u, 4u, 2u, 0u};
  uint32_t k = y % 100u;
  uint32_t c = y / 100u;
  uint32_t leap = (y % 4u == 0u && (y % 100u != 0u || y % 400u == 0u)) ? 1u : 0u;
  uint32_t sum = k + k / 4u + d + key[(m - 1u) % 12u] + cent[c & 3u];
  if (leap != 0u && m <= 2u)
    sum += 6u;
  return sum % 7u;
}

uint32_t zeller_month_switch(uint32_t y, uint32_t m, uint32_t d) {
  uint32_t off = 0u;
  switch (m) {
  case 1u:
    off = 0u;
    break;
  case 2u:
    off = 3u;
    break;
  case 3u:
    off = 2u;
    break;
  case 4u:
    off = 5u;
    break;
  case 5u:
    off = 0u;
    break;
  case 6u:
    off = 3u;
    break;
  case 7u:
    off = 5u;
    break;
  case 8u:
    off = 1u;
    break;
  case 9u:
    off = 4u;
    break;
  case 10u:
    off = 6u;
    break;
  case 11u:
    off = 2u;
    break;
  case 12u:
    off = 4u;
    break;
  default:
    return 0u;
  }
  if (m < 3u)
    y -= 1u;
  return (y + y / 4u - y / 100u + y / 400u + off + d) % 7u;
}

uint32_t zeller_friday13_count(uint32_t year) {
  uint32_t count = 0u;
  for (uint32_t m = 1u; m <= 12u; ++m) {
    // Sakamoto: 0=Sunday .. 5=Friday.
    if (zeller_sakamoto_lut(year, m, 13u) == 5u)
      ++count;
  }
  return count;
}

uint32_t zeller_batch_dates(const Date *dates, size_t count) {
  uint32_t acc = 0u;
  for (size_t i = 0u; i < count; ++i)
    acc = acc * 9u + zeller_gregorian_branchless(dates[i].year, dates[i].month,
                                                 dates[i].day);
  return acc;
}

int main(int argc, char **argv) {
  Date dates[32];
  uint32_t base = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0u; i < 32u; ++i) {
    dates[i].year = 1900u + ((base * 7u + (uint32_t)i * 11u) % 250u);
    dates[i].month = ((base + (uint32_t)i * 5u) % 12u) + 1u;
    dates[i].day = ((base + (uint32_t)i * 3u) % 28u) + 1u;
  }
  uint32_t y = dates[0].year;
  uint32_t m = dates[0].month;
  uint32_t d = dates[0].day;
  uint32_t mix = zeller_gregorian_branch(y, m, d) ^
                 (zeller_gregorian_branchless(y, m, d) << 1u) ^
                 (zeller_gregorian_iso_mon(y, m, d) << 2u) ^
                 (zeller_julian_branch(y, m, d) << 3u) ^
                 (zeller_sakamoto_lut(y, m, d) << 4u) ^
                 zeller_gauss_lut(y, m, d) ^
                 zeller_schwerdtfeger(y, m, d) ^
                 zeller_key_value_method(y, m, d) ^
                 zeller_month_switch(y, m, d) ^
                 zeller_friday13_count(y) ^
                 zeller_batch_dates(dates, 32u);
  return (int)(mix & 0x7fu) + (argv[0][0] == 0);
}
