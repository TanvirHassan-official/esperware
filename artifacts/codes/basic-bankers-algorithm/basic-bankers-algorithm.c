#include <stddef.h>
#include <stdint.h>

// Contrast: flat row-major vs pointer walk, early-exit vs branchless vs fixed4 checks, byte array vs bitset safety, copy vs rollback grant.
void compute_need_row_major(const int32_t *alloc, const int32_t *max_need,
                            int32_t *need, size_t n_proc, size_t n_res) {
  for (size_t p = 0; p < n_proc; ++p) {
    size_t row = p * n_res;
    for (size_t r = 0; r < n_res; ++r)
      need[row + r] = max_need[row + r] - alloc[row + r];
  }
}

void compute_need_pointer(const int32_t *alloc, const int32_t *max_need,
                          int32_t *need, size_t n_proc, size_t n_res) {
  size_t total = n_proc * n_res;
  const int32_t *pa = alloc;
  const int32_t *pm = max_need;
  int32_t *pn = need;
  const int32_t *end = need + total;
  while (pn != end)
    *pn++ = *pm++ - *pa++;
}

int proc_fits_branch(const int32_t *need_row, const int32_t *work,
                     size_t n_res) {
  for (size_t r = 0; r < n_res; ++r) {
    if (need_row[r] > work[r])
      return 0;
  }
  return 1;
}

int proc_fits_branchless(const int32_t *need_row, const int32_t *work,
                         size_t n_res) {
  uint32_t ok = 1u;
  for (size_t r = 0; r < n_res; ++r)
    ok &= (uint32_t)(need_row[r] <= work[r]);
  return (int)ok;
}

int proc_fits_fixed4(const int32_t *need_row, const int32_t *work) {
  uint32_t ok = (uint32_t)(need_row[0] <= work[0]);
  ok &= (uint32_t)(need_row[1] <= work[1]);
  ok &= (uint32_t)(need_row[2] <= work[2]);
  ok &= (uint32_t)(need_row[3] <= work[3]);
  return (int)ok;
}

size_t find_runnable_linear(const int32_t *need, const int32_t *work,
                            const uint8_t *finish, size_t n_proc,
                            size_t n_res) {
  for (size_t p = 0; p < n_proc; ++p) {
    if (finish[p] != 0u)
      continue;
    if (proc_fits_branch(need + p * n_res, work, n_res))
      return p;
  }
  return n_proc;
}

size_t find_runnable_bitset(const int32_t *need, const int32_t *work,
                            uint64_t pending_mask, size_t n_proc,
                            size_t n_res) {
  while (pending_mask != 0u) {
    size_t p = 0;
    uint64_t lsb = pending_mask & (0u - pending_mask);
    uint64_t t = lsb;
    while (t > 1u) {
      t >>= 1u;
      ++p;
    }
    if (p < n_proc && proc_fits_branchless(need + p * n_res, work, n_res))
      return p;
    pending_mask &= ~lsb;
  }
  return n_proc;
}

int safety_check_basic(const int32_t *alloc, const int32_t *need,
                       const int32_t *avail, size_t n_proc, size_t n_res) {
  int32_t work[8];
  uint8_t finish[16];
  for (size_t r = 0; r < n_res; ++r)
    work[r] = avail[r];
  for (size_t p = 0; p < n_proc; ++p)
    finish[p] = 0;

  for (size_t done = 0; done < n_proc; ++done) {
    size_t p = find_runnable_linear(need, work, finish, n_proc, n_res);
    if (p == n_proc)
      return 0;
    const int32_t *row = alloc + p * n_res;
    for (size_t r = 0; r < n_res; ++r)
      work[r] += row[r];
    finish[p] = 1;
  }
  return 1;
}

size_t safety_check_sequence(const int32_t *alloc, const int32_t *need,
                             const int32_t *avail, size_t n_proc, size_t n_res,
                             uint8_t *seq) {
  int32_t work[8];
  uint8_t finish[16];
  for (size_t r = 0; r < n_res; ++r)
    work[r] = avail[r];
  for (size_t p = 0; p < n_proc; ++p)
    finish[p] = 0;

  size_t done = 0;
  while (done < n_proc) {
    size_t p = find_runnable_linear(need, work, finish, n_proc, n_res);
    if (p == n_proc)
      break;
    const int32_t *row = alloc + p * n_res;
    for (size_t r = 0; r < n_res; ++r)
      work[r] += row[r];
    finish[p] = 1;
    seq[done++] = (uint8_t)p;
  }
  return done;
}

