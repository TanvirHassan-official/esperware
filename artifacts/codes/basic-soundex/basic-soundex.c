#include <stddef.h>
#include <stdint.h>

// Variants contrast switch vs LUT maps, H/W rules, refined codes, packing, and scoring.
uint8_t soundex_map_switch(uint8_t ch) {
  if (ch >= 'a' && ch <= 'z')
    ch = (uint8_t)(ch - ('a' - 'A'));
  switch (ch) {
  case 'B': case 'F': case 'P': case 'V': return '1';
  case 'C': case 'G': case 'J': case 'K':
  case 'Q': case 'S': case 'X': case 'Z': return '2';
  case 'D': case 'T': return '3';
  case 'L': return '4';
  case 'M': case 'N': return '5';
  case 'R': return '6';
  default: return '0';
  }
}

uint8_t soundex_map_lut(uint8_t ch) {
  static const uint8_t lut[26] = {
      '0', '1', '2', '3', '0', '1', '2', '0', '0', '2', '2', '4', '5',
      '5', '0', '1', '2', '6', '2', '3', '0', '1', '0', '2', '0', '2'};
  if (ch >= 'a' && ch <= 'z')
    ch = (uint8_t)(ch - ('a' - 'A'));
  if (ch < 'A' || ch > 'Z')
    return '0';
  return lut[ch - 'A'];
}

uint8_t soundex_map_refined(uint8_t ch) {
  static const uint8_t lut[26] = {
      '0', '1', '3', '6', '0', '2', '4', '0', '0', '4', '3', '7', '8',
      '8', '0', '1', '5', '9', '3', '6', '0', '2', '0', '5', '0', '5'};
  if (ch >= 'a' && ch <= 'z')
    ch = (uint8_t)(ch - ('a' - 'A'));
  if (ch < 'A' || ch > 'Z')
    return '0';
  return lut[ch - 'A'];
}

void soundex_encode_hw_collapse(const uint8_t *s, size_t len, uint8_t out[4]) {
  out[0] = '0'; out[1] = '0'; out[2] = '0'; out[3] = '0';
  if (len == 0)
    return;
  uint8_t first = s[0];
  if (first >= 'a' && first <= 'z')
    first = (uint8_t)(first - ('a' - 'A'));
  out[0] = first;
  uint8_t prev = soundex_map_lut(first);
  size_t k = 1;
  for (size_t i = 1; i < len && k < 4; ++i) {
    uint8_t ch = s[i];
    if (ch >= 'a' && ch <= 'z')
      ch = (uint8_t)(ch - ('a' - 'A'));
    if (ch == 'H' || ch == 'W')
      continue;
    uint8_t code = soundex_map_lut(ch);
    if (code != '0' && code != prev)
      out[k++] = code;
    prev = code;
  }
}

void soundex_encode_vowel_sep(const uint8_t *s, size_t len, uint8_t out[4]) {
  out[0] = '0'; out[1] = '0'; out[2] = '0'; out[3] = '0';
  if (len == 0)
    return;
  uint8_t first = s[0];
  if (first >= 'a' && first <= 'z')
    first = (uint8_t)(first - ('a' - 'A'));
  out[0] = first;
  uint8_t prev = soundex_map_switch(first);
  size_t k = 1;
  for (size_t i = 1; i < len && k < 4; ++i) {
    uint8_t code = soundex_map_switch(s[i]);
    if (code != '0' && code != prev)
      out[k++] = code;
    prev = code;
  }
}

uint32_t soundex_encode_u32_pack(const uint8_t *s, size_t len) {
  uint8_t code[4];
  soundex_encode_hw_collapse(s, len, code);
  return ((uint32_t)code[0] << 24) | ((uint32_t)code[1] << 16) |
         ((uint32_t)code[2] << 8) | (uint32_t)code[3];
}

size_t soundex_encode_extended(const uint8_t *s, size_t len,
                               uint8_t *out, size_t max_out) {
  if (len == 0 || max_out == 0)
    return 0;
  uint8_t first = s[0];
  if (first >= 'a' && first <= 'z')
    first = (uint8_t)(first - ('a' - 'A'));
  out[0] = first;
  uint8_t prev = soundex_map_lut(first);
  size_t k = 1;
  for (size_t i = 1; i < len && k < max_out; ++i) {
    uint8_t ch = s[i];
    if (ch >= 'a' && ch <= 'z')
      ch = (uint8_t)(ch - ('a' - 'A'));
    if (ch == 'H' || ch == 'W')
      continue;
    uint8_t code = soundex_map_lut(ch);
    if (code != '0' && code != prev)
      out[k++] = code;
    prev = code;
  }
  return k;
}

