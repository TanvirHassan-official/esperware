#include <glib.h>

static gint compare_ints(gconstpointer left, gconstpointer right) {
  gint a = *(const gint *)left;
  gint b = *(const gint *)right;
  return (a > b) - (a < b);
}

int main(int argc, char **argv) {
  GArray *values = g_array_new(FALSE, FALSE, sizeof(gint));
  GHashTable *words =
      g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);

  for (int i = 1; i < argc; ++i) {
    gint64 parsed = g_ascii_strtoll(argv[i], NULL, 10);
    gint value = (gint)((guint64)parsed & G_MAXINT);
    g_array_append_val(values, value);
    g_hash_table_add(words, g_strdup(argv[i]));
  }

  g_array_sort(values, compare_ints);
  guint64 total = 0;
  for (guint i = 0; i < values->len; ++i)
    total += g_array_index(values, gint, i);

  GHashTableIter iter;
  gpointer key;
  guint unique_words = 0;
  g_hash_table_iter_init(&iter, words);
  while (g_hash_table_iter_next(&iter, &key, NULL))
    ++unique_words;
  g_hash_table_unref(words);
  g_array_unref(values);
  return (int)((total + unique_words) & 0x7f);
}
