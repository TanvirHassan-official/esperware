#include <stddef.h>
#include <stdint.h>

// Variants contrast DSU compression, two-pass vs flood-fill, connectivity, and run-length scans.
uint32_t ccl_dsu_find_naive(const uint32_t *parent, uint32_t x) {
  while (parent[x] != x)
    x = parent[x];
  return x;
}

uint32_t ccl_dsu_find_compress(uint32_t *parent, uint32_t x) {
  uint32_t root = x;
  while (parent[root] != root)
    root = parent[root];
  while (parent[x] != root) {
    uint32_t next = parent[x];
    parent[x] = root;
    x = next;
  }
  return root;
}

uint32_t ccl_dsu_find_halving(uint32_t *parent, uint32_t x) {
  while (parent[x] != x) {
    parent[x] = parent[parent[x]];
    x = parent[x];
  }
  return x;
}

static void dsu_union(uint32_t *parent, uint32_t a, uint32_t b) {
  uint32_t ra = ccl_dsu_find_compress(parent, a);
  uint32_t rb = ccl_dsu_find_compress(parent, b);
  if (ra < rb)
    parent[rb] = ra;
  else if (rb < ra)
    parent[ra] = rb;
}

uint32_t ccl_two_pass_4conn(const uint8_t *img, uint32_t *labels, size_t w,
                            size_t h, uint32_t *parent, size_t parent_cap) {
  uint32_t next_label = 1u;
  parent[0] = 0u;
  for (size_t y = 0; y < h; ++y) {
    for (size_t x = 0; x < w; ++x) {
      size_t idx = y * w + x;
      if (img[idx] == 0u) { labels[idx] = 0u; continue; }
      uint32_t up = y > 0u ? labels[(y - 1u) * w + x] : 0u;
      uint32_t left = x > 0u ? labels[idx - 1u] : 0u;
      if (up == 0u && left == 0u && next_label < parent_cap) {
        parent[next_label] = next_label;
        labels[idx] = next_label++;
      } else if (up != 0u && left == 0u) {
        labels[idx] = up;
      } else if (up == 0u && left != 0u) {
        labels[idx] = left;
      } else {
        uint32_t m = up < left ? up : left;
        labels[idx] = m;
        dsu_union(parent, up, left);
      }
    }
  }
  for (size_t i = 0; i < w * h; ++i) {
    if (labels[i] != 0u)
      labels[i] = ccl_dsu_find_compress(parent, labels[i]);
  }
  return next_label - 1u;
}

uint32_t ccl_two_pass_8conn(const uint8_t *img, uint32_t *labels, size_t w,
                            size_t h, uint32_t *parent, size_t parent_cap) {
  uint32_t next_label = 1u;
  parent[0] = 0u;
  for (size_t y = 0; y < h; ++y) {
    for (size_t x = 0; x < w; ++x) {
      size_t idx = y * w + x;
      if (img[idx] == 0u) { labels[idx] = 0u; continue; }
      uint32_t nbr[4] = {
          (y > 0u && x > 0u) ? labels[(y - 1u) * w + x - 1u] : 0u,
          y > 0u ? labels[(y - 1u) * w + x] : 0u,
          (y > 0u && x + 1u < w) ? labels[(y - 1u) * w + x + 1u] : 0u,
          x > 0u ? labels[idx - 1u] : 0u};
      uint32_t best = 0u;
      for (size_t k = 0; k < 4u; ++k) {
        if (nbr[k] != 0u && (best == 0u || nbr[k] < best))
          best = nbr[k];
      }
      if (best == 0u && next_label < parent_cap) {
        parent[next_label] = next_label;
        labels[idx] = next_label++;
      } else {
        labels[idx] = best;
        for (size_t k = 0; k < 4u; ++k) {
          if (nbr[k] != 0u)
            dsu_union(parent, best, nbr[k]);
        }
      }
    }
  }
  for (size_t i = 0; i < w * h; ++i) {
    if (labels[i] != 0u)
      labels[i] = ccl_dsu_find_halving(parent, labels[i]);
  }
  return next_label - 1u;
}

