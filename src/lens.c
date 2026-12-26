/* lens.c - the pixels around the pointer, enlarged. */
#include "lens.h"

void
lens_color (Pixel *cells, Color *color)
{
  const guint8 *centre = cells[(LENS_CELLS / 2) * LENS_CELLS +
                               LENS_CELLS / 2];

  color_from_bytes (color, centre[0], centre[1], centre[2]);
}

static gboolean
lens_draw (GtkWidget *area, cairo_t *cr, gpointer user_data)
{
  Pixel   *cells = user_data;
  Color    color;
  gchar   *hex;
  gint     i, j, size = LENS_CELLS * LENS_ZOOM, half = LENS_CELLS / 2;
  cairo_text_extents_t extents;

  for (j = 0; j < LENS_CELLS; j++)
    for (i = 0; i < LENS_CELLS; i++)
      {
        const guint8 *c = cells[j * LENS_CELLS + i];

        cairo_set_source_rgb (cr, c[0] / 255.0, c[1] / 255.0, c[2] / 255.0);
        cairo_rectangle (cr, i * LENS_ZOOM, j * LENS_ZOOM, LENS_ZOOM,
                         LENS_ZOOM);
        cairo_fill (cr);
      }

  /* The pixel that would be taken: a frame seen on any color. */
  cairo_set_line_width (cr, 1.0);
  cairo_set_source_rgb (cr, 0, 0, 0);
  cairo_rectangle (cr, half * LENS_ZOOM - 0.5, half * LENS_ZOOM - 0.5,
                   LENS_ZOOM + 1, LENS_ZOOM + 1);
  cairo_stroke (cr);
  cairo_set_source_rgb (cr, 1, 1, 1);
  cairo_rectangle (cr, half * LENS_ZOOM - 1.5, half * LENS_ZOOM - 1.5,
                   LENS_ZOOM + 3, LENS_ZOOM + 3);
  cairo_stroke (cr);

  lens_color (cells, &color);
  hex = color_format (&color, COLOR_HEX);
  cairo_set_source_rgb (cr, color.r, color.g, color.b);
  cairo_rectangle (cr, 0, size, size, LENS_LABEL);
  cairo_fill (cr);
  if (color_is_light (&color))
    cairo_set_source_rgb (cr, 0, 0, 0);
  else
    cairo_set_source_rgb (cr, 1, 1, 1);
  cairo_select_font_face (cr, "monospace", CAIRO_FONT_SLANT_NORMAL,
                          CAIRO_FONT_WEIGHT_BOLD);
  cairo_set_font_size (cr, 13);
  cairo_text_extents (cr, hex, &extents);
  cairo_move_to (cr, (size - extents.width) / 2 - extents.x_bearing,
                 size + (LENS_LABEL - extents.height) / 2 -
                     extents.y_bearing);
  cairo_show_text (cr, hex);
  g_free (hex);

  cairo_set_source_rgb (cr, 0.15, 0.15, 0.15);
  cairo_rectangle (cr, 0.5, 0.5, size - 1, size + LENS_LABEL - 1);
  cairo_stroke (cr);
  return TRUE;
}

GtkWidget *
lens_new (Pixel *cells, GtkWidget **area)
{
  GtkWidget *lens = gtk_window_new (GTK_WINDOW_POPUP);
  gint       size = LENS_CELLS * LENS_ZOOM;

  gtk_window_set_type_hint (GTK_WINDOW (lens), GDK_WINDOW_TYPE_HINT_TOOLTIP);
  *area = gtk_drawing_area_new ();
  gtk_widget_set_size_request (*area, size, size + LENS_LABEL);
  g_signal_connect (*area, "draw", G_CALLBACK (lens_draw), cells);
  gtk_container_add (GTK_CONTAINER (lens), *area);
  return lens;
}
