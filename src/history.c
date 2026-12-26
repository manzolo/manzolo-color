/* history.c - the colors used last, newest first, kept in a file: one
 * "#RRGGBB" (or "#RRGGBBAA") per line. */
#include "history.h"

#include <glib/gstdio.h>
#include <string.h>

struct _History
{
  gchar     *path;
  guint      max;
  GPtrArray *colors;  /* of gchar *, as written in the file */
};

History *
history_new (const gchar *path, guint max)
{
  History *history = g_new0 (History, 1);
  gchar   *text;

  history->path = g_strdup (path);
  history->max = MAX (max, 1);
  history->colors = g_ptr_array_new_with_free_func (g_free);
  if (g_file_get_contents (path, &text, NULL, NULL))
    {
      gchar **lines = g_strsplit (text, "\n", -1);
      guint   i;

      for (i = 0; lines[i] != NULL && history->colors->len < history->max;
           i++)
        {
          Color color;

          /* A line that is not a color, or a color twice: left out. */
          if (color_parse (lines[i], &color))
            {
              gchar   *hex = color_format (&color, COLOR_HEX);
              gboolean known = g_ptr_array_find_with_equal_func (
                  history->colors, hex, g_str_equal, NULL);

              if (known)
                g_free (hex);
              else
                g_ptr_array_add (history->colors, hex);
            }
        }
      g_strfreev (lines);
      g_free (text);
    }
  return history;
}

void
history_free (History *history)
{
  if (history == NULL)
    return;
  g_ptr_array_unref (history->colors);
  g_free (history->path);
  g_free (history);
}

static gboolean
history_save (History *history)
{
  GString *text = g_string_new (NULL);
  gchar   *folder = g_path_get_dirname (history->path);
  gboolean ok;
  guint    i;

  for (i = 0; i < history->colors->len; i++)
    g_string_append_printf (text, "%s\n",
                            (gchar *) history->colors->pdata[i]);
  g_mkdir_with_parents (folder, 0700);
  ok = g_file_set_contents (history->path, text->str, text->len, NULL);
  g_free (folder);
  g_string_free (text, TRUE);
  return ok;
}

gboolean
history_add (History *history, const Color *color)
{
  gchar *hex = color_format (color, COLOR_HEX);
  guint  at;

  if (g_ptr_array_find_with_equal_func (history->colors, hex, g_str_equal,
                                        &at))
    g_ptr_array_remove_index (history->colors, at);
  g_ptr_array_insert (history->colors, 0, hex);
  if (history->colors->len > history->max)
    g_ptr_array_set_size (history->colors, history->max);
  return history_save (history);
}

static gboolean
history_find (const History *history, const Color *color, guint *at)
{
  gchar   *hex = color_format (color, COLOR_HEX);
  gboolean found = g_ptr_array_find_with_equal_func (history->colors, hex,
                                                     g_str_equal, at);

  g_free (hex);
  return found;
}

gboolean
history_contains (const History *history, const Color *color)
{
  return history_find (history, color, NULL);
}

gboolean
history_remove (History *history, const Color *color)
{
  guint at;

  if (!history_find (history, color, &at))
    return TRUE;
  g_ptr_array_remove_index (history->colors, at);
  return history_save (history);
}

gboolean
history_is_full (const History *history)
{
  return history->colors->len >= history->max;
}

gboolean
history_clear (History *history)
{
  g_ptr_array_set_size (history->colors, 0);
  return history_save (history);
}

guint
history_length (const History *history)
{
  return history->colors->len;
}

gboolean
history_get (const History *history, guint i, Color *color)
{
  if (i >= history->colors->len)
    return FALSE;
  return color_parse (history->colors->pdata[i], color);
}
