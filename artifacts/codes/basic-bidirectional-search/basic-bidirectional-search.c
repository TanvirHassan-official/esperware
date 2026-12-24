#include <stddef.h>
#include <stdint.h>

#define BIDIR_MAX_NODES 64u
#define BIDIR_INF UINT32_MAX

struct bidir_csr {
  const uint32_t *offsets;
  const uint32_t *edges;
  uint32_t count;
};

struct bidir_digraph {
  struct bidir_csr fwd;
  struct bidir_csr rev;
};

/* Contrasts alternating vs smaller-frontier expansion, directed reverse graphs, and meet-in-the-middle checks. */

static uint32_t bidir_matrix_alternating(const uint8_t *adj, uint32_t n, uint32_t src, uint32_t dst) {
  uint32_t df[BIDIR_MAX_NODES];
  uint32_t db[BIDIR_MAX_NODES];
  uint32_t qf[BIDIR_MAX_NODES];
  uint32_t qb[BIDIR_MAX_NODES];
  if (src == dst) {
    return 0u;
  }
  for (uint32_t i = 0u; i < n; ++i) {
    df[i] = BIDIR_INF;
    db[i] = BIDIR_INF;
  }
  uint32_t fh = 0u, ft = 0u, bh = 0u, bt = 0u;
  df[src] = 0u;
  db[dst] = 0u;
  qf[ft++] = src;
  qb[bt++] = dst;
  uint32_t turn = 0u;
  while (fh < ft && bh < bt) {
    uint32_t *q = (turn == 0u) ? qf : qb;
    uint32_t *h = (turn == 0u) ? &fh : &bh;
    uint32_t *t = (turn == 0u) ? &ft : &bt;
    uint32_t *ds = (turn == 0u) ? df : db;
    uint32_t *do_ = (turn == 0u) ? db : df;
    uint32_t u = q[(*h)++];
    size_t row = (size_t)u * (size_t)n;
    for (uint32_t v = 0u; v < n; ++v) {
      if (adj[row + (size_t)v] != 0u && ds[v] == BIDIR_INF) {
        ds[v] = ds[u] + 1u;
        if (do_[v] != BIDIR_INF) {
          return ds[v] + do_[v];
        }
        q[(*t)++] = v;
      }
    }
    turn ^= 1u;
  }
  return BIDIR_INF;
}

static uint32_t bidir_matrix_smaller_frontier(const uint8_t *adj, uint32_t n, uint32_t src, uint32_t dst) {
  uint32_t df[BIDIR_MAX_NODES];
  uint32_t db[BIDIR_MAX_NODES];
  uint32_t qf[BIDIR_MAX_NODES];
  uint32_t qb[BIDIR_MAX_NODES];
  if (src == dst) {
    return 0u;
  }
  for (uint32_t i = 0u; i < n; ++i) {
    df[i] = BIDIR_INF;
    db[i] = BIDIR_INF;
  }
  uint32_t fh = 0u, ft = 0u, bh = 0u, bt = 0u;
  df[src] = 0u;
  db[dst] = 0u;
  qf[ft++] = src;
  qb[bt++] = dst;
  while (fh < ft && bh < bt) {
    uint32_t side = ((ft - fh) <= (bt - bh)) ? 0u : 1u;
    uint32_t *q = (side == 0u) ? qf : qb;
    uint32_t *h = (side == 0u) ? &fh : &bh;
    uint32_t *t = (side == 0u) ? &ft : &bt;
    uint32_t *ds = (side == 0u) ? df : db;
    uint32_t *do_ = (side == 0u) ? db : df;
    uint32_t u = q[(*h)++];
    size_t row = (size_t)u * (size_t)n;
    for (uint32_t v = 0u; v < n; ++v) {
      if (adj[row + (size_t)v] != 0u && ds[v] == BIDIR_INF) {
        ds[v] = ds[u] + 1u;
        if (do_[v] != BIDIR_INF) {
          return ds[v] + do_[v];
        }
        q[(*t)++] = v;
      }
    }
  }
  return BIDIR_INF;
}

