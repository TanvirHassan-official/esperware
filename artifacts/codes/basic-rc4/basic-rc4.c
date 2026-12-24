#include <stddef.h>
#include <stdint.h>

typedef struct {
  uint8_t s[256];
  uint8_t i;
  uint8_t j;
} Rc4State;

// Contrasts KSA modulo vs mask, PRGA byte vs unrolled-2, RC4A dual S-box, and Spritz mix.
void rc4_ksa_basic(Rc4State *st, const uint8_t *key, size_t key_len) {
  for (size_t i = 0; i < 256u; ++i)
    st->s[i] = (uint8_t)i;
  uint8_t j = 0u;
  for (size_t i = 0; i < 256u; ++i) {
    j = (uint8_t)(j + st->s[i] + key[i % key_len]);
    uint8_t tmp = st->s[i];
    st->s[i] = st->s[j];
    st->s[j] = tmp;
  }
  st->i = 0u;
  st->j = 0u;
}

void rc4_ksa_pow2_mask(Rc4State *st, const uint8_t *key, size_t key_mask) {
  for (size_t i = 0; i < 256u; ++i)
    st->s[i] = (uint8_t)i;
  uint8_t j = 0u;
  for (size_t i = 0; i < 256u; ++i) {
    j = (uint8_t)(j + st->s[i] + key[i & key_mask]);
    uint8_t tmp = st->s[i];
    st->s[i] = st->s[j];
    st->s[j] = tmp;
  }
  st->i = 0u;
  st->j = 0u;
}

uint8_t rc4_prga_byte(Rc4State *st) {
  st->i = (uint8_t)(st->i + 1u);
  st->j = (uint8_t)(st->j + st->s[st->i]);
  uint8_t si = st->s[st->i];
  uint8_t sj = st->s[st->j];
  st->s[st->i] = sj;
  st->s[st->j] = si;
  return st->s[(uint8_t)(si + sj)];
}

void rc4_drop_prefix(Rc4State *st, size_t drop_count) {
  for (size_t k = 0; k < drop_count; ++k)
    (void)rc4_prga_byte(st);
}

void rc4_xor_stream(Rc4State *st, const uint8_t *in, uint8_t *out, size_t len) {
  for (size_t k = 0; k < len; ++k)
    out[k] = (uint8_t)(in[k] ^ rc4_prga_byte(st));
}

void rc4_xor_unrolled2(Rc4State *st, const uint8_t *in, uint8_t *out,
                       size_t len) {
  size_t k = 0;
  for (; k + 2u <= len; k += 2u) {
    out[k] = (uint8_t)(in[k] ^ rc4_prga_byte(st));
    out[k + 1u] = (uint8_t)(in[k + 1u] ^ rc4_prga_byte(st));
  }
  if (k < len)
    out[k] = (uint8_t)(in[k] ^ rc4_prga_byte(st));
}

void rc4_xor_in_place(Rc4State *st, uint8_t *buf, size_t len) {
  for (size_t k = 0; k < len; ++k)
    buf[k] = (uint8_t)(buf[k] ^ rc4_prga_byte(st));
}

uint16_t rc4a_step_pair(Rc4State *s1, Rc4State *s2) {
  uint8_t i = (uint8_t)(s1->i + 1u);
  uint8_t j1 = (uint8_t)(s1->j + s1->s[i]);
  uint8_t t = s1->s[i];
  s1->s[i] = s1->s[j1];
  s1->s[j1] = t;
  uint8_t out0 = s2->s[(uint8_t)(s1->s[i] + s1->s[j1])];
  uint8_t j2 = (uint8_t)(s2->j + s2->s[i]);
  t = s2->s[i];
  s2->s[i] = s2->s[j2];
  s2->s[j2] = t;
  uint8_t out1 = s1->s[(uint8_t)(s2->s[i] + s2->s[j2])];
  s1->i = i;
  s2->i = i;
  s1->j = j1;
  s2->j = j2;
  return (uint16_t)(((uint16_t)out0 << 8u) | (uint16_t)out1);
}

uint8_t rc4_spritz_drip(Rc4State *st, uint8_t *k_reg) {
  st->i = (uint8_t)(st->i + 1u);
  st->j = (uint8_t)(*k_reg + st->s[(uint8_t)(st->j + st->s[st->i])]);
  *k_reg = (uint8_t)(st->i + *k_reg + st->s[st->j]);
  uint8_t t = st->s[st->i];
  st->s[st->i] = st->s[st->j];
  st->s[st->j] = t;
  uint8_t idx =
      (uint8_t)(st->j + st->s[(uint8_t)(st->i + st->s[(uint8_t)(*k_reg)])]);
  return st->s[idx];
}

uint32_t rc4_nibble_hist_max(const uint8_t *stream, size_t len) {
  uint32_t hist[16];
  for (size_t i = 0; i < 16u; ++i)
    hist[i] = 0u;
  for (size_t i = 0; i < len; ++i)
    hist[stream[i] & 0x0fu]++;
  uint32_t best = 0u;
  for (size_t i = 0; i < 16u; ++i) {
    if (hist[i] > best)
      best = hist[i];
  }
  return best;
}

uint32_t rc4_roundtrip_check(const uint8_t *key, size_t key_len,
                             const uint8_t *plain, size_t len) {
  Rc4State enc, dec;
  uint8_t cipher[32];
  uint8_t back[32];
  rc4_ksa_basic(&enc, key, key_len);
  rc4_ksa_basic(&dec, key, key_len);
  rc4_xor_stream(&enc, plain, cipher, len);
  rc4_xor_stream(&dec, cipher, back, len);
  uint32_t ok = 1u;
  for (size_t i = 0; i < len; ++i)
    ok &= (uint32_t)(back[i] == plain[i]);
  return ok;
}

int main(int argc, char **argv) {
  uint8_t key[16];
  uint8_t plain[32];
  uint8_t out1[32];
  uint8_t out2[32];
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0; i < 16u; ++i)
    key[i] = (uint8_t)((seed + (uint32_t)i * 11u) & 0xffu);
  for (size_t i = 0; i < 32u; ++i)
    plain[i] = (uint8_t)((seed ^ (uint32_t)i * 5u) & 0xffu);
  Rc4State s1, s2, s3;
  rc4_ksa_basic(&s1, key, 13u);
  rc4_ksa_pow2_mask(&s2, key, 15u);
  rc4_ksa_pow2_mask(&s3, key, 7u);
  rc4_drop_prefix(&s1, 32u);
  rc4_xor_stream(&s1, plain, out1, 32u);
  rc4_xor_unrolled2(&s2, plain, out2, 32u);
  rc4_xor_in_place(&s3, out2, 32u);
  uint16_t pair = rc4a_step_pair(&s1, &s2);
  uint8_t k_reg = 0u;
  uint8_t drip = rc4_spritz_drip(&s3, &k_reg);
  uint32_t hmax = rc4_nibble_hist_max(out1, 32u);
  uint32_t ok = rc4_roundtrip_check(key, 16u, plain, 32u);
  uint32_t sum = (uint32_t)(out1[0] ^ out1[31] ^ out2[0] ^ out2[31]) ^
                 (uint32_t)pair ^ (uint32_t)drip ^ hmax ^ ok ^
                 (uint32_t)(argv[0][0] == 0);
  return (int)(sum & 0x7fu);
}
