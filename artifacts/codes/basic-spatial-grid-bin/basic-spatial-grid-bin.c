#include <stddef.h>
#include <stdint.h>

typedef struct {
  int32_t x;
  int32_t y;
} Point2i;

typedef struct {
  const int32_t *x;
  const int32_t *y;
  size_t count;
} PointsSoA;

typedef struct {
  int32_t cell_size;
  int32_t cols;
  int32_t rows;
  int32_t origin_x;
  int32_t origin_y;
} GridSpec;

// Contrasts clamp vs wrap, row vs col indexing, AoS vs SoA, CSR vs linked bins, and stencil vs linear scan.
int32_t cell_coord_clamp(int32_t coord, int32_t origin, int32_t cell_size,
                         int32_t dim) {
  int64_t rel = (int64_t)coord - (int64_t)origin;
  if (rel <= 0)
    return 0;
  int64_t idx = rel / (int64_t)cell_size;
  if (idx >= (int64_t)dim)
    return dim - 1;
  return (int32_t)idx;
}

int32_t cell_coord_wrap(int32_t coord, int32_t origin, int32_t cell_size,
                        int32_t dim) {
  int64_t rel = (int64_t)coord - (int64_t)origin;
  int64_t q = rel / (int64_t)cell_size;
  if (rel < 0 && rel % (int64_t)cell_size != 0)
    --q;
  int64_t m = q % (int64_t)dim;
  if (m < 0)
    m += (int64_t)dim;
  return (int32_t)m;
}

size_t bin_index_row_major(int32_t cx, int32_t cy, int32_t cols) {
  return (size_t)cy * (size_t)cols + (size_t)cx;
}

size_t bin_index_col_major(int32_t cx, int32_t cy, int32_t rows) {
  return (size_t)cx * (size_t)rows + (size_t)cy;
}

size_t bin_hash_spatial(int32_t cx, int32_t cy, size_t table_mask) {
  uint32_t hx = (uint32_t)cx * 73856093u;
  uint32_t hy = (uint32_t)cy * 19349663u;
  return (size_t)(hx ^ hy) & table_mask;
}

void grid_count_aos(const Point2i *pts, size_t count, const GridSpec *spec,
                    uint32_t *counts) {
  for (size_t i = 0u; i < count; ++i) {
    int32_t cx =
        cell_coord_clamp(pts[i].x, spec->origin_x, spec->cell_size, spec->cols);
    int32_t cy =
        cell_coord_clamp(pts[i].y, spec->origin_y, spec->cell_size, spec->rows);
    ++counts[bin_index_row_major(cx, cy, spec->cols)];
  }
}

void grid_count_soa(const PointsSoA *pts, const GridSpec *spec,
                    uint32_t *counts) {
  for (size_t i = 0u; i < pts->count; ++i) {
    int32_t cx =
        cell_coord_clamp(pts->x[i], spec->origin_x, spec->cell_size, spec->cols);
    int32_t cy =
        cell_coord_clamp(pts->y[i], spec->origin_y, spec->cell_size, spec->rows);
    ++counts[bin_index_row_major(cx, cy, spec->cols)];
  }
}

uint32_t grid_prefix_sum_exclusive(const uint32_t *counts, uint32_t *offsets,
                                   size_t num_cells) {
  uint32_t sum = 0u;
  for (size_t i = 0u; i < num_cells; ++i) {
    offsets[i] = sum;
    sum += counts[i];
  }
  offsets[num_cells] = sum;
  return sum;
}

void grid_scatter_csr(const Point2i *pts, size_t count, const GridSpec *spec,
                      const uint32_t *offsets, uint32_t *cursor,
                      uint32_t *indices) {
  size_t cells = (size_t)spec->cols * (size_t)spec->rows;
  for (size_t c = 0u; c < cells; ++c)
    cursor[c] = offsets[c];
  for (size_t i = 0u; i < count; ++i) {
    int32_t cx =
        cell_coord_clamp(pts[i].x, spec->origin_x, spec->cell_size, spec->cols);
    int32_t cy =
        cell_coord_clamp(pts[i].y, spec->origin_y, spec->cell_size, spec->rows);
    size_t bin = bin_index_row_major(cx, cy, spec->cols);
    indices[cursor[bin]++] = (uint32_t)i;
  }
}

void grid_build_linked(const Point2i *pts, size_t count, const GridSpec *spec,
                       int32_t *heads, int32_t *next) {
  size_t cells = (size_t)spec->cols * (size_t)spec->rows;
  for (size_t c = 0u; c < cells; ++c)
    heads[c] = -1;
  for (size_t i = 0u; i < count; ++i) {
    int32_t cx =
        cell_coord_clamp(pts[i].x, spec->origin_x, spec->cell_size, spec->cols);
    int32_t cy =
        cell_coord_clamp(pts[i].y, spec->origin_y, spec->cell_size, spec->rows);
    size_t bin = bin_index_row_major(cx, cy, spec->cols);
    next[i] = heads[bin];
    heads[bin] = (int32_t)i;
  }
}