static uint32_t bidir_csr_step(const struct bidir_csr *g, uint32_t *q, uint32_t *qh, uint32_t *qt, uint32_t *ds, const uint32_t *do_, uint32_t *meet) {
  uint32_t u = q[(*qh)++];
  for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
    uint32_t v = g->edges[e];
    if (ds[v] == BIDIR_INF) {
      ds[v] = ds[u] + 1u;
      if (do_[v] != BIDIR_INF) {
        *meet = v;
        return ds[v] + do_[v];
      }
      q[(*qt)++] = v;
    }
  }
  return BIDIR_INF;
}

static uint32_t bidir_csr_alternating(const struct bidir_csr *g, uint32_t src, uint32_t dst) {
  uint32_t df[BIDIR_MAX_NODES], db[BIDIR_MAX_NODES];
  uint32_t qf[BIDIR_MAX_NODES], qb[BIDIR_MAX_NODES];
  if (src == dst) {
    return 0u;
  }
  for (uint32_t i = 0u; i < g->count; ++i) {
    df[i] = BIDIR_INF;
    db[i] = BIDIR_INF;
  }
  uint32_t fh = 0u, ft = 0u, bh = 0u, bt = 0u, meet = 0u, turn = 0u;
  df[src] = 0u;
  db[dst] = 0u;
  qf[ft++] = src;
  qb[bt++] = dst;
  while (fh < ft && bh < bt) {
    uint32_t d = (turn == 0u) ? bidir_csr_step(g, qf, &fh, &ft, df, db, &meet) : bidir_csr_step(g, qb, &bh, &bt, db, df, &meet);
    if (d != BIDIR_INF) {
      return d;
    }
    turn ^= 1u;
  }
  return BIDIR_INF;
}

static uint32_t bidir_csr_smaller_frontier(const struct bidir_csr *g, uint32_t src, uint32_t dst) {
  uint32_t df[BIDIR_MAX_NODES], db[BIDIR_MAX_NODES];
  uint32_t qf[BIDIR_MAX_NODES], qb[BIDIR_MAX_NODES];
  if (src == dst) {
    return 0u;
  }
  for (uint32_t i = 0u; i < g->count; ++i) {
    df[i] = BIDIR_INF;
    db[i] = BIDIR_INF;
  }
  uint32_t fh = 0u, ft = 0u, bh = 0u, bt = 0u, meet = 0u;
  df[src] = 0u;
  db[dst] = 0u;
  qf[ft++] = src;
  qb[bt++] = dst;
  while (fh < ft && bh < bt) {
    uint32_t d = ((ft - fh) <= (bt - bh)) ? bidir_csr_step(g, qf, &fh, &ft, df, db, &meet) : bidir_csr_step(g, qb, &bh, &bt, db, df, &meet);
    if (d != BIDIR_INF) {
      return d;
    }
  }
  return BIDIR_INF;
}

static uint32_t bidir_digraph_alternating(const struct bidir_digraph *g, uint32_t src, uint32_t dst) {
  uint32_t df[BIDIR_MAX_NODES], db[BIDIR_MAX_NODES];
  uint32_t qf[BIDIR_MAX_NODES], qb[BIDIR_MAX_NODES];
  if (src == dst) {
    return 0u;
  }
  for (uint32_t i = 0u; i < g->fwd.count; ++i) {
    df[i] = BIDIR_INF;
    db[i] = BIDIR_INF;
  }
  uint32_t fh = 0u, ft = 0u, bh = 0u, bt = 0u, meet = 0u, turn = 0u;
  df[src] = 0u;
  db[dst] = 0u;
  qf[ft++] = src;
  qb[bt++] = dst;
  while (fh < ft && bh < bt) {
    uint32_t d = (turn == 0u) ? bidir_csr_step(&g->fwd, qf, &fh, &ft, df, db, &meet) : bidir_csr_step(&g->rev, qb, &bh, &bt, db, df, &meet);
    if (d != BIDIR_INF) {
      return d;
    }
    turn ^= 1u;
  }
  return BIDIR_INF;
}

