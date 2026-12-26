/* find-color.c - where a color is on the screen: prints "X Y", the middle of
 * the first 10x10 square all of that color; ends with 1 if there is none.
 *
 *   find-color '#rrggbb'
 */
#include <gtk/gtk.h>

int
main (int argc, char **argv)
{
  GdkRGBA       want;
  GdkPixbuf    *shot;
  GdkWindow    *root;
  const guint8 *pixels;
  gint          x, y, i, j, stride, channels, r, g, b;

  gtk_init (&argc, &argv);
  if (argc != 2 || !gdk_rgba_parse (&want, argv[1]))
    return 2;
  r = (gint) (want.red * 255 + 0.5);
  g = (gint) (want.green * 255 + 0.5);
  b = (gint) (want.blue * 255 + 0.5);
  root = gdk_get_default_root_window ();
  shot = gdk_pixbuf_get_from_window (root, 0, 0, gdk_window_get_width (root),
                                     gdk_window_get_height (root));
  if (shot == NULL)
    return 2;
  pixels = gdk_pixbuf_read_pixels (shot);
  stride = gdk_pixbuf_get_rowstride (shot);
  channels = gdk_pixbuf_get_n_channels (shot);
  for (y = 0; y + 10 <= gdk_pixbuf_get_height (shot); y++)
    for (x = 0; x + 10 <= gdk_pixbuf_get_width (shot); x++)
      {
        gboolean all = TRUE;

        for (j = 0; j < 10 && all; j++)
          for (i = 0; i < 10 && all; i++)
            {
              const guint8 *p = pixels + (y + j) * stride + (x + i) * channels;

              all = p[0] == r && p[1] == g && p[2] == b;
            }
        if (all)
          {
            g_print ("%d %d\n", x + 5, y + 5);
            return 0;
          }
      }
  return 1;
}
