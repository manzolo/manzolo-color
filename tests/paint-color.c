/* paint-color.c - a rectangle of the screen in two known colors, the left
 * half in one and the right half in the other: something sure to pick.
 *
 *   paint-color X Y WIDTH HEIGHT LEFT RIGHT     (colors as #rrggbb)
 */
#include <gtk/gtk.h>
#include <stdlib.h>

static GdkRGBA left, right;

static gboolean
draw (GtkWidget *area, cairo_t *cr, gpointer user_data)
{
  gint width = gtk_widget_get_allocated_width (area);
  gint height = gtk_widget_get_allocated_height (area);

  cairo_set_antialias (cr, CAIRO_ANTIALIAS_NONE);
  gdk_cairo_set_source_rgba (cr, &left);
  cairo_rectangle (cr, 0, 0, width / 2, height);
  cairo_fill (cr);
  gdk_cairo_set_source_rgba (cr, &right);
  cairo_rectangle (cr, width / 2, 0, width - width / 2, height);
  cairo_fill (cr);
  return TRUE;
}

int
main (int argc, char **argv)
{
  GtkWidget *window, *area;

  gtk_init (&argc, &argv);
  if (argc != 7 || !gdk_rgba_parse (&left, argv[5]) ||
      !gdk_rgba_parse (&right, argv[6]))
    return 2;
  window = gtk_window_new (GTK_WINDOW_POPUP);
  area = gtk_drawing_area_new ();
  gtk_widget_set_size_request (area, atoi (argv[3]), atoi (argv[4]));
  g_signal_connect (area, "draw", G_CALLBACK (draw), NULL);
  gtk_container_add (GTK_CONTAINER (window), area);
  gtk_window_move (GTK_WINDOW (window), atoi (argv[1]), atoi (argv[2]));
  gtk_widget_show_all (window);
  gtk_main ();
  return 0;
}