static uint32_t bidir_digraph_smaller(const struct bidir_digraph *g, uint32_t src, uint32_t dst) {
  uint32_t df[BIDIR_MAX_NODES], db[BIDIR_MAX_NODES];
  uint32_t qf[BIDIR_MAX_NODES], qb[BIDIR_MAX_NODES];
  if (src == dst) {
    return 0u;
  }
  for (uint32_t i = 0u; i < g->fwd.count; ++i) {
    df[i] = BIDIR_INF;
    db[i] = BIDIR_INF;
  }
  uint32_t fh = 0u, ft = 0u, bh = 0u, bt = 0u, meet = 0u;
  df[src] = 0u;
  db[dst] = 0u;
  qf[ft++] = src;
  qb[bt++] = dst;
  while (fh < ft && bh < bt) {
    uint32_t d = ((ft - fh) <= (bt - bh)) ? bidir_csr_step(&g->fwd, qf, &fh, &ft, df, db, &meet) : bidir_csr_step(&g->rev, qb, &bh, &bt, db, df, &meet);
    if (d != BIDIR_INF) {
      return d;
    }
  }
  return BIDIR_INF;
}

static uint32_t bidir_csr_bitset_meet(const struct bidir_csr *g, uint32_t src, uint32_t dst) {
  uint64_t fvis = 1ull << src;
  uint64_t bvis = 1ull << dst;
  uint32_t qf[BIDIR_MAX_NODES], qb[BIDIR_MAX_NODES];
  uint32_t fh = 0u, ft = 0u, bh = 0u, bt = 0u, steps = 0u;
  qf[ft++] = src;
  qb[bt++] = dst;
  while (fh < ft && bh < bt) {
    if ((fvis & bvis) != 0ull) {
      return steps;
    }
    uint32_t side = (steps & 1u);
    uint32_t u = (side == 0u) ? qf[fh++] : qb[bh++];
    uint64_t *mine = (side == 0u) ? &fvis : &bvis;
    uint32_t *q = (side == 0u) ? qf : qb;
    uint32_t *qt = (side == 0u) ? &ft : &bt;
    for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
      uint32_t v = g->edges[e];
      if ((*mine & (1ull << v)) == 0ull) {
        *mine |= (1ull << v);
        q[(*qt)++] = v;
      }
    }
    ++steps;
  }
  return 0u;
}

static uint32_t bidir_csr_meeting_node(const struct bidir_csr *g, uint32_t src, uint32_t dst) {
  uint32_t df[BIDIR_MAX_NODES], db[BIDIR_MAX_NODES];
  uint32_t qf[BIDIR_MAX_NODES], qb[BIDIR_MAX_NODES];
  if (src == dst) {
    return src;
  }
  for (uint32_t i = 0u; i < g->count; ++i) {
    df[i] = BIDIR_INF;
    db[i] = BIDIR_INF;
  }
  uint32_t fh = 0u, ft = 0u, bh = 0u, bt = 0u, meet = BIDIR_INF, turn = 0u;
  df[src] = 0u;
  db[dst] = 0u;
  qf[ft++] = src;
  qb[bt++] = dst;
  while (fh < ft && bh < bt) {
    uint32_t d = (turn == 0u) ? bidir_csr_step(g, qf, &fh, &ft, df, db, &meet) : bidir_csr_step(g, qb, &bh, &bt, db, df, &meet);
    if (d != BIDIR_INF) {
      return meet;
    }
    turn ^= 1u;
  }
  return BIDIR_INF;
}

static uint32_t bidir_csr_early_touch(const struct bidir_csr *g, uint32_t src, uint32_t dst) {
  uint32_t df[BIDIR_MAX_NODES], db[BIDIR_MAX_NODES];
  uint32_t qf[BIDIR_MAX_NODES], qb[BIDIR_MAX_NODES];
  if (src == dst) {
    return 0u;
  }
  for (uint32_t i = 0u; i < g->count; ++i) {
    df[i] = BIDIR_INF;
    db[i] = BIDIR_INF;
  }
  uint32_t fh = 0u, ft = 0u, bh = 0u, bt = 0u;
  df[src] = 0u;
  db[dst] = 0u;
  qf[ft++] = src;
  qb[bt++] = dst;
  while (fh < ft && bh < bt) {
    uint32_t u = qf[fh++];
    for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
      uint32_t v = g->edges[e];
      if (db[v] != BIDIR_INF) {
        return df[u] + 1u + db[v];
      }
      if (df[v] == BIDIR_INF) {
        df[v] = df[u] + 1u;
        qf[ft++] = v;
      }
    }
    uint32_t w = qb[bh++];
    for (uint32_t e = g->offsets[w]; e < g->offsets[w + 1u]; ++e) {
      uint32_t v = g->edges[e];
      if (df[v] != BIDIR_INF) {
        return db[w] + 1u + df[v];
      }
      if (db[v] == BIDIR_INF) {
        db[v] = db[w] + 1u;
        qb[bt++] = v;
      }
    }
  }
  return BIDIR_INF;
}

