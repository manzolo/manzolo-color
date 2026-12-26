/* main.c - manzolo-color, a small color picker.
 *
 *   manzolo-color                   the window
 *   manzolo-color --pick            the window, choosing from the screen at once
 *   manzolo-color --print           no window: choose from the screen, write
 *                                   the color on standard output and end
 *   manzolo-color --print --format=rgb
 *
 * With --print the program ends with 0 if a color was taken, 1 if the user
 * gave up, 2 if it could not be done.
 */
#include <gtk/gtk.h>
#include <string.h>
#ifdef G_OS_WIN32
#include <stdio.h>
#include <windows.h>
#endif

#include "color.h"
#include "history.h"
#include "picker.h"
#include "window.h"

#ifndef APP_VERSION
#define APP_VERSION "dev"
#endif

static int         print_status;
static ColorFormat print_format = COLOR_HEX;

static void
printed (const Color *color, const gchar *error, gpointer user_data)
{
  GApplication *app = user_data;

  if (color != NULL)
    {
      gchar   *text = color_format (color, print_format);
      gchar   *path = color_config_file ("recent");
      History *history = history_new (path, 16);

      g_print ("%s\n", text);
      history_add (history, color);
      history_free (history);
      g_free (path);
      g_free (text);
      print_status = 0;
    }
  else if (error != NULL)
    {
      g_printerr ("manzolo-color: %s\n", error);
      print_status = 2;
    }
  else
    print_status = 1;
  g_application_release (app);
}

static int
command_line (GApplication *app, GApplicationCommandLine *line,
              gpointer user_data)
{
  GVariantDict *options = g_application_command_line_get_options_dict (line);
  const gchar  *format = NULL;

  if (g_variant_dict_contains (options, "print"))
    {
      g_variant_dict_lookup (options, "format", "&s", &format);
      if (format != NULL && !color_format_from_id (format, &print_format))
        {
          g_application_command_line_printerr (
              line, "manzolo-color: no format \"%s\" (hex, rgb, hsl, hsv, "
                    "cmyk, decimal, float, code, name)\n",
              format);
          print_status = 2;
          return 2;
        }
      g_application_hold (app);
      picker_pick (printed, app);
      return 0;
    }

  {
    GtkWidget *window = color_window_present (GTK_APPLICATION (app));

    if (g_variant_dict_contains (options, "pick"))
      color_window_pick (window);
  }
  return 0;
}

static gint
local_options (GApplication *app, GVariantDict *options, gpointer user_data)
{
  if (g_variant_dict_contains (options, "version"))
    {
      g_print ("manzolo-color %s\n", APP_VERSION);
      return 0;
    }
  return -1;
}

static void
pick_activated (GSimpleAction *action, GVariant *parameter,
                gpointer user_data)
{
  color_window_pick (color_window_present (user_data));
}

static void
favorite_activated (GSimpleAction *action, GVariant *parameter,
                    gpointer user_data)
{
  color_window_toggle_favorite (color_window_present (user_data));
}

static void
quit_activated (GSimpleAction *action, GVariant *parameter,
                gpointer user_data)
{
  GtkWindow *window = gtk_application_get_active_window (user_data);

  /* Closed as with its own button, so that it saves its settings. */
  if (window != NULL)
    gtk_widget_destroy (GTK_WIDGET (window));
  g_application_quit (user_data);
}

static void
startup (GApplication *app, gpointer user_data)
{
  static const GActionEntry actions[] = {
    { "pick", pick_activated },
    { "favorite", favorite_activated },
    { "quit", quit_activated },
  };
  static const gchar *pick_keys[] = { "<Primary>p", NULL };
  static const gchar *favorite_keys[] = { "<Primary>d", NULL };
  static const gchar *quit_keys[] = { "<Primary>q", NULL };

  g_action_map_add_action_entries (G_ACTION_MAP (app), actions,
                                   G_N_ELEMENTS (actions), app);
  gtk_application_set_accels_for_action (GTK_APPLICATION (app), "app.pick",
                                         pick_keys);
  gtk_application_set_accels_for_action (GTK_APPLICATION (app),
                                         "app.favorite", favorite_keys);
  gtk_application_set_accels_for_action (GTK_APPLICATION (app), "app.quit",
                                         quit_keys);
}

int
main (int argc, char **argv)
{
  static const GOptionEntry entries[] = {
    { "pick", 'p', 0, G_OPTION_ARG_NONE, NULL,
      "Open the window and pick a color from the screen at once", NULL },
    { "print", 0, 0, G_OPTION_ARG_NONE, NULL,
      "Pick a color from the screen, print it and end (no window)", NULL },
    { "format", 'f', 0, G_OPTION_ARG_STRING, NULL,
      "With --print: hex (default), rgb, hsl, hsv, cmyk, decimal, float, "
      "code, name",
      "FORMAT" },
    { "version", 'v', 0, G_OPTION_ARG_NONE, NULL, "Print the version", NULL },
    { NULL }
  };
  GApplicationFlags flags = G_APPLICATION_HANDLES_COMMAND_LINE;
  GtkApplication   *app;
  int               status, i;

#ifdef G_OS_WIN32
  /* A program with a window has no console: --print and --version write on
   * the one they were started from, unless sent to a file or a pipe. */
  if (argc > 1 && GetStdHandle (STD_OUTPUT_HANDLE) == NULL &&
      AttachConsole (ATTACH_PARENT_PROCESS))
    {
      (void) !freopen ("CONOUT$", "w", stdout);
      (void) !freopen ("CONOUT$", "w", stderr);
    }
#endif

  /* A --print is a job of its own: it does not go to the window that may
   * be open, and it has an answer to give to who started it. */
  for (i = 1; i < argc; i++)
    if (g_str_equal (argv[i], "--print"))
      flags |= G_APPLICATION_NON_UNIQUE;

  /* The name the desktop knows the window by: without it, no icon in the
   * bar and no entry in the menu. */
  g_set_prgname (APP_ID);
  app = gtk_application_new (APP_ID, flags);
  g_application_add_main_option_entries (G_APPLICATION (app), entries);
  g_signal_connect (app, "startup", G_CALLBACK (startup), NULL);
  g_signal_connect (app, "handle-local-options", G_CALLBACK (local_options),
                    NULL);
  g_signal_connect (app, "command-line", G_CALLBACK (command_line), NULL);
  status = g_application_run (G_APPLICATION (app), argc, argv);
  g_object_unref (app);
  return status != 0 ? status : print_status;
}
