#include <stddef.h>
#include <stdint.h>

#define DCEL_MAX_VERTS 16u
#define DCEL_MAX_HALFS 32u
#define DCEL_MAX_FACES 16u
#define DCEL_NIL UINT32_MAX

struct dcel_mesh {
  uint32_t origin[DCEL_MAX_HALFS];
  uint32_t twin[DCEL_MAX_HALFS];
  uint32_t next[DCEL_MAX_HALFS];
  uint32_t prev[DCEL_MAX_HALFS];
  uint32_t face[DCEL_MAX_HALFS];
  uint32_t vertex_edge[DCEL_MAX_VERTS];
  uint32_t face_edge[DCEL_MAX_FACES];
  int32_t vx[DCEL_MAX_VERTS];
  int32_t vy[DCEL_MAX_VERTS];
  uint32_t num_verts;
  uint32_t num_halfs;
  uint32_t num_faces;
};

/* Contrasts half-edge navigation, face/vertex cycles, topology checks, and face splitting. */

static uint32_t dcel_add_edge_pair(struct dcel_mesh *m, uint32_t u, uint32_t v, uint32_t f_left,
                                   uint32_t f_right) {
  if (m->num_halfs + 2u > DCEL_MAX_HALFS) {
    return DCEL_NIL;
  }
  uint32_t h0 = m->num_halfs++;
  uint32_t h1 = m->num_halfs++;
  m->origin[h0] = u;
  m->origin[h1] = v;
  m->twin[h0] = h1;
  m->twin[h1] = h0;
  m->face[h0] = f_left;
  m->face[h1] = f_right;
  m->next[h0] = DCEL_NIL;
  m->prev[h0] = DCEL_NIL;
  m->next[h1] = DCEL_NIL;
  m->prev[h1] = DCEL_NIL;
  if (m->vertex_edge[u] == DCEL_NIL) {
    m->vertex_edge[u] = h0;
  }
  if (m->vertex_edge[v] == DCEL_NIL) {
    m->vertex_edge[v] = h1;
  }
  return h0;
}

static uint32_t dcel_link_cycle(struct dcel_mesh *m, const uint32_t *halfs, uint32_t k) {
  for (uint32_t i = 0u; i < k; ++i) {
    uint32_t cur = halfs[i];
    uint32_t nxt = halfs[(i + 1u) % k];
    m->next[cur] = nxt;
    m->prev[nxt] = cur;
  }
  if (k > 0u && m->face[halfs[0]] < DCEL_MAX_FACES) {
    m->face_edge[m->face[halfs[0]]] = halfs[0];
  }
  return k;
}

static uint32_t dcel_face_edge_count(const struct dcel_mesh *m, uint32_t f) {
  uint32_t start = m->face_edge[f];
  if (start == DCEL_NIL) {
    return 0u;
  }
  uint32_t cur = start;
  uint32_t count = 0u;
  do {
    cur = m->next[cur];
    ++count;
  } while (cur != start && count <= m->num_halfs);
  return count;
}

static uint32_t dcel_face_reverse_count(const struct dcel_mesh *m, uint32_t f) {
  uint32_t start = m->face_edge[f];
  if (start == DCEL_NIL) {
    return 0u;
  }
  uint32_t cur = start;
  uint32_t count = 0u;
  do {
    cur = m->prev[cur];
    ++count;
  } while (cur != start && count <= m->num_halfs);
  return count;
}

static uint32_t dcel_vertex_degree(const struct dcel_mesh *m, uint32_t v) {
  uint32_t start = m->vertex_edge[v];
  if (start == DCEL_NIL) {
    return 0u;
  }
  uint32_t cur = start;
  uint32_t deg = 0u;
  do {
    cur = m->next[m->twin[cur]];
    ++deg;
  } while (cur != start && deg <= m->num_halfs);
  return deg;
}

static uint32_t dcel_dest_vertex(const struct dcel_mesh *m, uint32_t h) {
  return m->origin[m->twin[h]];
}

static uint64_t dcel_face_signed_area2(const struct dcel_mesh *m, uint32_t f) {
  uint32_t start = m->face_edge[f];
  if (start == DCEL_NIL) {
    return 0u;
  }
  int64_t sum = 0;
  uint32_t cur = start;
  uint32_t steps = 0u;
  do {
    uint32_t u = m->origin[cur];
    uint32_t v = m->origin[m->twin[cur]];
    sum += (int64_t)m->vx[u] * (int64_t)m->vy[v] - (int64_t)m->vx[v] * (int64_t)m->vy[u];
    cur = m->next[cur];
    ++steps;
  } while (cur != start && steps <= m->num_halfs);
  return sum < 0 ? (uint64_t)(-sum) : (uint64_t)sum;
}

static uint32_t dcel_find_edge_between(const struct dcel_mesh *m, uint32_t u, uint32_t v) {
  uint32_t start = m->vertex_edge[u];
  if (start == DCEL_NIL) {
    return DCEL_NIL;
  }
  uint32_t cur = start;
  uint32_t steps = 0u;
  do {
    if (m->origin[m->twin[cur]] == v) {
      return cur;
    }
    cur = m->next[m->twin[cur]];
    ++steps;
  } while (cur != start && steps <= m->num_halfs);
  return DCEL_NIL;
}

