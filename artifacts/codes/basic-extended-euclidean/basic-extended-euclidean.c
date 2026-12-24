#include <stddef.h>
#include <stdint.h>

struct egcd_result {
  int64_t g;
  int64_t x;
  int64_t y;
};

struct diophantine_result {
  uint32_t solvable;
  int64_t x;
  int64_t y;
};

struct egcd_result egcd_iter(int64_t a, int64_t b) {
  int64_t old_r = a, r = b;
  int64_t old_s = 1, s = 0;
  int64_t old_t = 0, t = 1;
  while (r != 0) {
    int64_t q = old_r / r;
    int64_t next_r = old_r - q * r;
    int64_t next_s = old_s - q * s;
    int64_t next_t = old_t - q * t;
    old_r = r;
    r = next_r;
    old_s = s;
    s = next_s;
    old_t = t;
    t = next_t;
  }
  struct egcd_result res = {old_r, old_s, old_t};
  return res;
}

struct egcd_result egcd_recursive(int64_t a, int64_t b) {
  if (b == 0) {
    struct egcd_result base = {a, 1, 0};
    return base;
  }
  struct egcd_result sub = egcd_recursive(b, a % b);
  struct egcd_result res = {sub.g, sub.y, sub.x - (a / b) * sub.y};
  return res;
}

struct egcd_result egcd_explicit_stack(int64_t a, int64_t b) {
  int64_t quots[128];
  size_t top = 0;
  while (b != 0 && top < 128u) {
    quots[top++] = a / b;
    int64_t r = a % b;
    a = b;
    b = r;
  }
  int64_t x = 1, y = 0;
  while (top > 0u) {
    int64_t q = quots[--top];
    int64_t next_x = y;
    int64_t next_y = x - q * y;
    x = next_x;
    y = next_y;
  }
  struct egcd_result res = {a, x, y};
  return res;
}

struct egcd_result egcd_half_bezout(int64_t a, int64_t b) {
  int64_t orig_a = a, orig_b = b;
  int64_t old_r = a, r = b;
  int64_t old_s = 1, s = 0;
  while (r != 0) {
    int64_t q = old_r / r;
    int64_t next_r = old_r - q * r;
    int64_t next_s = old_s - q * s;
    old_r = r;
    r = next_r;
    old_s = s;
    s = next_s;
  }
  int64_t y = orig_b == 0 ? 0 : (old_r - orig_a * old_s) / orig_b;
  struct egcd_result res = {old_r, old_s, y};
  return res;
}

struct egcd_result egcd_unsigned_track(uint64_t a, uint64_t b) {
  uint64_t old_r = a, r = b;
  uint64_t old_s = 1u, s = 0u;
  uint64_t old_t = 0u, t = 1u;
  uint32_t flip = 0u;
  while (r != 0u) {
    uint64_t q = old_r / r;
    uint64_t next_r = old_r - q * r;
    uint64_t next_s = old_s + q * s;
    uint64_t next_t = old_t + q * t;
    old_r = r;
    r = next_r;
    old_s = s;
    s = next_s;
    old_t = t;
    t = next_t;
    flip ^= 1u;
  }
  int64_t x = flip != 0u ? -(int64_t)old_s : (int64_t)old_s;
  int64_t y = flip != 0u ? (int64_t)old_t : -(int64_t)old_t;
  struct egcd_result res = {(int64_t)old_r, x, y};
  return res;
}

uint64_t egcd_mod_inverse(uint64_t a, uint64_t mod) {
  if (mod <= 1u)
    return 0u;
  struct egcd_result r = egcd_iter((int64_t)(a % mod), (int64_t)mod);
  if (r.g != 1)
    return 0u;
  int64_t x = r.x % (int64_t)mod;
  if (x < 0)
    x += (int64_t)mod;
  return (uint64_t)x;
}

uint64_t egcd_mod_inverse_branchless(uint64_t a, uint64_t mod) {
  if (mod <= 1u)
    return 0u;
  struct egcd_result r = egcd_iter((int64_t)(a % mod), (int64_t)mod);
  int64_t m = (int64_t)mod;
  int64_t x = r.x % m;
  uint64_t neg = 0ULL - (uint64_t)(x < 0);
  uint64_t adj = ((uint64_t)x + (neg & mod));
  uint64_t valid = 0ULL - (uint64_t)(r.g == 1);
  return adj & valid;
}

