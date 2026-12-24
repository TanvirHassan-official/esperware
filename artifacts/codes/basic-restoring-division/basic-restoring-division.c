#include <stddef.h>
#include <stdint.h>

typedef struct {
  uint32_t quotient;
  uint32_t remainder;
} DivResult;

// Variants contrast branchy restore, masked restore, shift-register layouts, and widths.
DivResult div_restore_u32_branch(uint32_t dividend, uint32_t divisor) {
  DivResult out = {0u, 0u};
  if (divisor == 0u)
    return out;
  uint32_t rem = 0u;
  uint32_t quo = 0u;
  for (int i = 31; i >= 0; --i) {
    rem = (rem << 1u) | ((dividend >> (unsigned)i) & 1u);
    quo <<= 1u;
    if (rem >= divisor) {
      rem -= divisor;
      quo |= 1u;
    }
  }
  out.quotient = quo;
  out.remainder = rem;
  return out;
}

DivResult div_restore_u32_sub_restore(uint32_t dividend, uint32_t divisor) {
  DivResult out = {0u, 0u};
  if (divisor == 0u)
    return out;
  uint64_t rem = 0u;
  uint32_t quo = 0u;
  for (int i = 31; i >= 0; --i) {
    rem = (rem << 1u) | ((dividend >> (unsigned)i) & 1u);
    rem -= (uint64_t)divisor;
    quo <<= 1u;
    if ((rem >> 63u) != 0u) {
      rem += (uint64_t)divisor;
    } else {
      quo |= 1u;
    }
  }
  out.quotient = quo;
  out.remainder = (uint32_t)rem;
  return out;
}

DivResult div_restore_u32_branchless(uint32_t dividend, uint32_t divisor) {
  DivResult out = {0u, 0u};
  if (divisor == 0u)
    return out;
  uint64_t rem = 0u;
  uint32_t quo = 0u;
  for (int i = 31; i >= 0; --i) {
    rem = (rem << 1u) | ((dividend >> (unsigned)i) & 1u);
    uint64_t diff = rem - (uint64_t)divisor;
    uint64_t borrow = diff >> 63u;
    uint64_t keep_mask = 0u - (borrow ^ 1u);
    rem = (diff & keep_mask) | (rem & ~keep_mask);
    quo = (quo << 1u) | (uint32_t)(borrow ^ 1u);
  }
  out.quotient = quo;
  out.remainder = (uint32_t)rem;
  return out;
}

DivResult div_restore_u32_msb_shift(uint32_t dividend, uint32_t divisor) {
  DivResult out = {0u, 0u};
  if (divisor == 0u)
    return out;
  uint32_t rem = 0u;
  uint32_t quo = dividend;
  for (unsigned i = 0u; i < 32u; ++i) {
    uint32_t carry = quo >> 31u;
    quo <<= 1u;
    rem = (rem << 1u) | carry;
    if (rem >= divisor) {
      rem -= divisor;
      quo |= 1u;
    }
  }
  out.quotient = quo;
  out.remainder = rem;
  return out;
}

DivResult div_restore_u32_skip_leading(uint32_t dividend, uint32_t divisor) {
  DivResult out = {0u, 0u};
  if (divisor == 0u || dividend < divisor) {
    out.remainder = dividend;
    return out;
  }
  unsigned top = 31u;
  while (top > 0u && ((dividend >> top) & 1u) == 0u)
    --top;
  uint32_t rem = 0u;
  uint32_t quo = 0u;
  for (unsigned step = 0u; step <= top; ++step) {
    unsigned bit = top - step;
    rem = (rem << 1u) | ((dividend >> bit) & 1u);
    quo <<= 1u;
    if (rem >= divisor) {
      rem -= divisor;
      quo |= 1u;
    }
  }
  out.quotient = quo;
  out.remainder = rem;
  return out;
}

DivResult div_restore_u32_u64_pair(uint32_t dividend, uint32_t divisor) {
  DivResult out = {0u, 0u};
  if (divisor == 0u)
    return out;
  uint64_t acc = (uint64_t)dividend;
  uint64_t d = (uint64_t)divisor << 32u;
  for (unsigned i = 0u; i < 32u; ++i) {
    acc <<= 1u;
    if (acc >= d) {
      acc -= d;
      acc |= 1u;
    }
  }
  out.quotient = (uint32_t)(acc & 0xffffffffu);
  out.remainder = (uint32_t)(acc >> 32u);
  return out;
}

