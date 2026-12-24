#include <stddef.h>
#include <stdint.h>

typedef struct {
  uint32_t v0;
  uint32_t v1;
} TeaBlock;

// Contrasts TEA, XTEA, XXTEA mix, unrolled rounds, and CBC vs CTR chaining.
TeaBlock tea_encrypt_loop(TeaBlock b, const uint32_t k[4]) {
  const uint32_t delta = 0x9e3779b9u;
  uint32_t sum = 0u;
  for (uint32_t i = 0u; i < 32u; ++i) {
    sum += delta;
    b.v0 += ((b.v1 << 4u) + k[0]) ^ (b.v1 + sum) ^ ((b.v1 >> 5u) + k[1]);
    b.v1 += ((b.v0 << 4u) + k[2]) ^ (b.v0 + sum) ^ ((b.v0 >> 5u) + k[3]);
  }
  return b;
}

TeaBlock tea_decrypt_loop(TeaBlock b, const uint32_t k[4]) {
  const uint32_t delta = 0x9e3779b9u;
  uint32_t sum = delta << 5u;
  for (uint32_t i = 0u; i < 32u; ++i) {
    b.v1 -= ((b.v0 << 4u) + k[2]) ^ (b.v0 + sum) ^ ((b.v0 >> 5u) + k[3]);
    b.v0 -= ((b.v1 << 4u) + k[0]) ^ (b.v1 + sum) ^ ((b.v1 >> 5u) + k[1]);
    sum -= delta;
  }
  return b;
}

TeaBlock tea_encrypt_unrolled4(TeaBlock b, const uint32_t k[4]) {
  const uint32_t delta = 0x9e3779b9u;
  uint32_t sum = 0u;
  for (uint32_t i = 0u; i < 8u; ++i) {
    sum += delta;
    b.v0 += ((b.v1 << 4u) + k[0]) ^ (b.v1 + sum) ^ ((b.v1 >> 5u) + k[1]);
    b.v1 += ((b.v0 << 4u) + k[2]) ^ (b.v0 + sum) ^ ((b.v0 >> 5u) + k[3]);
    sum += delta;
    b.v0 += ((b.v1 << 4u) + k[0]) ^ (b.v1 + sum) ^ ((b.v1 >> 5u) + k[1]);
    b.v1 += ((b.v0 << 4u) + k[2]) ^ (b.v0 + sum) ^ ((b.v0 >> 5u) + k[3]);
    sum += delta;
    b.v0 += ((b.v1 << 4u) + k[0]) ^ (b.v1 + sum) ^ ((b.v1 >> 5u) + k[1]);
    b.v1 += ((b.v0 << 4u) + k[2]) ^ (b.v0 + sum) ^ ((b.v0 >> 5u) + k[3]);
    sum += delta;
    b.v0 += ((b.v1 << 4u) + k[0]) ^ (b.v1 + sum) ^ ((b.v1 >> 5u) + k[1]);
    b.v1 += ((b.v0 << 4u) + k[2]) ^ (b.v0 + sum) ^ ((b.v0 >> 5u) + k[3]);
  }
  return b;
}

TeaBlock tea_encrypt_rounds(TeaBlock b, const uint32_t k[4], uint32_t rounds) {
  const uint32_t delta = 0x9e3779b9u;
  uint32_t sum = 0u;
  for (uint32_t i = 0u; i < rounds; ++i) {
    sum += delta;
    b.v0 += ((b.v1 << 4u) + k[0]) ^ (b.v1 + sum) ^ ((b.v1 >> 5u) + k[1]);
    b.v1 += ((b.v0 << 4u) + k[2]) ^ (b.v0 + sum) ^ ((b.v0 >> 5u) + k[3]);
  }
  return b;
}

TeaBlock xtea_encrypt_loop(TeaBlock b, const uint32_t k[4], uint32_t rounds) {
  const uint32_t delta = 0x9e3779b9u;
  uint32_t sum = 0u;
  for (uint32_t i = 0u; i < rounds; ++i) {
    b.v0 += (((b.v1 << 4u) ^ (b.v1 >> 5u)) + b.v1) ^ (sum + k[sum & 3u]);
    sum += delta;
    b.v1 +=
        (((b.v0 << 4u) ^ (b.v0 >> 5u)) + b.v0) ^ (sum + k[(sum >> 11u) & 3u]);
  }
  return b;
}