size_t soundex_encode_refined(const uint8_t *s, size_t len,
                              uint8_t *out, size_t max_out) {
  if (len == 0 || max_out == 0)
    return 0;
  uint8_t first = s[0];
  if (first >= 'a' && first <= 'z')
    first = (uint8_t)(first - ('a' - 'A'));
  out[0] = first;
  uint8_t prev = 0;
  size_t k = 1;
  for (size_t i = 0; i < len && k < max_out; ++i) {
    uint8_t code = soundex_map_refined(s[i]);
    if (i == 0 || code != prev)
      out[k++] = code;
    prev = code;
  }
  return k;
}

void soundex_encode_alpha_filter(const uint8_t *s, size_t len, uint8_t out[4]) {
  out[0] = '0'; out[1] = '0'; out[2] = '0'; out[3] = '0';
  size_t i = 0;
  while (i < len) {
    uint8_t c = s[i];
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'))
      break;
    ++i;
  }
  if (i == len)
    return;
  uint8_t first = s[i++];
  if (first >= 'a' && first <= 'z')
    first = (uint8_t)(first - ('a' - 'A'));
  out[0] = first;
  uint8_t prev = soundex_map_lut(first);
  size_t k = 1;
  for (; i < len && k < 4; ++i) {
    uint8_t ch = s[i];
    if (!((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z')))
      continue;
    if (ch >= 'a' && ch <= 'z')
      ch = (uint8_t)(ch - ('a' - 'A'));
    if (ch == 'H' || ch == 'W')
      continue;
    uint8_t code = soundex_map_lut(ch);
    if (code != '0' && code != prev)
      out[k++] = code;
    prev = code;
  }
}

int soundex_match_exact(const uint8_t a[4], const uint8_t b[4]) {
  uint8_t diff = (uint8_t)((a[0] ^ b[0]) | (a[1] ^ b[1]) |
                           (a[2] ^ b[2]) | (a[3] ^ b[3]));
  return diff == 0;
}

size_t soundex_match_score(const uint8_t a[4], const uint8_t b[4]) {
  size_t score = 0;
  for (size_t i = 0; i < 4; ++i)
    score += (size_t)(a[i] == b[i]);
  return score;
}

size_t soundex_count_group_hits(uint32_t target, const uint8_t *names,
                                size_t count, size_t stride) {
  size_t hits = 0;
  for (size_t i = 0; i < count; ++i) {
    if (soundex_encode_u32_pack(names + i * stride, stride) == target)
      ++hits;
  }
  return hits;
}

int main(int argc, char **argv) {
  uint8_t name1[12];
  uint8_t name2[12];
  uint8_t names[6 * 8];
  uint8_t c1[4], c2[4], c3[4], c4[4];
  uint8_t ext[12] = {0}, ref[16] = {0};
  unsigned seed = (unsigned)argc + (unsigned)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 12; ++i) {
    name1[i] = (uint8_t)('a' + ((i * 5u + seed) % 26u));
    name2[i] = (i == 0) ? name1[0] : (uint8_t)('A' + ((i * 7u + seed) % 26u));
  }
  name1[0] = '1';
  for (size_t k = 0; k < 6; ++k) {
    for (size_t i = 0; i < 8; ++i)
      names[k * 8 + i] = (uint8_t)('a' + ((k * 3u + i * 5u + seed) % 26u));
  }

  soundex_encode_hw_collapse(name1, 12, c1);
  soundex_encode_vowel_sep(name2, 12, c2);
  soundex_encode_alpha_filter(name1, 12, c3);
  soundex_encode_hw_collapse(name2, 12, c4);
  uint32_t p1 = soundex_encode_u32_pack(name1, 12);
  uint32_t p2 = soundex_encode_u32_pack(name2, 12);

  size_t acc = (size_t)(p1 ^ p2);
  acc += soundex_map_switch(name1[3]);
  acc += soundex_map_lut(name2[3]);
  acc += soundex_map_refined(name2[4]);
  acc += soundex_encode_extended(name2, 12, ext, 12) + ext[1];
  acc += soundex_encode_refined(name2, 12, ref, 16) + ref[2];
  acc += (size_t)soundex_match_exact(c1, c2);
  acc += soundex_match_score(c3, c4);
  acc += soundex_count_group_hits(p2, names, 6, 8);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
