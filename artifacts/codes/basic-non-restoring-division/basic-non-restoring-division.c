#include <stddef.h>
#include <stdint.h>

typedef struct {
  uint32_t quotient;
  uint32_t remainder;
} DivResult;

// Variants contrast signed remainder control flow, masked add/sub, and width.
DivResult div_nonrestore_u32_branch(uint32_t dividend, uint32_t divisor) {
  DivResult out = {0u, 0u};
  if (divisor == 0u)
    return out;
  int64_t rem = 0;
  int64_t d = (int64_t)divisor;
  uint32_t quo = 0u;
  for (int i = 31; i >= 0; --i) {
    rem = rem * 2 + (int64_t)((dividend >> (unsigned)i) & 1u);
    quo <<= 1u;
    if (rem >= 0) {
      rem -= d;
    } else {
      rem += d;
    }
    if (rem >= 0)
      quo |= 1u;
  }
  if (rem < 0)
    rem += d;
  out.quotient = quo;
  out.remainder = (uint32_t)rem;
  return out;
}

DivResult div_nonrestore_u32_unsigned(uint32_t dividend, uint32_t divisor) {
  DivResult out = {0u, 0u};
  if (divisor == 0u)
    return out;
  uint64_t rem = 0u;
  uint64_t d = (uint64_t)divisor;
  uint32_t quo = 0u;
  for (int i = 31; i >= 0; --i) {
    uint64_t neg = rem >> 63u;
    rem = (rem << 1u) | ((dividend >> (unsigned)i) & 1u);
    if (neg == 0u) {
      rem -= d;
    } else {
      rem += d;
    }
    quo = (quo << 1u) | (uint32_t)((rem >> 63u) ^ 1u);
  }
  if ((rem >> 63u) != 0u)
    rem += d;
  out.quotient = quo;
  out.remainder = (uint32_t)rem;
  return out;
}

DivResult div_nonrestore_u32_branchless(uint32_t dividend, uint32_t divisor) {
  DivResult out = {0u, 0u};
  if (divisor == 0u)
    return out;
  uint64_t rem = 0u;
  uint64_t d = (uint64_t)divisor;
  uint32_t quo = 0u;
  for (int i = 31; i >= 0; --i) {
    uint64_t sign_mask = 0u - (rem >> 63u);
    rem = (rem << 1u) | ((dividend >> (unsigned)i) & 1u);
    uint64_t delta = (d ^ ~sign_mask) + (sign_mask ^ 1u);
    rem += delta;
    quo = (quo << 1u) | (uint32_t)((rem >> 63u) ^ 1u);
  }
  uint64_t fix_mask = 0u - (rem >> 63u);
  rem += d & fix_mask;
  out.quotient = quo;
  out.remainder = (uint32_t)rem;
  return out;
}

DivResult div_nonrestore_u32_dual_acc(uint32_t dividend, uint32_t divisor) {
  DivResult out = {0u, 0u};
  if (divisor == 0u)
    return out;
  int64_t rem = 0;
  int64_t d = (int64_t)divisor;
  uint32_t q_pos = 0u;
  uint32_t q_neg = 0u;
  for (int i = 31; i >= 0; --i) {
    q_pos <<= 1u;
    q_neg <<= 1u;
    int64_t next_bit = (int64_t)((dividend >> (unsigned)i) & 1u);
    if (rem >= 0) {
      rem = rem * 2 + next_bit - d;
      q_pos |= 1u;
    } else {
      rem = rem * 2 + next_bit + d;
      q_neg |= 1u;
    }
  }
  uint32_t q = q_pos - q_neg;
  if (rem < 0) {
    rem += d;
    q -= 1u;
  }
  out.quotient = q;
  out.remainder = (uint32_t)rem;
  return out;
}

DivResult div_nonrestore_u32_q_shift(uint32_t dividend, uint32_t divisor) {
  DivResult out = {0u, 0u};
  if (divisor == 0u)
    return out;
  uint64_t rem = 0u;
  uint64_t d = (uint64_t)divisor;
  uint32_t quo = dividend;
  for (unsigned i = 0u; i < 32u; ++i) {
    uint64_t neg = rem >> 63u;
    uint64_t carry = (uint64_t)(quo >> 31u);
    quo <<= 1u;
    rem = (rem << 1u) | carry;
    rem = neg ? (rem + d) : (rem - d);
    quo |= (uint32_t)((rem >> 63u) ^ 1u);
  }
  if ((rem >> 63u) != 0u)
    rem += d;
  out.quotient = quo;
  out.remainder = (uint32_t)rem;
  return out;
}

DivResult div_nonrestore_u32_u64_pair(uint32_t dividend, uint32_t divisor) {
  DivResult out = {0u, 0u};
  if (divisor == 0u)
    return out;
  uint64_t rem = 0u;
  uint64_t quo = (uint64_t)dividend;
  uint64_t d = (uint64_t)divisor;
  for (unsigned i = 0u; i < 32u; ++i) {
    uint64_t sign = rem >> 63u;
    rem = (rem << 1u) | ((quo >> 31u) & 1u);
    quo = (quo << 1u) & 0xffffffffu;
    if (sign != 0u) {
      rem += d;
    } else {
      rem -= d;
    }
    quo |= (rem >> 63u) ^ 1u;
  }
  rem += d & (0u - (rem >> 63u));
  out.quotient = (uint32_t)quo;
  out.remainder = (uint32_t)rem;
  return out;
}