uint32_t ccl_two_pass_ptr_walk(const uint8_t *img, uint32_t *labels, size_t w,
                               size_t h, uint32_t *parent, size_t parent_cap) {
  uint32_t next_label = 1u;
  parent[0] = 0u;
  for (size_t y = 0; y < h; ++y) {
    const uint8_t *src = img + y * w;
    uint32_t *cur = labels + y * w;
    const uint32_t *prev = y > 0u ? cur - w : NULL;
    for (size_t x = 0; x < w; ++x) {
      if (src[x] == 0u) { cur[x] = 0u; continue; }
      uint32_t up = prev != NULL ? prev[x] : 0u;
      uint32_t left = x > 0u ? cur[x - 1u] : 0u;
      if (up == 0u && left == 0u && next_label < parent_cap) {
        parent[next_label] = next_label;
        cur[x] = next_label++;
      } else if (up == 0u) {
        cur[x] = left;
      } else if (left == 0u) {
        cur[x] = up;
      } else {
        cur[x] = up < left ? up : left;
        dsu_union(parent, up, left);
      }
    }
  }
  for (size_t i = 0; i < w * h; ++i) {
    if (labels[i] != 0u)
      labels[i] = ccl_dsu_find_naive(parent, labels[i]);
  }
  return next_label - 1u;
}

uint32_t ccl_bfs_queue_4conn(const uint8_t *img, uint32_t *labels, size_t w,
                             size_t h, size_t *queue, size_t qcap) {
  for (size_t i = 0; i < w * h; ++i)
    labels[i] = 0u;
  uint32_t label = 0u;
  for (size_t sy = 0; sy < h; ++sy) {
    for (size_t sx = 0; sx < w; ++sx) {
      size_t start = sy * w + sx;
      if (img[start] == 0u || labels[start] != 0u)
        continue;
      label += 1u;
      size_t head = 0u;
      size_t tail = 0u;
      labels[start] = label;
      queue[tail++] = start;
      while (head < tail && tail < qcap) {
        size_t cur = queue[head++];
        size_t cx = cur % w;
        size_t cy = cur / w;
        if (cx > 0u && img[cur - 1u] != 0u && labels[cur - 1u] == 0u && tail < qcap) {
          labels[cur - 1u] = label; queue[tail++] = cur - 1u;
        }
        if (cx + 1u < w && img[cur + 1u] != 0u && labels[cur + 1u] == 0u && tail < qcap) {
          labels[cur + 1u] = label; queue[tail++] = cur + 1u;
        }
        if (cy > 0u && img[cur - w] != 0u && labels[cur - w] == 0u && tail < qcap) {
          labels[cur - w] = label; queue[tail++] = cur - w;
        }
        if (cy + 1u < h && img[cur + w] != 0u && labels[cur + w] == 0u && tail < qcap) {
          labels[cur + w] = label; queue[tail++] = cur + w;
        }
      }
    }
  }
  return label;
}

uint32_t ccl_dfs_stack_4conn(const uint8_t *img, uint32_t *labels, size_t w,
                             size_t h, size_t *stack, size_t scap) {
  for (size_t i = 0; i < w * h; ++i)
    labels[i] = 0u;
  uint32_t label = 0u;
  for (size_t i = 0; i < w * h; ++i) {
    if (img[i] == 0u || labels[i] != 0u)
      continue;
    label += 1u;
    size_t top = 0u;
    labels[i] = label;
    stack[top++] = i;
    while (top > 0u) {
      size_t cur = stack[--top];
      size_t cx = cur % w;
      size_t cy = cur / w;
      if (cx > 0u && img[cur - 1u] != 0u && labels[cur - 1u] == 0u && top < scap) {
        labels[cur - 1u] = label; stack[top++] = cur - 1u;
      }
      if (cx + 1u < w && img[cur + 1u] != 0u && labels[cur + 1u] == 0u && top < scap) {
        labels[cur + 1u] = label; stack[top++] = cur + 1u;
      }
      if (cy > 0u && img[cur - w] != 0u && labels[cur - w] == 0u && top < scap) {
        labels[cur - w] = label; stack[top++] = cur - w;
      }
      if (cy + 1u < h && img[cur + w] != 0u && labels[cur + w] == 0u && top < scap) {
        labels[cur + w] = label; stack[top++] = cur + w;
      }
    }
  }
  return label;
}

uint32_t ccl_dfs_stack_8conn(const uint8_t *img, uint32_t *labels, size_t w,
                             size_t h, size_t *stack, size_t scap) {
  static const int32_t dx[8] = {-1, 0, 1, -1, 1, -1, 0, 1};
  static const int32_t dy[8] = {-1, -1, -1, 0, 0, 1, 1, 1};
  for (size_t i = 0; i < w * h; ++i)
    labels[i] = 0u;
  uint32_t label = 0u;
  for (size_t i = 0; i < w * h; ++i) {
    if (img[i] == 0u || labels[i] != 0u)
      continue;
    label += 1u;
    size_t top = 0u;
    labels[i] = label;
    stack[top++] = i;
    while (top > 0u) {
      size_t cur = stack[--top];
      int32_t cx = (int32_t)(cur % w);
      int32_t cy = (int32_t)(cur / w);
      for (size_t k = 0; k < 8u; ++k) {
        int32_t nx = cx + dx[k];
        int32_t ny = cy + dy[k];
        if (nx >= 0 && ny >= 0 && (size_t)nx < w && (size_t)ny < h) {
          size_t ni = (size_t)ny * w + (size_t)nx;
          if (img[ni] != 0u && labels[ni] == 0u && top < scap) {
            labels[ni] = label;
            stack[top++] = ni;
          }
        }
      }
    }
  }
  return label;
}

