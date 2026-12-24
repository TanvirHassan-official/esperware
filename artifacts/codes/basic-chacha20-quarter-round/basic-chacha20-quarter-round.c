#include <stddef.h>
#include <stdint.h>

typedef struct {
  uint32_t a;
  uint32_t b;
  uint32_t c;
  uint32_t d;
} ChachaQuad;

// Contrasts pointer, index, and value-returning quarter rounds plus column/diagonal mixing.
uint32_t chacha_rotl32(uint32_t x, uint32_t n) {
  return (x << n) | (x >> (32u - n));
}

void chacha_qr_ptrs(uint32_t *a, uint32_t *b, uint32_t *c, uint32_t *d) {
  *a += *b;
  *d ^= *a;
  *d = chacha_rotl32(*d, 16u);
  *c += *d;
  *b ^= *c;
  *b = chacha_rotl32(*b, 12u);
  *a += *b;
  *d ^= *a;
  *d = chacha_rotl32(*d, 8u);
  *c += *d;
  *b ^= *c;
  *b = chacha_rotl32(*b, 7u);
}

void chacha_qr_index(uint32_t state[16], size_t ia, size_t ib, size_t ic,
                     size_t id) {
  state[ia] += state[ib];
  state[id] = chacha_rotl32(state[id] ^ state[ia], 16u);
  state[ic] += state[id];
  state[ib] = chacha_rotl32(state[ib] ^ state[ic], 12u);
  state[ia] += state[ib];
  state[id] = chacha_rotl32(state[id] ^ state[ia], 8u);
  state[ic] += state[id];
  state[ib] = chacha_rotl32(state[ib] ^ state[ic], 7u);
}

ChachaQuad chacha_qr_value(ChachaQuad q) {
  q.a += q.b;
  q.d = chacha_rotl32(q.d ^ q.a, 16u);
  q.c += q.d;
  q.b = chacha_rotl32(q.b ^ q.c, 12u);
  q.a += q.b;
  q.d = chacha_rotl32(q.d ^ q.a, 8u);
  q.c += q.d;
  q.b = chacha_rotl32(q.b ^ q.c, 7u);
  return q;
}

void chacha_column_round(uint32_t x[16]) {
  chacha_qr_index(x, 0u, 4u, 8u, 12u);
  chacha_qr_index(x, 1u, 5u, 9u, 13u);
  chacha_qr_index(x, 2u, 6u, 10u, 14u);
  chacha_qr_index(x, 3u, 7u, 11u, 15u);
}

void chacha_diagonal_round(uint32_t x[16]) {
  chacha_qr_index(x, 0u, 5u, 10u, 15u);
  chacha_qr_index(x, 1u, 6u, 11u, 12u);
  chacha_qr_index(x, 2u, 7u, 8u, 13u);
  chacha_qr_index(x, 3u, 4u, 9u, 14u);
}

void chacha_double_round(uint32_t x[16]) {
  chacha_column_round(x);
  chacha_diagonal_round(x);
}

void chacha_init_state(uint32_t st[16], const uint32_t key[8], uint32_t ctr,
                       const uint32_t nonce[3]) {
  st[0] = 0x61707865u;
  st[1] = 0x3320646eu;
  st[2] = 0x79622d32u;
  st[3] = 0x6b206574u;
  for (size_t i = 0; i < 8u; ++i)
    st[4u + i] = key[i];
  st[12] = ctr;
  st[13] = nonce[0];
  st[14] = nonce[1];
  st[15] = nonce[2];
}

void chacha_block_20(const uint32_t in[16], uint32_t out[16]) {
  uint32_t x[16];
  for (size_t i = 0; i < 16u; ++i)
    x[i] = in[i];
  for (uint32_t r = 0u; r < 10u; ++r)
    chacha_double_round(x);
  for (size_t i = 0; i < 16u; ++i)
    out[i] = x[i] + in[i];
}

void chacha_hchacha20_subkey(const uint32_t key[8], const uint32_t nonce[4],
                             uint32_t subkey[8]) {
  uint32_t x[16];
  x[0] = 0x61707865u;
  x[1] = 0x3320646eu;
  x[2] = 0x79622d32u;
  x[3] = 0x6b206574u;
  for (size_t i = 0; i < 8u; ++i)
    x[4u + i] = key[i];
  for (size_t i = 0; i < 4u; ++i)
    x[12u + i] = nonce[i];
  for (uint32_t r = 0u; r < 10u; ++r)
    chacha_double_round(x);
  for (size_t i = 0; i < 4u; ++i) {
    subkey[i] = x[i];
    subkey[4u + i] = x[12u + i];
  }
}

void chacha_serialize_le(const uint32_t block[16], uint8_t bytes[64]) {
  for (size_t i = 0; i < 16u; ++i) {
    uint32_t w = block[i];
    bytes[i * 4u] = (uint8_t)(w & 0xffu);
    bytes[i * 4u + 1u] = (uint8_t)((w >> 8u) & 0xffu);
    bytes[i * 4u + 2u] = (uint8_t)((w >> 16u) & 0xffu);
    bytes[i * 4u + 3u] = (uint8_t)((w >> 24u) & 0xffu);
  }
}

void chacha_xor_block(const uint8_t ks[64], const uint8_t *in, uint8_t *out,
                      size_t len) {
  for (size_t i = 0; i < len && i < 64u; ++i)
    out[i] = (uint8_t)(in[i] ^ ks[i]);
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];
  uint32_t key[8];
  for (size_t i = 0; i < 8u; ++i)
    key[i] = 0x03020100u + (uint32_t)i * 0x04040404u + seed;
  uint32_t nonce3[3] = {0x09000000u ^ seed, 0x4a000000u, 0x00000000u + seed};
  uint32_t nonce4[4] = {nonce3[0], nonce3[1], nonce3[2], 0x55aa55aau ^ seed};
  uint32_t st[16];
  uint32_t blk[16];
  uint32_t sub[8];
  uint8_t ks[64];
  uint8_t plain[64];
  uint8_t cipher[64];
  for (size_t i = 0; i < 64u; ++i)
    plain[i] = (uint8_t)((seed + (uint32_t)i * 3u) & 0xffu);
  chacha_init_state(st, key, 1u, nonce3);
  uint32_t qa = st[0], qb = st[4], qc = st[8], qd = st[12];
  chacha_qr_ptrs(&qa, &qb, &qc, &qd);
  ChachaQuad qv = chacha_qr_value((ChachaQuad){st[1], st[5], st[9], st[13]});
  chacha_block_20(st, blk);
  chacha_hchacha20_subkey(key, nonce4, sub);
  chacha_serialize_le(blk, ks);
  chacha_xor_block(ks, plain, cipher, 64u);
  uint32_t sum = qa ^ qb ^ qc ^ qd ^ qv.a ^ qv.d ^ blk[0] ^ blk[15] ^ sub[0] ^
                 sub[7] ^ cipher[0] ^ cipher[63] ^ (uint32_t)(argv[0][0] == 0);
  return (int)(sum & 0x7fu);
}