DivResult div_restore_u32_unroll4(uint32_t dividend, uint32_t divisor) {
  DivResult out = {0u, 0u};
  if (divisor == 0u)
    return out;
  uint64_t acc = (uint64_t)dividend;
  uint64_t d = (uint64_t)divisor << 32u;
  for (unsigned i = 0u; i < 8u; ++i) {
    acc <<= 1u;
    if (acc >= d) {
      acc -= d;
      acc |= 1u;
    }
    acc <<= 1u;
    if (acc >= d) {
      acc -= d;
      acc |= 1u;
    }
    acc <<= 1u;
    if (acc >= d) {
      acc -= d;
      acc |= 1u;
    }
    acc <<= 1u;
    if (acc >= d) {
      acc -= d;
      acc |= 1u;
    }
  }
  out.quotient = (uint32_t)(acc & 0xffffffffu);
  out.remainder = (uint32_t)(acc >> 32u);
  return out;
}

uint32_t div_restore_u16_narrow(uint16_t dividend, uint16_t divisor) {
  if (divisor == 0u)
    return 0u;
  uint32_t rem = 0u;
  uint16_t quo = 0u;
  for (int i = 15; i >= 0; --i) {
    rem = (rem << 1u) | (((uint32_t)dividend >> (unsigned)i) & 1u);
    quo = (uint16_t)(quo << 1u);
    if (rem >= (uint32_t)divisor) {
      rem -= (uint32_t)divisor;
      quo = (uint16_t)(quo | 1u);
    }
  }
  return ((uint32_t)quo << 16u) | (rem & 0xffffu);
}

uint64_t div_restore_u64_wide(uint64_t dividend, uint64_t divisor) {
  if (divisor == 0u)
    return 0u;
  uint64_t rem = 0u;
  uint64_t quo = 0u;
  for (int i = 63; i >= 0; --i) {
    uint64_t hi = rem >> 63u;
    rem = (rem << 1u) | ((dividend >> (unsigned)i) & 1u);
    quo <<= 1u;
    if (hi != 0u || rem >= divisor) {
      rem -= divisor;
      quo |= 1u;
    }
  }
  return quo ^ (rem << 1u);
}

int32_t div_restore_signed_mag(int32_t dividend, int32_t divisor) {
  if (divisor == 0)
    return 0;
  uint32_t ua = dividend < 0 ? 0u - (uint32_t)dividend : (uint32_t)dividend;
  uint32_t ub = divisor < 0 ? 0u - (uint32_t)divisor : (uint32_t)divisor;
  DivResult r = div_restore_u32_branchless(ua, ub);
  uint32_t neg_q = (uint32_t)((dividend < 0) != (divisor < 0));
  uint32_t neg_r = (uint32_t)(dividend < 0);
  uint32_t q_bits = neg_q ? (0u - r.quotient) : r.quotient;
  uint32_t r_bits = neg_r ? (0u - r.remainder) : r.remainder;
  return (int32_t)(q_bits ^ (r_bits * 3u));
}

uint32_t div_restore_batch_array(const uint32_t *nums, const uint32_t *dens,
                                 size_t count) {
  uint32_t acc = 0u;
  for (size_t i = 0u; i < count; ++i) {
    uint32_t d = dens[i] | 1u;
    DivResult r = div_restore_u32_branchless(nums[i], d);
    acc += r.quotient ^ (r.remainder << 1u);
  }
  return acc;
}

int main(int argc, char **argv) {
  uint32_t nums[32];
  uint32_t dens[32];
  uint32_t base = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0u; i < 32u; ++i) {
    nums[i] = (base + (uint32_t)i * 73u) * 2654435761u;
    dens[i] = ((base + (uint32_t)i * 19u) & 0xfffu) + 3u;
  }
  uint32_t a = nums[0];
  uint32_t b = dens[0];
  DivResult r0 = div_restore_u32_branch(a, b);
  DivResult r1 = div_restore_u32_sub_restore(a, b);
  DivResult r2 = div_restore_u32_branchless(a, b);
  DivResult r3 = div_restore_u32_msb_shift(a, b);
  DivResult r4 = div_restore_u32_skip_leading(a, b);
  DivResult r5 = div_restore_u32_u64_pair(a, b);
  DivResult r6 = div_restore_u32_unroll4(a, b);
  uint32_t r7 = div_restore_u16_narrow((uint16_t)a, (uint16_t)(b | 1u));
  uint64_t r8 = div_restore_u64_wide(((uint64_t)a << 17u) | b, (uint64_t)b * 13u + 1u);
  int32_t r9 = div_restore_signed_mag((int32_t)(a | 0x80000000u), (int32_t)b);
  uint32_t r10 = div_restore_batch_array(nums, dens, 32u);
  uint32_t mix = (r0.quotient + r0.remainder) ^ (r1.quotient + r1.remainder) ^
                 (r2.quotient + r2.remainder) ^ (r3.quotient + r3.remainder) ^
                 (r4.quotient + r4.remainder) ^ (r5.quotient + r5.remainder) ^
                 (r6.quotient + r6.remainder) ^ r7 ^ (uint32_t)(r8 ^ (r8 >> 32u)) ^
                 (uint32_t)r9 ^ r10;
  return (int)(mix & 0x7fu) + (argv[0][0] == 0);
}