uint32_t ccl_run_length_scan(const uint8_t *img, uint32_t *labels, size_t w,
                             size_t h, uint32_t *parent, size_t parent_cap) {
  for (size_t i = 0; i < w * h; ++i)
    labels[i] = 0u;
  uint32_t next_label = 1u;
  parent[0] = 0u;
  for (size_t y = 0; y < h; ++y) {
    size_t x = 0u;
    while (x < w) {
      while (x < w && img[y * w + x] == 0u)
        x += 1u;
      if (x >= w)
        break;
      size_t start = x;
      uint32_t run_label = 0u;
      while (x < w && img[y * w + x] != 0u) {
        if (y > 0u && labels[(y - 1u) * w + x] != 0u) {
          uint32_t up = labels[(y - 1u) * w + x];
          if (run_label == 0u)
            run_label = up;
          else
            dsu_union(parent, run_label, up);
        }
        x += 1u;
      }
      if (run_label == 0u && next_label < parent_cap) {
        parent[next_label] = next_label;
        run_label = next_label++;
      }
      for (size_t rx = start; rx < x; ++rx)
        labels[y * w + rx] = run_label;
    }
  }
  for (size_t i = 0; i < w * h; ++i) {
    if (labels[i] != 0u)
      labels[i] = ccl_dsu_find_compress(parent, labels[i]);
  }
  return next_label - 1u;
}

uint32_t ccl_relabel_sequential(uint32_t *labels, size_t count, uint32_t *remap,
                                size_t remap_cap) {
  for (size_t i = 0; i < remap_cap; ++i)
    remap[i] = 0u;
  uint32_t next_id = 1u;
  for (size_t i = 0; i < count; ++i) {
    uint32_t old = labels[i];
    if (old == 0u || old >= remap_cap)
      continue;
    if (remap[old] == 0u)
      remap[old] = next_id++;
    labels[i] = remap[old];
  }
  return next_id - 1u;
}

uint32_t ccl_largest_component_area(const uint32_t *labels, size_t count,
                                    uint32_t *areas, size_t areas_cap) {
  for (size_t i = 0; i < areas_cap; ++i)
    areas[i] = 0u;
  uint32_t best = 0u;
  for (size_t i = 0; i < count; ++i) {
    uint32_t id = labels[i];
    if (id != 0u && id < areas_cap) {
      areas[id] += 1u;
      if (areas[id] > best)
        best = areas[id];
    }
  }
  return best;
}

int main(int argc, char **argv) {
  enum { W = 12, H = 12, N = W * H };
  uint8_t img[N];
  uint32_t labels[N];
  uint32_t parent[N + 1];
  uint32_t remap[N + 1];
  size_t buf[N];
  uint32_t seed = (uint32_t)(argc + (unsigned char)argv[0][0]);
  for (size_t y = 0; y < H; ++y) {
    for (size_t x = 0; x < W; ++x) {
      uint32_t v = (uint32_t)((x * 5u + y * 3u + seed) % 7u);
      img[y * W + x] = v < 3u ? 1u : 0u;
    }
  }
  uint32_t sum = 0u;
  sum += ccl_two_pass_4conn(img, labels, W, H, parent, N + 1);
  sum += ccl_relabel_sequential(labels, N, remap, N + 1);
  sum += ccl_largest_component_area(labels, N, remap, N + 1);
  sum += ccl_two_pass_8conn(img, labels, W, H, parent, N + 1);
  sum += ccl_two_pass_ptr_walk(img, labels, W, H, parent, N + 1);
  sum += ccl_bfs_queue_4conn(img, labels, W, H, buf, N);
  sum += ccl_dfs_stack_4conn(img, labels, W, H, buf, N);
  sum += ccl_dfs_stack_8conn(img, labels, W, H, buf, N);
  sum += ccl_run_length_scan(img, labels, W, H, parent, N + 1);
  sum += ccl_dsu_find_naive(parent, 1u);
  sum += ccl_dsu_find_compress(parent, 1u);
  sum += ccl_dsu_find_halving(parent, 1u);
  for (size_t i = 0; i < N; ++i)
    sum += labels[i];
  return (int)(sum & 0x7fu) + (argv[0][0] == 0);
}