uint32_t grid_query_stencil_csr(const Point2i *pts, const uint32_t *offsets,
                                const uint32_t *indices, const GridSpec *spec,
                                int32_t qx, int32_t qy, int64_t r2) {
  int32_t cx = cell_coord_clamp(qx, spec->origin_x, spec->cell_size, spec->cols);
  int32_t cy = cell_coord_clamp(qy, spec->origin_y, spec->cell_size, spec->rows);
  uint32_t hits = 0u;
  for (int32_t dy = -1; dy <= 1; ++dy) {
    int32_t ny = cy + dy;
    if (ny < 0 || ny >= spec->rows)
      continue;
    for (int32_t dx = -1; dx <= 1; ++dx) {
      int32_t nx = cx + dx;
      if (nx < 0 || nx >= spec->cols)
        continue;
      size_t bin = bin_index_row_major(nx, ny, spec->cols);
      for (uint32_t k = offsets[bin]; k < offsets[bin + 1u]; ++k) {
        int64_t ex = (int64_t)pts[indices[k]].x - (int64_t)qx;
        int64_t ey = (int64_t)pts[indices[k]].y - (int64_t)qy;
        if (ex * ex + ey * ey <= r2)
          ++hits;
      }
    }
  }
  return hits;
}

uint32_t grid_query_stencil_linked(const Point2i *pts, const int32_t *heads,
                                   const int32_t *next, const GridSpec *spec,
                                   int32_t qx, int32_t qy, int64_t r2) {
  int32_t cx = cell_coord_clamp(qx, spec->origin_x, spec->cell_size, spec->cols);
  int32_t cy = cell_coord_clamp(qy, spec->origin_y, spec->cell_size, spec->rows);
  uint32_t hits = 0u;
  for (int32_t dy = -1; dy <= 1; ++dy) {
    int32_t ny = cy + dy;
    if (ny < 0 || ny >= spec->rows)
      continue;
    for (int32_t dx = -1; dx <= 1; ++dx) {
      int32_t nx = cx + dx;
      if (nx < 0 || nx >= spec->cols)
        continue;
      size_t bin = bin_index_row_major(nx, ny, spec->cols);
      for (int32_t i = heads[bin]; i != -1; i = next[i]) {
        int64_t ex = (int64_t)pts[i].x - (int64_t)qx;
        int64_t ey = (int64_t)pts[i].y - (int64_t)qy;
        if (ex * ex + ey * ey <= r2)
          ++hits;
      }
    }
  }
  return hits;
}

uint32_t grid_query_linear(const Point2i *pts, size_t count, int32_t qx,
                           int32_t qy, int64_t r2) {
  uint32_t hits = 0u;
  for (size_t i = 0u; i < count; ++i) {
    int64_t ex = (int64_t)pts[i].x - (int64_t)qx;
    int64_t ey = (int64_t)pts[i].y - (int64_t)qy;
    if (ex * ex + ey * ey <= r2)
      ++hits;
  }
  return hits;
}

int main(int argc, char **argv) {
  enum { N = 48, COLS = 8, ROWS = 8, CELLS = COLS * ROWS };
  Point2i pts[N];
  int32_t px[N];
  int32_t py[N];
  uint32_t seed =
      (uint32_t)argc * 0xc2b2ae35u + (uint32_t)(unsigned char)argv[0][0];
  for (size_t i = 0u; i < N; ++i) {
    seed = seed * 1664525u + 1013904223u;
    px[i] = (int32_t)(seed & 0x7fu);
    seed = seed * 1664525u + 1013904223u;
    py[i] = (int32_t)(seed & 0x7fu);
    pts[i].x = px[i];
    pts[i].y = py[i];
  }

  GridSpec spec = {16, COLS, ROWS, 0, 0};
  PointsSoA soa = {px, py, N};
  uint32_t counts_aos[CELLS] = {0u};
  uint32_t counts_soa[CELLS] = {0u};
  uint32_t offsets[CELLS + 1];
  uint32_t cursor[CELLS];
  uint32_t indices[N];
  int32_t heads[CELLS];
  int32_t next[N];

  grid_count_aos(pts, N, &spec, counts_aos);
  grid_count_soa(&soa, &spec, counts_soa);
  uint32_t total = grid_prefix_sum_exclusive(counts_aos, offsets, CELLS);
  grid_scatter_csr(pts, N, &spec, offsets, cursor, indices);
  grid_build_linked(pts, N, &spec, heads, next);

  int32_t qx = pts[argc % N].x;
  int32_t qy = pts[argc % N].y;
  int64_t r2 = 256;
  uint32_t acc = total + counts_soa[bin_index_row_major(2, 3, COLS)];
  acc += (uint32_t)bin_index_col_major(2, 3, ROWS);
  acc += (uint32_t)bin_hash_spatial(qx, qy, 63u);
  acc += (uint32_t)cell_coord_wrap(-qx, spec.origin_x, spec.cell_size, COLS);
  acc += grid_query_stencil_csr(pts, offsets, indices, &spec, qx, qy, r2);
  acc += grid_query_stencil_linked(pts, heads, next, &spec, qx, qy, r2);
  acc += grid_query_linear(pts, N, qx, qy, r2);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
