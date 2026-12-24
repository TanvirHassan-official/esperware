#include <stddef.h>
#include <stdint.h>

// Variants contrast Rabinowitz-Wagon radices, arctan formulas, and fixed-point series.
uint32_t spigot_pi_rw_basic(unsigned digits) {
  if (digits > 20u)
    digits = 20u;
  uint32_t a[72];
  unsigned len = (10u * digits) / 3u + 1u;
  for (unsigned i = 0u; i < len; ++i)
    a[i] = 2u;
  uint32_t nines = 0u;
  uint32_t predigit = 0u;
  uint32_t hash = 0u;
  for (unsigned j = 0u; j < digits; ++j) {
    uint32_t q = 0u;
    for (unsigned i = len; i > 0u; --i) {
      uint32_t idx = i - 1u;
      uint32_t x = 10u * a[idx] + q * i;
      uint32_t den = 2u * i - 1u;
      a[idx] = x % den;
      q = x / den;
    }
    a[0] = q % 10u;
    q /= 10u;
    if (q == 9u) {
      ++nines;
    } else if (q == 10u) {
      hash = hash * 31u + (predigit + 1u);
      predigit = 0u;
      nines = 0u;
    } else {
      hash = hash * 31u + predigit;
      predigit = q;
      for (unsigned k = 0u; k < nines; ++k)
        hash = hash * 31u + 9u;
      nines = 0u;
    }
  }
  return hash * 31u + predigit;
}

uint32_t spigot_pi_rw_base10000(unsigned chunks) {
  if (chunks > 6u)
    chunks = 6u;
  uint32_t r[96];
  unsigned n = chunks * 14u;
  for (unsigned i = 0u; i < n; ++i)
    r[i] = 2000u;
  uint32_t c = 0u;
  uint32_t acc = 0u;
  for (unsigned k = n; k > 0u; k -= 14u) {
    uint32_t d = 0u;
    for (unsigned i = k; i > 0u; --i) {
      d += r[i - 1u] * 10000u;
      uint32_t b = 2u * i - 1u;
      r[i - 1u] = d % b;
      d /= b;
      if (i > 1u)
        d *= i - 1u;
    }
    acc = acc * 131u + (c + d / 10000u);
    c = d % 10000u;
  }
  return acc;
}

uint32_t spigot_pi_rw_digit_sum(unsigned digits) {
  if (digits > 20u)
    digits = 20u;
  uint32_t a[72];
  unsigned len = (10u * digits) / 3u + 1u;
  for (unsigned i = 0u; i < len; ++i)
    a[i] = 2u;
  uint32_t sum = 0u;
  uint32_t nines = 0u;
  uint32_t predigit = 0u;
  for (unsigned j = 0u; j < digits; ++j) {
    uint32_t q = 0u;
    for (unsigned i = len; i > 0u; --i) {
      uint32_t x = 10u * a[i - 1u] + q * i;
      uint32_t den = 2u * i - 1u;
      a[i - 1u] = x % den;
      q = x / den;
    }
    a[0] = q % 10u;
    q /= 10u;
    if (q == 9u) {
      ++nines;
    } else if (q == 10u) {
      sum += predigit + 1u;
      predigit = 0u;
      nines = 0u;
    } else {
      sum += predigit + 9u * nines;
      predigit = q;
      nines = 0u;
    }
  }
  return sum + predigit;
}

uint32_t spigot_pi_rw_xor_pack(unsigned digits) {
  if (digits > 16u)
    digits = 16u;
  uint32_t a[60];
  unsigned len = (10u * digits) / 3u + 1u;
  for (unsigned i = 0u; i < len; ++i)
    a[i] = 2u;
  uint32_t out = 0u;
  for (unsigned j = 0u; j < digits; ++j) {
    uint32_t q = 0u;
    for (unsigned i = len; i > 0u; --i) {
      uint32_t x = 10u * a[i - 1u] + q * i;
      uint32_t den = 2u * i - 1u;
      a[i - 1u] = x % den;
      q = x / den;
    }
    a[0] = q % 10u;
    out = ((out << 4u) | (out >> 28u)) ^ (q / 10u);
  }
  return out;
}

