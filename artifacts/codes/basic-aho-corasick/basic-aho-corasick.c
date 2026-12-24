#include <stddef.h>
#include <stdint.h>

#define AC_MAX_NODES 64
#define AC_ALPHA 16

typedef struct {
  uint16_t next[AC_MAX_NODES * AC_ALPHA];
  uint16_t fail[AC_MAX_NODES];
  uint16_t dict[AC_MAX_NODES];
  uint32_t out_mask[AC_MAX_NODES];
  uint16_t out_count[AC_MAX_NODES];
  uint16_t depth[AC_MAX_NODES];
  size_t node_count;
} AcTrie;

// Variants contrast trie construction, fail-link traversal, complete DFA, and output aggregation.
void ac_trie_init(AcTrie *ac) {
  for (size_t i = 0; i < AC_MAX_NODES * AC_ALPHA; ++i)
    ac->next[i] = 0;
  for (size_t i = 0; i < AC_MAX_NODES; ++i) {
    ac->fail[i] = 0;
    ac->dict[i] = 0;
    ac->out_mask[i] = 0;
    ac->out_count[i] = 0;
    ac->depth[i] = 0;
  }
  ac->node_count = 1;
}

uint16_t ac_insert_pattern(AcTrie *ac, const uint8_t *pat, size_t len,
                           uint32_t id) {
  uint16_t cur = 0;
  for (size_t i = 0; i < len; ++i) {
    size_t c = (size_t)(pat[i] - 'a') % AC_ALPHA;
    uint16_t nxt = ac->next[(size_t)cur * AC_ALPHA + c];
    if (nxt == 0) {
      if (ac->node_count >= AC_MAX_NODES)
        return 0;
      nxt = (uint16_t)ac->node_count++;
      ac->next[(size_t)cur * AC_ALPHA + c] = nxt;
      ac->depth[nxt] = (uint16_t)(ac->depth[cur] + 1u);
    }
    cur = nxt;
  }
  if (id < 32u)
    ac->out_mask[cur] |= (1u << id);
  ac->out_count[cur] = (uint16_t)(ac->out_count[cur] + 1u);
  return cur;
}

void ac_build_fail_bfs(AcTrie *ac) {
  uint16_t queue[AC_MAX_NODES];
  size_t head = 0, tail = 0;
  for (size_t c = 0; c < AC_ALPHA; ++c) {
    uint16_t nxt = ac->next[c];
    if (nxt != 0) {
      ac->fail[nxt] = 0;
      queue[tail++] = nxt;
    }
  }
  while (head < tail) {
    uint16_t u = queue[head++];
    for (size_t c = 0; c < AC_ALPHA; ++c) {
      uint16_t v = ac->next[(size_t)u * AC_ALPHA + c];
      if (v == 0)
        continue;
      uint16_t f = ac->fail[u];
      while (f != 0 && ac->next[(size_t)f * AC_ALPHA + c] == 0)
        f = ac->fail[f];
      uint16_t nf = ac->next[(size_t)f * AC_ALPHA + c];
      ac->fail[v] = nf;
      ac->dict[v] = (ac->out_mask[nf] != 0) ? nf : ac->dict[nf];
      ac->out_mask[v] |= ac->out_mask[nf];
      ac->out_count[v] = (uint16_t)(ac->out_count[v] + ac->out_count[nf]);
      queue[tail++] = v;
    }
  }
}

void ac_build_goto_complete(AcTrie *ac) {
  uint16_t queue[AC_MAX_NODES];
  size_t head = 0, tail = 0;
  for (size_t c = 0; c < AC_ALPHA; ++c) {
    uint16_t nxt = ac->next[c];
    if (nxt != 0)
      queue[tail++] = nxt;
  }
  while (head < tail) {
    uint16_t u = queue[head++];
    uint16_t f = ac->fail[u];
    for (size_t c = 0; c < AC_ALPHA; ++c) {
      uint16_t v = ac->next[(size_t)u * AC_ALPHA + c];
      if (v != 0)
        queue[tail++] = v;
      else
        ac->next[(size_t)u * AC_ALPHA + c] = ac->next[(size_t)f * AC_ALPHA + c];
    }
  }
}

size_t ac_count_hits_fail_loop(const AcTrie *ac, const uint8_t *text,
                               size_t n) {
  uint16_t state = 0;
  size_t hits = 0;
  for (size_t i = 0; i < n; ++i) {
    size_t c = (size_t)(text[i] - 'a') % AC_ALPHA;
    while (state != 0 && ac->next[(size_t)state * AC_ALPHA + c] == 0)
      state = ac->fail[state];
    state = ac->next[(size_t)state * AC_ALPHA + c];
    hits += ac->out_count[state];
  }
  return hits;
}