DivResult div_nonrestore_u32_unroll4(uint32_t dividend, uint32_t divisor) {
  DivResult out = {0u, 0u};
  if (divisor == 0u)
    return out;
  uint64_t rem = 0u;
  uint64_t d = (uint64_t)divisor;
  uint32_t quo = dividend;
  for (unsigned i = 0u; i < 8u; ++i) {
    for (unsigned j = 0u; j < 4u; ++j) {
      uint64_t sign = rem >> 63u;
      uint64_t carry = (uint64_t)(quo >> 31u);
      quo <<= 1u;
      rem = (rem << 1u) | carry;
      rem = sign ? (rem + d) : (rem - d);
      quo |= (uint32_t)((rem >> 63u) ^ 1u);
    }
  }
  rem += d & (0u - (rem >> 63u));
  out.quotient = quo;
  out.remainder = (uint32_t)rem;
  return out;
}

uint32_t div_nonrestore_u16_narrow(uint16_t dividend, uint16_t divisor) {
  if (divisor == 0u)
    return 0u;
  int32_t rem = 0;
  int32_t d = (int32_t)divisor;
  uint16_t quo = 0u;
  for (int i = 15; i >= 0; --i) {
    rem = rem * 2 + (int32_t)(((uint32_t)dividend >> (unsigned)i) & 1u);
    rem = rem >= 0 ? (rem - d) : (rem + d);
    quo = (uint16_t)((quo << 1u) | (uint16_t)(rem >= 0 ? 1u : 0u));
  }
  if (rem < 0)
    rem += d;
  return ((uint32_t)quo << 16u) | (uint32_t)rem;
}

uint64_t div_nonrestore_u64_wide(uint64_t dividend, uint64_t divisor) {
  if (divisor == 0u)
    return 0u;
  uint64_t rem = 0u;
  uint64_t quo = 0u;
  uint64_t neg = 0u;
  for (int i = 63; i >= 0; --i) {
    uint64_t carry = rem >> 63u;
    rem = (rem << 1u) | ((dividend >> (unsigned)i) & 1u);
    if (neg == 0u) {
      uint64_t borrow = (carry == 0u && rem < divisor) ? 1u : 0u;
      rem -= divisor;
      neg = borrow;
    } else {
      uint64_t new_rem = rem + divisor;
      uint64_t cy = (new_rem < rem) ? 1u : 0u;
      rem = new_rem;
      neg = (carry | cy) ^ 1u;
    }
    quo = (quo << 1u) | (neg ^ 1u);
  }
  if (neg != 0u)
    rem += divisor;
  return quo ^ (rem << 1u);
}

int32_t div_nonrestore_signed_mag(int32_t dividend, int32_t divisor) {
  if (divisor == 0)
    return 0;
  uint32_t ua = dividend < 0 ? 0u - (uint32_t)dividend : (uint32_t)dividend;
  uint32_t ub = divisor < 0 ? 0u - (uint32_t)divisor : (uint32_t)divisor;
  DivResult r = div_nonrestore_u32_branchless(ua, ub);
  uint32_t neg_q = (uint32_t)((dividend < 0) != (divisor < 0));
  uint32_t neg_r = (uint32_t)(dividend < 0);
  uint32_t q_bits = neg_q ? (0u - r.quotient) : r.quotient;
  uint32_t r_bits = neg_r ? (0u - r.remainder) : r.remainder;
  return (int32_t)(q_bits ^ (r_bits * 5u));
}

uint32_t div_nonrestore_batch_array(const uint32_t *nums, const uint32_t *dens,
                                    size_t count) {
  uint32_t acc = 0u;
  for (size_t i = 0u; i < count; ++i) {
    DivResult r = div_nonrestore_u32_branchless(nums[i], dens[i] | 1u);
    acc += r.quotient ^ (r.remainder << 1u);
  }
  return acc;
}

int main(int argc, char **argv) {
  uint32_t nums[32];
  uint32_t dens[32];
  uint32_t base = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0u; i < 32u; ++i) {
    nums[i] = (base + (uint32_t)i * 61u) * 2654435761u;
    dens[i] = ((base + (uint32_t)i * 23u) & 0xfffu) + 5u;
  }
  uint32_t a = nums[0];
  uint32_t b = dens[0];
  DivResult r0 = div_nonrestore_u32_branch(a, b);
  DivResult r1 = div_nonrestore_u32_unsigned(a, b);
  DivResult r2 = div_nonrestore_u32_branchless(a, b);
  DivResult r3 = div_nonrestore_u32_dual_acc(a, b);
  DivResult r4 = div_nonrestore_u32_q_shift(a, b);
  DivResult r5 = div_nonrestore_u32_u64_pair(a, b);
  DivResult r6 = div_nonrestore_u32_unroll4(a, b);
  uint32_t r7 = div_nonrestore_u16_narrow((uint16_t)a, (uint16_t)(b | 1u));
  uint64_t r8 = div_nonrestore_u64_wide(((uint64_t)a << 19u) | b, (uint64_t)b * 17u + 1u);
  int32_t r9 = div_nonrestore_signed_mag((int32_t)(a | 0x80000000u), (int32_t)b);
  uint32_t r10 = div_nonrestore_batch_array(nums, dens, 32u);
  uint32_t mix = (r0.quotient + r0.remainder) ^ (r1.quotient + r1.remainder) ^
                 (r2.quotient + r2.remainder) ^ (r3.quotient + r3.remainder) ^
                 (r4.quotient + r4.remainder) ^ (r5.quotient + r5.remainder) ^
                 (r6.quotient + r6.remainder) ^ r7 ^ (uint32_t)(r8 ^ (r8 >> 32u)) ^
                 (uint32_t)r9 ^ r10;
  return (int)(mix & 0x7fu) + (argv[0][0] == 0);
}