static uint32_t dcel_is_valid_twins(const struct dcel_mesh *m) {
  for (uint32_t h = 0u; h < m->num_halfs; ++h) {
    uint32_t t = m->twin[h];
    if (t >= m->num_halfs || m->twin[t] != h) {
      return 0u;
    }
    uint32_t nxt = m->next[h];
    if (nxt >= m->num_halfs || m->prev[nxt] != h) {
      return 0u;
    }
  }
  return 1u;
}

static uint32_t dcel_shared_face_count(const struct dcel_mesh *m, uint32_t f1, uint32_t f2) {
  uint32_t start = m->face_edge[f1];
  if (start == DCEL_NIL) {
    return 0u;
  }
  uint32_t cur = start;
  uint32_t shared = 0u;
  uint32_t steps = 0u;
  do {
    if (m->face[m->twin[cur]] == f2) {
      ++shared;
    }
    cur = m->next[cur];
    ++steps;
  } while (cur != start && steps <= m->num_halfs);
  return shared;
}

static uint32_t dcel_euler_characteristic(const struct dcel_mesh *m) {
  uint32_t e = m->num_halfs / 2u;
  int32_t chi = (int32_t)m->num_verts - (int32_t)e + (int32_t)m->num_faces;
  return (uint32_t)(chi < 0 ? -chi : chi);
}

static uint32_t dcel_split_face_triangle(struct dcel_mesh *m, uint32_t h_a, uint32_t h_b) {
  if (m->num_faces >= DCEL_MAX_FACES || m->num_halfs + 2u > DCEL_MAX_HALFS) {
    return DCEL_NIL;
  }
  uint32_t f_old = m->face[h_a];
  uint32_t f_new = m->num_faces++;
  uint32_t prev_a = m->prev[h_a];
  uint32_t prev_b = m->prev[h_b];
  uint32_t d0 = dcel_add_edge_pair(m, m->origin[h_a], m->origin[h_b], f_old, f_new);
  uint32_t d1 = d0 + 1u;

  m->next[prev_a] = d0;
  m->prev[d0] = prev_a;
  m->next[d0] = h_b;
  m->prev[h_b] = d0;

  m->next[prev_b] = d1;
  m->prev[d1] = prev_b;
  m->next[d1] = h_a;
  m->prev[h_a] = d1;

  for (uint32_t cur = h_a; cur != d1; cur = m->next[cur]) {
    m->face[cur] = f_new;
  }
  m->face[d1] = f_new;
  m->face_edge[f_old] = d0;
  m->face_edge[f_new] = d1;
  return f_new;
}

int main(int argc, char **argv) {
  int32_t scale = (int32_t)((unsigned)(argc + (unsigned char)argv[0][0]) & 7u) + 1;
  struct dcel_mesh m;
  m.num_verts = 4u;
  m.num_halfs = 0u;
  m.num_faces = 2u;
  for (uint32_t i = 0u; i < DCEL_MAX_VERTS; ++i) {
    m.vertex_edge[i] = DCEL_NIL;
    m.vx[i] = 0;
    m.vy[i] = 0;
  }
  for (uint32_t i = 0u; i < DCEL_MAX_FACES; ++i) {
    m.face_edge[i] = DCEL_NIL;
  }

  m.vx[0] = 0;
  m.vy[0] = 0;
  m.vx[1] = 2 * scale;
  m.vy[1] = 0;
  m.vx[2] = 3 * scale;
  m.vy[2] = 2 * scale;
  m.vx[3] = 0;
  m.vy[3] = 2 * scale;

  /* Inner quad face 0 (CCW), outer face 1 (CW). */
  uint32_t e01 = dcel_add_edge_pair(&m, 0u, 1u, 0u, 1u);
  uint32_t e12 = dcel_add_edge_pair(&m, 1u, 2u, 0u, 1u);
  uint32_t e23 = dcel_add_edge_pair(&m, 2u, 3u, 0u, 1u);
  uint32_t e30 = dcel_add_edge_pair(&m, 3u, 0u, 0u, 1u);

  uint32_t inner[4] = {e01, e12, e23, e30};
  uint32_t outer[4] = {e30 + 1u, e23 + 1u, e12 + 1u, e01 + 1u};
  uint64_t acc = 0u;

  acc += dcel_link_cycle(&m, inner, 4u);
  acc += dcel_link_cycle(&m, outer, 4u);
  acc += dcel_is_valid_twins(&m);
  acc += dcel_face_edge_count(&m, 0u);
  acc += dcel_face_reverse_count(&m, 1u);
  acc += dcel_vertex_degree(&m, 0u);
  acc += dcel_dest_vertex(&m, e01);
  acc += dcel_face_signed_area2(&m, 0u);
  acc += dcel_find_edge_between(&m, 1u, 2u);
  acc += dcel_shared_face_count(&m, 0u, 1u);
  acc += dcel_euler_characteristic(&m);

  uint32_t f_new = dcel_split_face_triangle(&m, e01, e23);
  acc += f_new;
  acc += dcel_is_valid_twins(&m);
  acc += dcel_face_edge_count(&m, f_new);
  acc += dcel_shared_face_count(&m, 0u, f_new);
  acc += dcel_euler_characteristic(&m);

  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