size_t ac_count_hits_dfa(const AcTrie *ac, const uint8_t *text, size_t n) {
  uint16_t state = 0;
  size_t hits = 0;
  for (size_t i = 0; i < n; ++i) {
    size_t c = (size_t)(text[i] - 'a') % AC_ALPHA;
    state = ac->next[(size_t)state * AC_ALPHA + c];
    hits += ac->out_count[state];
  }
  return hits;
}

size_t ac_first_match_end(const AcTrie *ac, const uint8_t *text, size_t n) {
  uint16_t state = 0;
  for (size_t i = 0; i < n; ++i) {
    size_t c = (size_t)(text[i] - 'a') % AC_ALPHA;
    state = ac->next[(size_t)state * AC_ALPHA + c];
    if (ac->out_mask[state] != 0)
      return i + 1;
  }
  return n + 1;
}

uint32_t ac_match_mask(const AcTrie *ac, const uint8_t *text, size_t n) {
  uint16_t state = 0;
  uint32_t seen = 0;
  for (size_t i = 0; i < n; ++i) {
    size_t c = (size_t)(text[i] - 'a') % AC_ALPHA;
    state = ac->next[(size_t)state * AC_ALPHA + c];
    seen |= ac->out_mask[state];
  }
  return seen;
}

size_t ac_count_dict_links(const AcTrie *ac, const uint8_t *text, size_t n) {
  uint16_t state = 0;
  size_t hits = 0;
  for (size_t i = 0; i < n; ++i) {
    size_t c = (size_t)(text[i] - 'a') % AC_ALPHA;
    state = ac->next[(size_t)state * AC_ALPHA + c];
    for (uint16_t d = state; d != 0; d = ac->dict[d]) {
      if (ac->out_count[d] != 0)
        ++hits;
    }
  }
  return hits;
}

size_t ac_count_longest_depth(const AcTrie *ac, const uint8_t *text, size_t n) {
  uint16_t state = 0;
  size_t total_depth = 0;
  for (size_t i = 0; i < n; ++i) {
    size_t c = (size_t)(text[i] - 'a') % AC_ALPHA;
    state = ac->next[(size_t)state * AC_ALPHA + c];
    if (ac->out_mask[state] != 0)
      total_depth += ac->depth[state];
  }
  return total_depth;
}

size_t ac_count_nonoverlapping(const AcTrie *ac, const uint8_t *text,
                               size_t n) {
  uint16_t state = 0;
  size_t hits = 0;
  for (size_t i = 0; i < n; ++i) {
    size_t c = (size_t)(text[i] - 'a') % AC_ALPHA;
    state = ac->next[(size_t)state * AC_ALPHA + c];
    if (ac->out_mask[state] != 0) {
      ++hits;
      state = 0;
    }
  }
  return hits;
}

int main(int argc, char **argv) {
  AcTrie ac;
  ac_trie_init(&ac);
  unsigned seed = (unsigned)argc + (unsigned)(unsigned char)argv[0][0];
  uint8_t p0[3], p1[4], p2[2], p3[3];
  for (size_t i = 0; i < 3; ++i)
    p0[i] = (uint8_t)('a' + ((i + seed) & 7u));
  for (size_t i = 0; i < 4; ++i)
    p1[i] = (uint8_t)('a' + ((i + seed + 1u) & 7u));
  p2[0] = p0[1];
  p2[1] = p0[2];
  p3[0] = p1[0];
  p3[1] = p1[2];
  p3[2] = p1[3];

  uint16_t end_nodes = 0;
  end_nodes = (uint16_t)(end_nodes + ac_insert_pattern(&ac, p0, 3, 0));
  end_nodes = (uint16_t)(end_nodes + ac_insert_pattern(&ac, p1, 4, 1));
  end_nodes = (uint16_t)(end_nodes + ac_insert_pattern(&ac, p2, 2, 2));
  end_nodes = (uint16_t)(end_nodes + ac_insert_pattern(&ac, p3, 3, 3));
  ac_build_fail_bfs(&ac);

  uint8_t text[64];
  for (size_t i = 0; i < 64; ++i)
    text[i] = (uint8_t)('a' + ((i * 5u + seed) & 7u));
  text[12] = p0[0]; text[13] = p0[1]; text[14] = p0[2];
  text[30] = p1[0]; text[31] = p1[1]; text[32] = p1[2]; text[33] = p1[3];

  size_t acc = end_nodes;
  acc += ac_count_hits_fail_loop(&ac, text, 64);
  ac_build_goto_complete(&ac);
  acc += ac_count_hits_dfa(&ac, text, 64);
  acc += ac_first_match_end(&ac, text, 64);
  acc += ac_match_mask(&ac, text, 64);
  acc += ac_count_dict_links(&ac, text, 64);
  acc += ac_count_longest_depth(&ac, text, 64);
  acc += ac_count_nonoverlapping(&ac, text, 64);
  return (int)(acc & 0x7fu) + (argv[0][0] == 0);
}
