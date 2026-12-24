#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

// The same red-black rebalancing, reached by recursion and by an explicit path loop.
enum rb_color { RB_RED, RB_BLACK };

struct rb_node {
  int32_t key;
  enum rb_color color;
  struct rb_node *left;
  struct rb_node *right;
};

static struct rb_node *rb_node_new(int32_t key) {
  struct rb_node *n = malloc(sizeof *n);
  if (n == NULL)
    return NULL;
  n->key = key;
  n->color = RB_RED;
  n->left = NULL;
  n->right = NULL;
  return n;
}

static int rb_is_red(const struct rb_node *n) {
  return n != NULL && n->color == RB_RED;
}

static struct rb_node *rb_balance(struct rb_node *g) {
  struct rb_node *p;
  struct rb_node *c;
  if (g->color != RB_BLACK)
    return g;
  if (rb_is_red(g->left) && rb_is_red(g->left->left)) {
    p = g->left;
    g->left = p->right;
    p->right = g;
    p->left->color = RB_BLACK;
    p->color = RB_RED;
    g->color = RB_BLACK;
    return p;
  }
  if (rb_is_red(g->left) && rb_is_red(g->left->right)) {
    p = g->left;
    c = p->right;
    p->right = c->left;
    g->left = c->right;
    c->left = p;
    c->right = g;
    c->color = RB_RED;
    p->color = RB_BLACK;
    g->color = RB_BLACK;
    return c;
  }
  if (rb_is_red(g->right) && rb_is_red(g->right->right)) {
    p = g->right;
    g->right = p->left;
    p->left = g;
    p->right->color = RB_BLACK;
    p->color = RB_RED;
    g->color = RB_BLACK;
    return p;
  }
  if (rb_is_red(g->right) && rb_is_red(g->right->left)) {
    p = g->right;
    c = p->left;
    p->left = c->right;
    g->right = c->left;
    c->left = g;
    c->right = p;
    c->color = RB_RED;
    p->color = RB_BLACK;
    g->color = RB_BLACK;
    return c;
  }
  return g;
}

static struct rb_node *rb_insert_descend(struct rb_node *n, int32_t key) {
  struct rb_node *child;
  if (n == NULL)
    return rb_node_new(key);
  if (key == n->key)
    return n;
  if (key < n->key) {
    child = rb_insert_descend(n->left, key);
    if (child == NULL)
      return NULL;
    n->left = child;
  } else {
    child = rb_insert_descend(n->right, key);
    if (child == NULL)
      return NULL;
    n->right = child;
  }
  return rb_balance(n);
}

struct rb_node *rb_insert_recursive(struct rb_node *root, int32_t key) {
  struct rb_node *next = rb_insert_descend(root, key);
  if (next != NULL)
    next->color = RB_BLACK;
  return next;
}

// Path length is bounded by the node count; 64 covers the keys main inserts.
struct rb_node *rb_insert_iterative(struct rb_node *root, int32_t key) {
  struct rb_node *path[64];
  size_t depth = 0;
  struct rb_node *cur = root;
  struct rb_node *sub;
  struct rb_node *parent;
  while (cur != NULL && cur->key != key) {
    path[depth++] = cur;
    cur = key < cur->key ? cur->left : cur->right;
  }
  if (cur != NULL)
    return root;
  sub = rb_node_new(key);
  if (sub == NULL)
    return NULL;
  while (depth > 0) {
    parent = path[--depth];
    if (key < parent->key)
      parent->left = sub;
    else
      parent->right = sub;
    sub = rb_balance(parent);
  }
  sub->color = RB_BLACK;
  return sub;
}

static const struct rb_node *rb_find_recursive(const struct rb_node *n, int32_t key) {
  if (n == NULL || n->key == key)
    return n;
  if (key < n->key)
    return rb_find_recursive(n->left, key);
  return rb_find_recursive(n->right, key);
}

static const struct rb_node *rb_find_iterative(const struct rb_node *n, int32_t key) {
  while (n != NULL && n->key != key)
    n = key < n->key ? n->left : n->right;
  return n;
}

static int32_t rb_black_height(const struct rb_node *n) {
  int32_t lh;
  int32_t rh;
  if (n == NULL)
    return 1;
  if (n->color == RB_RED && (rb_is_red(n->left) || rb_is_red(n->right)))
    return -1;
  lh = rb_black_height(n->left);
  rh = rb_black_height(n->right);
  if (lh < 0 || rh < 0 || lh != rh)
    return -1;
  return lh + (n->color == RB_BLACK ? 1 : 0);
}

static void rb_free_tree(struct rb_node *n) {
  if (n == NULL)
    return;
  rb_free_tree(n->left);
  rb_free_tree(n->right);
  free(n);
}

int main(int argc, char **argv) {
  unsigned base = (unsigned)argc;
  struct rb_node *rec_root = NULL;
  struct rb_node *it_root = NULL;
  const struct rb_node *hit_rec;
  const struct rb_node *hit_it;
  int32_t probe;
  int32_t black_rec;
  int32_t black_it;
  int result;
  size_t i;

  if (argv[0][0])
    base += (unsigned char)argv[0][0];

  for (i = 0; i < 48; ++i) {
    int32_t key = (int32_t)(((unsigned)i * 37u + base) % 61u);
    struct rb_node *next = rb_insert_recursive(rec_root, key);
    if (next == NULL)
      break;
    rec_root = next;
    next = rb_insert_iterative(it_root, key);
    if (next == NULL)
      break;
    it_root = next;
  }

  probe = (int32_t)(base % 61u);
  hit_rec = rb_find_recursive(rec_root, probe);
  hit_it = rb_find_iterative(it_root, probe + 1);
  black_rec = rb_black_height(rec_root);
  black_it = rb_black_height(it_root);

  result = (hit_rec != NULL ? hit_rec->key : 0) +
           (hit_it != NULL ? hit_it->key : 0);
  result += (black_rec > 0) + (black_it > 0) + (argv[0][0] == 0);

  rb_free_tree(rec_root);
  rb_free_tree(it_root);
  return result & 0x7f;
}