int safety_check_bitset(const int32_t *alloc, const int32_t *need,
                        const int32_t *avail, size_t n_proc, size_t n_res) {
  int32_t work[8];
  for (size_t r = 0; r < n_res; ++r)
    work[r] = avail[r];
  uint64_t pending = (UINT64_C(1) << n_proc) - 1u;

  while (pending != 0u) {
    size_t p = find_runnable_bitset(need, work, pending, n_proc, n_res);
    if (p == n_proc)
      return 0;
    const int32_t *row = alloc + p * n_res;
    for (size_t r = 0; r < n_res; ++r)
      work[r] += row[r];
    pending &= ~(UINT64_C(1) << p);
  }
  return 1;
}

int request_try_copy(const int32_t *alloc, const int32_t *need,
                     const int32_t *avail, size_t n_proc, size_t n_res,
                     size_t pid, const int32_t *req) {
  size_t row = pid * n_res;
  if (!proc_fits_branch(req, need + row, n_res) ||
      !proc_fits_branch(req, avail, n_res))
    return 0;

  int32_t alloc_c[64];
  int32_t need_c[64];
  int32_t avail_c[8];
  size_t total = n_proc * n_res;
  for (size_t i = 0; i < total; ++i) {
    alloc_c[i] = alloc[i];
    need_c[i] = need[i];
  }
  for (size_t r = 0; r < n_res; ++r) {
    avail_c[r] = avail[r] - req[r];
    alloc_c[row + r] += req[r];
    need_c[row + r] -= req[r];
  }
  return safety_check_basic(alloc_c, need_c, avail_c, n_proc, n_res);
}

int request_try_rollback(int32_t *alloc, int32_t *need, int32_t *avail,
                         size_t n_proc, size_t n_res, size_t pid,
                         const int32_t *req) {
  size_t row = pid * n_res;
  if (!proc_fits_branchless(req, need + row, n_res) ||
      !proc_fits_branchless(req, avail, n_res))
    return 0;

  for (size_t r = 0; r < n_res; ++r) {
    avail[r] -= req[r];
    alloc[row + r] += req[r];
    need[row + r] -= req[r];
  }
  int safe = safety_check_bitset(alloc, need, avail, n_proc, n_res);
  if (!safe) {
    for (size_t r = 0; r < n_res; ++r) {
      avail[r] += req[r];
      alloc[row + r] -= req[r];
      need[row + r] += req[r];
    }
  }
  return safe;
}

int main(int argc, char **argv) {
  const size_t n_proc = 8u;
  const size_t n_res = 4u;
  int32_t alloc[32];
  int32_t max_need[32];
  int32_t need_a[32];
  int32_t need_b[32];
  int32_t avail[4];
  int32_t req[4];
  uint8_t seq[8];
  int32_t base = (int32_t)((unsigned)argc & 3u);

  for (size_t p = 0; p < n_proc; ++p) {
    for (size_t r = 0; r < n_res; ++r) {
      size_t idx = p * n_res + r;
      int32_t a = (int32_t)((p + r + (size_t)base) % 3u);
      alloc[idx] = a;
      max_need[idx] = a + 1 + (int32_t)((p * 2u + r) % 4u);
    }
  }
  for (size_t r = 0; r < n_res; ++r) {
    avail[r] = 4 + base + (int32_t)(r & 1u);
    req[r] = (int32_t)((r + (size_t)base) & 1u);
  }

  compute_need_row_major(alloc, max_need, need_a, n_proc, n_res);
  compute_need_pointer(alloc, max_need, need_b, n_proc, n_res);
  int f4 = proc_fits_fixed4(need_a, avail);
  int s1 = safety_check_basic(alloc, need_a, avail, n_proc, n_res);
  int s2 = safety_check_bitset(alloc, need_b, avail, n_proc, n_res);
  size_t done = safety_check_sequence(alloc, need_a, avail, n_proc, n_res, seq);
  int g1 = request_try_copy(alloc, need_a, avail, n_proc, n_res, 1u, req);
  int g2 = request_try_rollback(alloc, need_b, avail, n_proc, n_res, 2u, req);

  uint32_t acc = (uint32_t)f4 + (uint32_t)s1 * 2u + (uint32_t)s2 * 4u +
                 (uint32_t)done * 3u + (uint32_t)g1 * 5u + (uint32_t)g2 * 7u;
  for (size_t i = 0; i < done; ++i)
    acc += (uint32_t)seq[i] * (uint32_t)(i + 1u);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
