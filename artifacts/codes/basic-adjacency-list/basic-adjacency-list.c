#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#define ADJ_MAX_NODES 32u
#define ADJ_MAX_EDGES 128u
#define ADJ_NIL UINT32_MAX

struct adj_node {
  uint32_t to;
  uint32_t weight;
  struct adj_node *next;
};

struct adj_pool {
  uint32_t head[ADJ_MAX_NODES];
  uint32_t to[ADJ_MAX_EDGES];
  uint32_t weight[ADJ_MAX_EDGES];
  uint32_t next[ADJ_MAX_EDGES];
  uint32_t edge_count;
};

/* Contrasts heap-allocated linked-node adjacency lists against array-backed forward-star pools. */

static uint32_t adj_node_push_front(struct adj_node **head, uint32_t to, uint32_t weight) {
  struct adj_node *node = (struct adj_node *)malloc(sizeof(*node));
  if (node == NULL) {
    return 0u;
  }
  node->to = to;
  node->weight = weight;
  node->next = *head;
  *head = node;
  return 1u;
}

static uint32_t adj_list_free(struct adj_node **heads, uint32_t n) {
  uint32_t freed = 0u;
  for (uint32_t u = 0u; u < n; ++u) {
    struct adj_node *cur = heads[u];
    while (cur != NULL) {
      struct adj_node *nxt = cur->next;
      free(cur);
      cur = nxt;
      ++freed;
    }
    heads[u] = NULL;
  }
  return freed;
}

static uint32_t adj_list_has_edge(struct adj_node *const *heads, uint32_t u, uint32_t v) {
  for (const struct adj_node *cur = heads[u]; cur != NULL; cur = cur->next) {
    if (cur->to == v) {
      return 1u;
    }
  }
  return 0u;
}

static uint32_t adj_list_out_degree(struct adj_node *const *heads, uint32_t u) {
  uint32_t deg = 0u;
  for (const struct adj_node *cur = heads[u]; cur != NULL; cur = cur->next) {
    ++deg;
  }
  return deg;
}

static uint32_t adj_list_max_weight(struct adj_node *const *heads, uint32_t u) {
  uint32_t best = 0u;
  for (const struct adj_node *cur = heads[u]; cur != NULL; cur = cur->next) {
    if (cur->weight > best) {
      best = cur->weight;
    }
  }
  return best;
}

static uint32_t adj_list_remove_edge(struct adj_node **heads, uint32_t u, uint32_t v) {
  struct adj_node **link = &heads[u];
  while (*link != NULL) {
    if ((*link)->to == v) {
      struct adj_node *victim = *link;
      *link = victim->next;
      free(victim);
      return 1u;
    }
    link = &(*link)->next;
  }
  return 0u;
}

static uint32_t adj_list_reverse_bucket(struct adj_node **heads, uint32_t u) {
  struct adj_node *prev = NULL;
  struct adj_node *cur = heads[u];
  while (cur != NULL) {
    struct adj_node *nxt = cur->next;
    cur->next = prev;
    prev = cur;
    cur = nxt;
  }
  heads[u] = prev;
  return prev != NULL ? prev->to + 1u : 0u;
}

static uint32_t adj_pool_add_edge(struct adj_pool *p, uint32_t u, uint32_t v, uint32_t w) {
  if (p->edge_count >= ADJ_MAX_EDGES) {
    return 0u;
  }
  uint32_t id = p->edge_count++;
  p->to[id] = v;
  p->weight[id] = w;
  p->next[id] = p->head[u];
  p->head[u] = id;
  return 1u;
}

static uint32_t adj_pool_has_edge(const struct adj_pool *p, uint32_t u, uint32_t v) {
  for (uint32_t e = p->head[u]; e != ADJ_NIL; e = p->next[e]) {
    if (p->to[e] == v) {
      return 1u;
    }
  }
  return 0u;
}

static uint32_t adj_pool_weight_sum(const struct adj_pool *p, uint32_t u) {
  uint32_t sum = 0u;
  for (uint32_t e = p->head[u]; e != ADJ_NIL; e = p->next[e]) {
    sum += p->weight[e];
  }
  return sum;
}

static uint32_t adj_pool_in_degrees(const struct adj_pool *p, uint32_t n, uint32_t *in_deg) {
  uint32_t max_deg = 0u;
  for (uint32_t u = 0u; u < n; ++u) {
    in_deg[u] = 0u;
  }
  for (uint32_t e = 0u; e < p->edge_count; ++e) {
    uint32_t v = p->to[e];
    if (v < n) {
      in_deg[v] += 1u;
      if (in_deg[v] > max_deg) {
        max_deg = in_deg[v];
      }
    }
  }
  return max_deg;
}

static uint32_t adj_pool_to_undirected_count(const struct adj_pool *p, uint32_t n) {
  uint32_t pairs = 0u;
  for (uint32_t u = 0u; u < n; ++u) {
    for (uint32_t e = p->head[u]; e != ADJ_NIL; e = p->next[e]) {
      uint32_t v = p->to[e];
      if (u < v && adj_pool_has_edge(p, v, u) != 0u) {
        ++pairs;
      }
    }
  }
  return pairs;
}

int main(int argc, char **argv) {
  const uint32_t n = 16u;
  uint32_t seed = (uint32_t)argc + (uint32_t)(unsigned char)argv[0][0];
  struct adj_node *heads[ADJ_MAX_NODES];
  struct adj_pool pool;
  uint32_t in_deg[ADJ_MAX_NODES];
  uint32_t acc = 0u;

  for (uint32_t u = 0u; u < n; ++u) {
    heads[u] = NULL;
    pool.head[u] = ADJ_NIL;
  }
  pool.edge_count = 0u;

  for (uint32_t i = 0u; i < 48u; ++i) {
    uint32_t u = (i * 5u + seed) % n;
    uint32_t v = (u + 1u + (i % 7u)) % n;
    uint32_t w = (i * 3u + seed) % 19u + 1u;
    acc += adj_node_push_front(&heads[u], v, w);
    acc += adj_pool_add_edge(&pool, u, v, w);
  }

  uint32_t u0 = seed % n;
  uint32_t v0 = (u0 + 2u) % n;
  acc += adj_list_has_edge(heads, u0, v0);
  acc += adj_list_out_degree(heads, u0);
  acc += adj_list_max_weight(heads, u0);
  acc += adj_list_reverse_bucket(heads, u0);
  acc += adj_list_remove_edge(heads, u0, v0);
  acc += adj_pool_has_edge(&pool, u0, v0);
  acc += adj_pool_weight_sum(&pool, u0);
  acc += adj_pool_in_degrees(&pool, n, in_deg);
  acc += adj_pool_to_undirected_count(&pool, n);
  acc += adj_list_free(heads, n);

  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