struct diophantine_result egcd_diophantine_solve(int64_t a, int64_t b,
                                                 int64_t c) {
  struct diophantine_result out = {0u, 0, 0};
  if (a == 0 && b == 0) {
    out.solvable = (uint32_t)(c == 0);
    return out;
  }
  struct egcd_result r = egcd_iter(a, b);
  if (c % r.g != 0)
    return out;
  int64_t scale = c / r.g;
  out.solvable = 1u;
  out.x = r.x * scale;
  out.y = r.y * scale;
  return out;
}

uint64_t egcd_crt_pair(uint64_t r1, uint64_t m1, uint64_t r2, uint64_t m2) {
  uint64_t inv = egcd_mod_inverse(m1, m2);
  if (inv == 0u)
    return 0u;
  uint64_t diff = (r2 % m2 + m2 - (r1 % m2)) % m2;
  uint64_t k = (diff * inv) % m2;
  return (r1 % m1) + m1 * k;
}

struct egcd_result egcd_binary_ext(uint64_t x, uint64_t y) {
  uint64_t g = 1u;
  while (((x | y) & 1u) == 0u && x != 0u && y != 0u) {
    x >>= 1;
    y >>= 1;
    g <<= 1;
  }
  int64_t u = (int64_t)x, v = (int64_t)y;
  int64_t a = 1, b = 0, c = 0, d = 1;
  while (u != 0) {
    while ((u & 1) == 0) {
      u /= 2;
      if (((a | b) & 1) != 0) {
        a += (int64_t)y;
        b -= (int64_t)x;
      }
      a /= 2;
      b /= 2;
    }
    while ((v & 1) == 0) {
      v /= 2;
      if (((c | d) & 1) != 0) {
        c += (int64_t)y;
        d -= (int64_t)x;
      }
      c /= 2;
      d /= 2;
    }
    if (u >= v) {
      u -= v;
      a -= c;
      b -= d;
    } else {
      v -= u;
      c -= a;
      d -= b;
    }
  }
  struct egcd_result res = {(int64_t)g * v, c, d};
  return res;
}

void egcd_batch_inverses(const uint64_t *values, uint64_t *out, size_t count,
                         uint64_t mod) {
  for (size_t i = 0; i < count; ++i)
    out[i] = egcd_mod_inverse(values[i], mod);
}

int main(int argc, char **argv) {
  uint64_t a = (uint64_t)(unsigned)argc * 7u + (unsigned char)argv[0][0] + 19u;
  uint64_t b = 101u + ((uint64_t)(unsigned)argc & 15u) * 2u;
  uint64_t vals[12];
  uint64_t invs[12];
  for (size_t i = 0; i < 12u; ++i)
    vals[i] = a + (uint64_t)(i * 3u + 1u);

  struct egcd_result r1 = egcd_iter((int64_t)a, (int64_t)b);
  struct egcd_result r2 = egcd_recursive((int64_t)a, (int64_t)b);
  struct egcd_result r3 = egcd_explicit_stack((int64_t)a, (int64_t)b);
  struct egcd_result r4 = egcd_half_bezout((int64_t)a, (int64_t)b);
  struct egcd_result r5 = egcd_unsigned_track(a, b);
  uint64_t r6 = egcd_mod_inverse(a, b);
  uint64_t r7 = egcd_mod_inverse_branchless(a, b);
  struct diophantine_result r8 =
      egcd_diophantine_solve((int64_t)a, (int64_t)b, (int64_t)(a + b));
  uint64_t r9 = egcd_crt_pair(a % 13u, 13u, b % 17u, 17u);
  struct egcd_result r10 = egcd_binary_ext(a, b);
  egcd_batch_inverses(vals, invs, 12u, b);

  uint64_t acc = (uint64_t)(r1.g + r1.x + r1.y + r2.x + r3.y + r4.y + r5.x) +
                 r6 + r7 + r8.solvable + (uint64_t)(r8.x + r8.y) + r9 +
                 (uint64_t)(r10.g + r10.x + r10.y);
  for (size_t i = 0; i < 12u; ++i)
    acc ^= invs[i];
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
