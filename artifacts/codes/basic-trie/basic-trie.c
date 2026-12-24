#include <stdint.h>
#include <stdlib.h>

// Tries index fixed-alphabet strings character by character for exact and prefix queries.
typedef struct trie_node {
  struct trie_node *children[26];
  uint32_t subtree_words;
  uint8_t is_terminal;
} trie_node;

static trie_node *trie_node_new(void) {
  trie_node *node = malloc(sizeof *node);
  if (node == NULL)
    return NULL;
  for (uint32_t i = 0u; i < 26u; ++i)
    node->children[i] = NULL;
  node->subtree_words = 0u;
  node->is_terminal = 0u;
  return node;
}

int trie_contains(const trie_node *root, const char *word) {
  if (root == NULL)
    return 0;
  const trie_node *cur = root;
  for (uint32_t i = 0u; word[i] != '\0'; ++i) {
    uint32_t idx = (uint32_t)(unsigned char)(word[i] - 'a');
    if (idx >= 26u || cur->children[idx] == NULL)
      return 0;
    cur = cur->children[idx];
  }
  return cur->is_terminal != 0u;
}

void trie_insert(trie_node *root, const char *word) {
  if (root == NULL || trie_contains(root, word))
    return;
  trie_node *cur = root;
  cur->subtree_words += 1u;
  for (uint32_t i = 0u; word[i] != '\0'; ++i) {
    uint32_t idx = (uint32_t)(unsigned char)(word[i] - 'a');
    if (idx >= 26u)
      return;
    if (cur->children[idx] == NULL) {
      cur->children[idx] = trie_node_new();
      if (cur->children[idx] == NULL)
        return;
    }
    cur = cur->children[idx];
    cur->subtree_words += 1u;
  }
  cur->is_terminal = 1u;
}

uint32_t trie_count_prefix(const trie_node *root, const char *prefix) {
  if (root == NULL)
    return 0u;
  const trie_node *cur = root;
  for (uint32_t i = 0u; prefix[i] != '\0'; ++i) {
    uint32_t idx = (uint32_t)(unsigned char)(prefix[i] - 'a');
    if (idx >= 26u || cur->children[idx] == NULL)
      return 0u;
    cur = cur->children[idx];
  }
  return cur->subtree_words;
}

void trie_free(trie_node *node) {
  if (node == NULL)
    return;
  for (uint32_t i = 0u; i < 26u; ++i)
    trie_free(node->children[i]);
  free(node);
}

int main(int argc, char **argv) {
  uint32_t seed = (uint32_t)argc;
  if (argv[0][0])
    seed += (uint32_t)(unsigned char)argv[0][0];

  trie_node *root = trie_node_new();
  char buf[6];
  buf[5] = '\0';
  for (uint32_t i = 0u; i < 24u; ++i) {
    for (uint32_t j = 0u; j < 5u; ++j)
      buf[j] = (char)('a' + ((seed + i * 3u + j * 5u) % 6u));
    trie_insert(root, buf);
  }

  char query[3];
  query[0] = (char)('a' + (seed % 6u));
  query[1] = (char)('a' + ((seed + 5u) % 6u));
  query[2] = '\0';

  uint32_t pref = trie_count_prefix(root, query);
  int exact = trie_contains(root, buf);
  uint32_t total = root != NULL ? root->subtree_words : 0u;
  uint32_t result = pref + (uint32_t)exact + total;

  trie_free(root);
  return (int)(result & 0x7fu) + (argv[0][0] == 0);
}
