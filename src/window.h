/* window.h - the window: the color, its formats, the colors used last. */
#ifndef WINDOW_H
#define WINDOW_H

#include <gtk/gtk.h>

/* The program has one window: made at the first call, shown at each. */
GtkWidget *color_window_present (GtkApplication *app);

/* Starts choosing a color from the screen, as the button does. */
void color_window_pick (GtkWidget *window);

/* Puts the color shown among the favorites, or takes it out of them. */
void color_window_toggle_favorite (GtkWidget *window);

/* Where the program keeps its files: the colors used last ("recent"), the
 * favorites ("favorites") and the settings ("settings.ini"). To be freed. */
gchar *color_config_file (const gchar *name);

#endif