TeaBlock xtea_decrypt_loop(TeaBlock b, const uint32_t k[4], uint32_t rounds) {
  const uint32_t delta = 0x9e3779b9u;
  uint32_t sum = delta * rounds;
  for (uint32_t i = 0u; i < rounds; ++i) {
    b.v1 -=
        (((b.v0 << 4u) ^ (b.v0 >> 5u)) + b.v0) ^ (sum + k[(sum >> 11u) & 3u]);
    sum -= delta;
    b.v0 -= (((b.v1 << 4u) ^ (b.v1 >> 5u)) + b.v1) ^ (sum + k[sum & 3u]);
  }
  return b;
}

uint32_t xxtea_mx_mix(uint32_t y, uint32_t z, uint32_t sum, uint32_t p,
                      uint32_t e, const uint32_t k[4]) {
  uint32_t t0 = ((z >> 5u) ^ (y << 2u)) + ((y >> 3u) ^ (z << 4u));
  uint32_t t1 = (sum ^ y) + (k[(p & 3u) ^ e] ^ z);
  return t0 ^ t1;
}

void tea_cbc_encrypt(const TeaBlock *in, TeaBlock *out, size_t n,
                     const uint32_t k[4], TeaBlock iv) {
  TeaBlock prev = iv;
  for (size_t i = 0; i < n; ++i) {
    TeaBlock x = {in[i].v0 ^ prev.v0, in[i].v1 ^ prev.v1};
    prev = tea_encrypt_loop(x, k);
    out[i] = prev;
  }
}

void tea_ctr_crypt(const TeaBlock *in, TeaBlock *out, size_t n,
                   const uint32_t k[4], uint32_t nonce, uint32_t ctr) {
  for (size_t i = 0; i < n; ++i) {
    TeaBlock ks = tea_encrypt_loop((TeaBlock){nonce, ctr + (uint32_t)i}, k);
    out[i] = (TeaBlock){in[i].v0 ^ ks.v0, in[i].v1 ^ ks.v1};
  }
}

void tea_encrypt_ptr_pair(uint32_t v[2], const uint32_t k[4]) {
  TeaBlock b = tea_encrypt_loop((TeaBlock){v[0], v[1]}, k);
  v[0] = b.v0;
  v[1] = b.v1;
}

uint32_t tea_roundtrip_match(TeaBlock plain, const uint32_t k[4]) {
  TeaBlock c = tea_encrypt_loop(plain, k);
  TeaBlock p = tea_decrypt_loop(c, k);
  return (uint32_t)(p.v0 == plain.v0 && p.v1 == plain.v1);
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc ^ (uint32_t)(unsigned char)argv[0][0];
  uint32_t k[4] = {0x01234567u + seed, 0x89abcdefu ^ seed, 0xfedcba98u + seed,
                   0x76543210u ^ (seed << 4u)};
  TeaBlock plain[8];
  TeaBlock cbc[8];
  TeaBlock ctr[8];
  for (size_t i = 0; i < 8u; ++i)
    plain[i] = (TeaBlock){seed + (uint32_t)i * 19u, seed ^ (uint32_t)i * 37u};
  TeaBlock e1 = tea_encrypt_loop(plain[0], k);
  TeaBlock e2 = tea_encrypt_unrolled4(plain[0], k);
  TeaBlock d1 = tea_decrypt_loop(e1, k);
  TeaBlock e3 = tea_encrypt_rounds(plain[1], k, 16u);
  TeaBlock xe = xtea_encrypt_loop(plain[2], k, 32u);
  TeaBlock xd = xtea_decrypt_loop(xe, k, 32u);
  uint32_t mx = xxtea_mx_mix(plain[0].v0, plain[0].v1, 0x9e3779b9u, 1u, 2u, k);
  tea_cbc_encrypt(plain, cbc, 8u, k, plain[7]);
  tea_ctr_crypt(plain, ctr, 8u, k, seed, 0u);
  uint32_t pair[2] = {plain[3].v0, plain[3].v1};
  tea_encrypt_ptr_pair(pair, k);
  uint32_t ok = tea_roundtrip_match(plain[4], k);
  uint32_t sum = e1.v0 ^ e2.v1 ^ d1.v0 ^ e3.v1 ^ xe.v0 ^ xd.v1 ^ mx ^
                 cbc[7].v0 ^ ctr[7].v1 ^ pair[0] ^ pair[1] ^ ok ^
                 (uint32_t)(argv[0][0] == 0);
  return (int)(sum & 0x7fu);
}
