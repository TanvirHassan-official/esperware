#include <stddef.h>
#include <stdint.h>

// Contrasts first-order, in-place, second-order, XOR, zigzag, and FoR deltas.
void delta_encode_u32(const uint32_t *in, size_t len, uint32_t *out) {
  if (len == 0u)
    return;
  out[0] = in[0];
  for (size_t i = 1u; i < len; ++i)
    out[i] = in[i] - in[i - 1u];
}

void delta_decode_u32(const uint32_t *in, size_t len, uint32_t *out) {
  if (len == 0u)
    return;
  uint32_t acc = in[0];
  out[0] = acc;
  for (size_t i = 1u; i < len; ++i) {
    acc += in[i];
    out[i] = acc;
  }
}

void delta_encode_inplace_rev(uint32_t *data, size_t len) {
  for (size_t i = len; i > 1u; --i)
    data[i - 1u] -= data[i - 2u];
}

void delta_decode_inplace_fwd(uint32_t *data, size_t len) {
  for (size_t i = 1u; i < len; ++i)
    data[i] += data[i - 1u];
}

void delta_encode_order2(const uint32_t *in, size_t len, uint32_t *out) {
  if (len == 0u)
    return;
  out[0] = in[0];
  if (len == 1u)
    return;
  out[1] = in[1] - in[0];
  for (size_t i = 2u; i < len; ++i)
    out[i] = (in[i] - in[i - 1u]) - (in[i - 1u] - in[i - 2u]);
}

void delta_decode_order2(const uint32_t *in, size_t len, uint32_t *out) {
  if (len == 0u)
    return;
  out[0] = in[0];
  if (len == 1u)
    return;
  uint32_t d = in[1];
  uint32_t v = in[0] + d;
  out[1] = v;
  for (size_t i = 2u; i < len; ++i) {
    d += in[i];
    v += d;
    out[i] = v;
  }
}

void delta_encode_xor_u32(const uint32_t *in, size_t len, uint32_t *out) {
  if (len == 0u)
    return;
  out[0] = in[0];
  for (size_t i = 1u; i < len; ++i)
    out[i] = in[i] ^ in[i - 1u];
}

void delta_decode_xor_u32(const uint32_t *in, size_t len, uint32_t *out) {
  if (len == 0u)
    return;
  uint32_t acc = in[0];
  out[0] = acc;
  for (size_t i = 1u; i < len; ++i) {
    acc ^= in[i];
    out[i] = acc;
  }
}

void delta_encode_zigzag(const int32_t *in, size_t len, uint32_t *out) {
  if (len == 0u)
    return;
  uint32_t prev = 0u;
  for (size_t i = 0; i < len; ++i) {
    uint32_t cur = (uint32_t)in[i];
    uint32_t diff = cur - prev;
    uint32_t sign_mask = 0u - (diff >> 31u);
    out[i] = (diff << 1u) ^ sign_mask;
    prev = cur;
  }
}

void delta_decode_zigzag(const uint32_t *in, size_t len, int32_t *out) {
  uint32_t acc = 0u;
  for (size_t i = 0; i < len; ++i) {
    uint32_t z = in[i];
    uint32_t diff = (z >> 1u) ^ (0u - (z & 1u));
    acc += diff;
    out[i] = (int32_t)acc;
  }
}

uint32_t delta_encode_for(const uint32_t *in, size_t len, uint32_t *out) {
  if (len == 0u)
    return 0u;
  uint32_t base = in[0];
  for (size_t i = 1u; i < len; ++i) {
    if (in[i] < base)
      base = in[i];
  }
  for (size_t i = 0; i < len; ++i)
    out[i] = in[i] - base;
  return base;
}

int main(int argc, char **argv) {
  uint32_t src[48];
  int32_t ssrc[48];
  uint32_t buf[48];
  uint32_t dec[48];
  int32_t sdec[48];
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0] * 5u;
  for (size_t i = 0; i < 48u; ++i) {
    src[i] = seed + (uint32_t)(i * i + i * 3u);
    ssrc[i] = (int32_t)((seed & 0xffu) + (uint32_t)i * 7u) - 100;
  }
  uint32_t acc = 0u;
  delta_encode_u32(src, 48u, buf);
  delta_decode_u32(buf, 48u, dec);
  acc ^= dec[47] ^ buf[13];
  delta_encode_inplace_rev(dec, 48u);
  acc ^= dec[19];
  delta_decode_inplace_fwd(dec, 48u);
  acc ^= dec[47];
  delta_encode_order2(src, 48u, buf);
  delta_decode_order2(buf, 48u, dec);
  acc ^= dec[41] ^ buf[7];
  delta_encode_xor_u32(src, 48u, buf);
  delta_decode_xor_u32(buf, 48u, dec);
  acc ^= dec[29] ^ buf[11];
  delta_encode_zigzag(ssrc, 48u, buf);
  delta_decode_zigzag(buf, 48u, sdec);
  acc ^= (uint32_t)sdec[23] ^ buf[5];
  uint32_t base = delta_encode_for(src, 48u, buf);
  acc ^= base ^ buf[47];
  return (int)((acc ^ (uint32_t)(argv[0][0] == 0)) & 0x7fu);
}