uint32_t spigot_pi_rw_base16(unsigned digits) {
  if (digits > 16u)
    digits = 16u;
  uint32_t a[80];
  unsigned len = 4u * digits + 1u;
  for (unsigned i = 0u; i < len; ++i)
    a[i] = 2u;
  uint32_t acc = 0u;
  for (unsigned j = 0u; j < digits; ++j) {
    uint32_t q = 0u;
    for (unsigned i = len; i > 0u; --i) {
      uint32_t x = 16u * a[i - 1u] + q * i;
      uint32_t den = 2u * i - 1u;
      a[i - 1u] = x % den;
      q = x / den;
    }
    a[0] = q & 0xfu;
    acc = (acc * 17u) ^ (q >> 4u);
  }
  return acc;
}

static uint64_t arctan_inv_q32(uint64_t inv_x, unsigned terms) {
  uint64_t x2 = inv_x * inv_x;
  uint64_t term = (1ull << 32u) / inv_x;
  uint64_t sum = term;
  for (unsigned k = 1u; k < terms; ++k) {
    term /= x2;
    if (term == 0u)
      break;
    uint64_t contrib = term / (uint64_t)(2u * k + 1u);
    sum = (k & 1u) ? (sum - contrib) : (sum + contrib);
  }
  return sum;
}

uint64_t spigot_pi_arctan_machin(unsigned terms) {
  uint64_t a = arctan_inv_q32(5u, terms);
  uint64_t b = arctan_inv_q32(239u, terms);
  return 16u * a - 4u * b;
}

uint64_t spigot_pi_arctan_stormer(unsigned terms) {
  uint64_t a = arctan_inv_q32(57u, terms);
  uint64_t b = arctan_inv_q32(239u, terms);
  uint64_t c = arctan_inv_q32(682u, terms);
  uint64_t d = arctan_inv_q32(12943u, terms);
  return 44u * a + 7u * b - 12u * c + 24u * d;
}

uint64_t spigot_pi_arctan_euler(unsigned terms) {
  return 4u * (arctan_inv_q32(2u, terms) + arctan_inv_q32(3u, terms));
}

uint64_t spigot_pi_leibniz_paired(unsigned terms) {
  uint64_t sum = 0u;
  for (unsigned k = 0u; k < terms; ++k) {
    uint64_t a = (uint64_t)(4u * k + 1u);
    uint64_t b = (uint64_t)(4u * k + 3u);
    sum += (8ull << 32u) / (a * b);
  }
  return sum;
}

uint64_t spigot_pi_nilakantha_q32(unsigned terms) {
  uint64_t sum = 3ull << 32u;
  for (unsigned k = 1u; k <= terms; ++k) {
    uint64_t t = (uint64_t)(2u * k);
    uint64_t den = t * (t + 1u) * (t + 2u);
    uint64_t contrib = (4ull << 32u) / den;
    sum = (k & 1u) ? (sum + contrib) : (sum - contrib);
  }
  return sum;
}

uint64_t spigot_pi_wallis_q32(unsigned pairs) {
  uint64_t prod = 2ull << 32u;
  for (unsigned k = 1u; k <= pairs; ++k) {
    uint64_t num = 4ull * (uint64_t)k * (uint64_t)k;
    uint64_t den = num - 1ull;
    prod = (prod * num) / den;
  }
  return prod;
}

int main(int argc, char **argv) {
  uint32_t base = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  unsigned digits = 8u + (base % 10u);
  unsigned chunks = 2u + (base % 4u);
  unsigned terms = 12u + (base % 16u);
  uint64_t mix = (uint64_t)spigot_pi_rw_basic(digits) ^
                 (uint64_t)spigot_pi_rw_base10000(chunks) ^
                 (uint64_t)spigot_pi_rw_digit_sum(digits) ^
                 (uint64_t)spigot_pi_rw_xor_pack(digits) ^
                 (uint64_t)spigot_pi_rw_base16(digits) ^
                 spigot_pi_arctan_machin(terms) ^
                 spigot_pi_arctan_stormer(terms) ^
                 spigot_pi_arctan_euler(terms) ^
                 spigot_pi_leibniz_paired(terms) ^
                 spigot_pi_nilakantha_q32(terms) ^
                 spigot_pi_wallis_q32(terms);
  return (int)((mix ^ (mix >> 32u)) & 0x7fu) + (argv[0][0] == 0);
}
