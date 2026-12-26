/* test-history.c - the colors used last: order, no repeats, the file. */
#include <glib/gstdio.h>

#include "history.h"

static gchar *folder;

static void
add (History *history, const gchar *text)
{
  Color color;

  g_assert_true (color_parse (text, &color));
  g_assert_true (history_add (history, &color));
}

static void
check (const History *history, guint i, const gchar *expected)
{
  Color  color;
  gchar *hex;

  g_assert_true (history_get (history, i, &color));
  hex = color_format (&color, COLOR_HEX);
  g_assert_cmpstr (hex, ==, expected);
  g_free (hex);
}

static void
test_order (void)
{
  gchar   *path = g_build_filename (folder, "deeper", "recent", NULL);
  History *history = history_new (path, 3);
  gchar   *text;
  Color    color;

  g_assert_cmpuint (history_length (history), ==, 0);
  g_assert_false (history_get (history, 0, &color));
  add (history, "red");
  add (history, "lime");
  add (history, "blue");
  check (history, 0, "#0000FF");
  check (history, 2, "#FF0000");

  /* One already there comes first and is not repeated. */
  add (history, "#ff0000");
  g_assert_cmpuint (history_length (history), ==, 3);
  check (history, 0, "#FF0000");
  check (history, 1, "#0000FF");
  check (history, 2, "#00FF00");

  /* With room to spare too: the list does not grow by a color it has. */
  {
    gchar   *roomy_path = g_build_filename (folder, "roomy", NULL);
    History *roomy = history_new (roomy_path, 8);

    add (roomy, "red");
    add (roomy, "lime");
    add (roomy, "RED");
    add (roomy, "rgb(255, 0, 0)");
    g_assert_cmpuint (history_length (roomy), ==, 2);
    check (roomy, 0, "#FF0000");
    check (roomy, 1, "#00FF00");
    history_free (roomy);
    g_free (roomy_path);
  }

  /* A fourth pushes the oldest out. */
  add (history, "rgba(1, 2, 3, 0.5)");
  g_assert_cmpuint (history_length (history), ==, 3);
  check (history, 0, "#01020380");
  check (history, 2, "#0000FF");
  g_assert_false (history_get (history, 3, &color));
  history_free (history);

  /* The file is what the next start reads. */
  g_assert_true (g_file_get_contents (path, &text, NULL, NULL));
  g_assert_cmpstr (text, ==, "#01020380\n#FF0000\n#0000FF\n");
  g_free (text);
  history = history_new (path, 3);
  g_assert_cmpuint (history_length (history), ==, 3);
  check (history, 1, "#FF0000");
  g_assert_true (history_clear (history));
  g_assert_cmpuint (history_length (history), ==, 0);
  history_free (history);
  g_assert_true (g_file_get_contents (path, &text, NULL, NULL));
  g_assert_cmpstr (text, ==, "");
  g_free (text);
  g_free (path);
}

/* A file written by hand, or damaged: what is a color is kept. */
static void
test_damaged (void)
{
  gchar   *path = g_build_filename (folder, "damaged", NULL);
  History *history;

  g_assert_true (g_file_set_contents (
      path, "#FF0000\nnot a color\n\n#ff0000\ntomato\n#00FF00\n#0000FF\n", -1,
      NULL));
  history = history_new (path, 3);
  g_assert_cmpuint (history_length (history), ==, 3);
  check (history, 0, "#FF0000");
  check (history, 1, "#FF6347");
  check (history, 2, "#00FF00");
  history_free (history);
  g_free (path);
}

/* Where nothing can be written, adding says so and keeps the color. */
static void
test_unwritable (void)
{
  gchar   *file = g_build_filename (folder, "a-file", NULL);
  gchar   *path = g_build_filename (file, "recent", NULL);
  History *history;
  Color    color;

  g_assert_true (g_file_set_contents (file, "x", -1, NULL));
  history = history_new (path, 3);
  g_assert_true (color_parse ("red", &color));
  g_assert_false (history_add (history, &color));
  check (history, 0, "#FF0000");
  history_free (history);
  g_free (path);
  g_free (file);
}

/* What the favorites need: is it there, take it out, is there room. */
static void
test_remove (void)
{
  gchar   *path = g_build_filename (folder, "removing", NULL);
  History *history = history_new (path, 3);
  gchar   *text;
  Color    red, lime, blue;

  g_assert_true (color_parse ("red", &red) && color_parse ("lime", &lime) &&
                 color_parse ("blue", &blue));
  add (history, "red");
  add (history, "lime");
  g_assert_false (history_is_full (history));
  add (history, "blue");
  g_assert_true (history_is_full (history));
  g_assert_true (history_contains (history, &lime));
  g_assert_true (history_remove (history, &lime));
  g_assert_false (history_contains (history, &lime));
  g_assert_false (history_is_full (history));
  /* One that is not there: nothing happens. */
  g_assert_true (history_remove (history, &lime));
  check (history, 0, "#0000FF");
  check (history, 1, "#FF0000");
  /* The same color, half transparent, is another color. */
  red.a = 0.5;
  g_assert_false (history_contains (history, &red));
  history_free (history);
  g_assert_true (g_file_get_contents (path, &text, NULL, NULL));
  g_assert_cmpstr (text, ==, "#0000FF\n#FF0000\n");
  g_free (text);
  g_free (path);
}

int
main (int argc, char **argv)
{
  int status;

  g_test_init (&argc, &argv, NULL);
  folder = g_dir_make_tmp ("manzolo-color-XXXXXX", NULL);
  g_test_add_func ("/history/order", test_order);
  g_test_add_func ("/history/remove", test_remove);
  g_test_add_func ("/history/damaged", test_damaged);
  g_test_add_func ("/history/unwritable", test_unwritable);
  status = g_test_run ();
  {
    gchar *command = g_strdup_printf ("rm -rf '%s'", folder);

    if (system (command) != 0)
      g_printerr ("could not remove %s\n", folder);
    g_free (command);
  }
  return status;
}