static uint32_t bidir_csr_path_checksum(const struct bidir_csr *g, uint32_t src, uint32_t dst) {
  uint32_t pf[BIDIR_MAX_NODES], pb[BIDIR_MAX_NODES];
  uint32_t qf[BIDIR_MAX_NODES], qb[BIDIR_MAX_NODES];
  if (src == dst) {
    return src + 1u;
  }
  for (uint32_t i = 0u; i < g->count; ++i) {
    pf[i] = BIDIR_INF;
    pb[i] = BIDIR_INF;
  }
  uint32_t fh = 0u, ft = 0u, bh = 0u, bt = 0u, meet = BIDIR_INF, turn = 0u;
  pf[src] = src;
  pb[dst] = dst;
  qf[ft++] = src;
  qb[bt++] = dst;
  while (fh < ft && bh < bt && meet == BIDIR_INF) {
    uint32_t *q = (turn == 0u) ? qf : qb;
    uint32_t *h = (turn == 0u) ? &fh : &bh;
    uint32_t *t = (turn == 0u) ? &ft : &bt;
    uint32_t *ps = (turn == 0u) ? pf : pb;
    uint32_t *po = (turn == 0u) ? pb : pf;
    uint32_t u = q[(*h)++];
    for (uint32_t e = g->offsets[u]; e < g->offsets[u + 1u]; ++e) {
      uint32_t v = g->edges[e];
      if (ps[v] == BIDIR_INF) {
        ps[v] = u;
        if (po[v] != BIDIR_INF) {
          meet = v;
          break;
        }
        q[(*t)++] = v;
      }
    }
    turn ^= 1u;
  }
  if (meet == BIDIR_INF) {
    return 0u;
  }
  uint32_t sum = meet + 1u;
  for (uint32_t cur = meet; cur != src; cur = pf[cur]) {
    sum += pf[cur] + 1u;
  }
  for (uint32_t cur = meet; cur != dst; cur = pb[cur]) {
    sum += pb[cur] + 1u;
  }
  return sum;
}

static uint32_t bidir_csr_expanded_count(const struct bidir_csr *g, uint32_t src, uint32_t dst) {
  uint32_t df[BIDIR_MAX_NODES], db[BIDIR_MAX_NODES];
  uint32_t qf[BIDIR_MAX_NODES], qb[BIDIR_MAX_NODES];
  if (src == dst) {
    return 1u;
  }
  for (uint32_t i = 0u; i < g->count; ++i) {
    df[i] = BIDIR_INF;
    db[i] = BIDIR_INF;
  }
  uint32_t fh = 0u, ft = 0u, bh = 0u, bt = 0u, meet = 0u, exp = 0u;
  df[src] = 0u;
  db[dst] = 0u;
  qf[ft++] = src;
  qb[bt++] = dst;
  while (fh < ft && bh < bt) {
    ++exp;
    uint32_t d = ((ft - fh) <= (bt - bh)) ? bidir_csr_step(g, qf, &fh, &ft, df, db, &meet) : bidir_csr_step(g, qb, &bh, &bt, db, df, &meet);
    if (d != BIDIR_INF) {
      return exp;
    }
  }
  return exp;
}

static uint32_t bidir_csr_ptr_walk(const struct bidir_csr *g, uint32_t src, uint32_t dst) {
  uint32_t df[BIDIR_MAX_NODES], db[BIDIR_MAX_NODES];
  uint32_t qf[BIDIR_MAX_NODES], qb[BIDIR_MAX_NODES];
  uint32_t *fh = qf, *ft = qf, *bh = qb, *bt = qb;
  if (src == dst) {
    return 0u;
  }
  for (uint32_t i = 0u; i < g->count; ++i) {
    df[i] = BIDIR_INF;
    db[i] = BIDIR_INF;
  }
  df[src] = 0u;
  db[dst] = 0u;
  *ft++ = src;
  *bt++ = dst;
  uint32_t turn = 0u;
  while (fh < ft && bh < bt) {
    uint32_t u = (turn == 0u) ? *fh++ : *bh++;
    uint32_t *ds = (turn == 0u) ? df : db;
    uint32_t *do_ = (turn == 0u) ? db : df;
    uint32_t **t = (turn == 0u) ? &ft : &bt;
    const uint32_t *p = g->edges + g->offsets[u];
    const uint32_t *end = g->edges + g->offsets[u + 1u];
    while (p < end) {
      uint32_t v = *p++;
      if (ds[v] == BIDIR_INF) {
        ds[v] = ds[u] + 1u;
        if (do_[v] != BIDIR_INF) {
          return ds[v] + do_[v];
        }
        *(*t)++ = v;
      }
    }
    turn ^= 1u;
  }
  return BIDIR_INF;
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc ^ ((argc > 0 && argv != NULL && argv[0] != NULL) ? (uint32_t)(unsigned char)argv[0][0] : 0u);
  const uint32_t n = 16u;
  uint8_t adj[16u * 16u];
  uint32_t fwd_off[17u], rev_off[17u];
  uint32_t fwd_edg[96u], rev_edg[96u];
  uint32_t fcnt = 0u, rcnt = 0u;

  for (uint32_t i = 0u; i < n * n; ++i) {
    adj[i] = 0u;
  }
  for (uint32_t u = 0u; u < n; ++u) {
    uint32_t v1 = (u + 1u) % n;
    uint32_t v2 = (u + 4u + (seed & 1u)) % n;
    adj[(size_t)u * n + v1] = 1u;
    adj[(size_t)v1 * n + u] = 1u;
    adj[(size_t)u * n + v2] = 1u;
    adj[(size_t)v2 * n + u] = 1u;
  }
  for (uint32_t u = 0u; u < n; ++u) {
    fwd_off[u] = fcnt;
    rev_off[u] = rcnt;
    for (uint32_t v = 0u; v < n; ++v) {
      if (adj[(size_t)u * n + v] != 0u) {
        fwd_edg[fcnt++] = v;
      }
      if (adj[(size_t)v * n + u] != 0u) {
        rev_edg[rcnt++] = v;
      }
    }
  }
  fwd_off[n] = fcnt;
  rev_off[n] = rcnt;

  struct bidir_csr g_csr = {fwd_off, fwd_edg, n};
  struct bidir_digraph g_di = {{fwd_off, fwd_edg, n}, {rev_off, rev_edg, n}};
  uint32_t src = seed & 3u;
  uint32_t dst = 8u | (seed & 3u);

  uint32_t acc = 0u;
  acc ^= bidir_matrix_alternating(adj, n, src, dst);
  acc ^= bidir_matrix_smaller_frontier(adj, n, src, dst) << 1u;
  acc ^= bidir_csr_alternating(&g_csr, src, dst);
  acc ^= bidir_csr_smaller_frontier(&g_csr, src, dst) << 2u;
  acc ^= bidir_digraph_alternating(&g_di, src, dst);
  acc ^= bidir_digraph_smaller(&g_di, src, dst) << 1u;
  acc ^= bidir_csr_bitset_meet(&g_csr, src, dst);
  acc ^= bidir_csr_meeting_node(&g_csr, src, dst);
  acc ^= bidir_csr_early_touch(&g_csr, src, dst);
  acc ^= bidir_csr_path_checksum(&g_csr, src, dst);
  acc ^= bidir_csr_expanded_count(&g_csr, src, dst);
  acc ^= bidir_csr_ptr_walk(&g_csr, src, dst);
  acc ^= (argc > 0 && argv != NULL && argv[0] != NULL && argv[0][0] == 0) ? 1u : 0u;
  return (int)(acc & 0x7fu);
}
