/* window.c - the window: the color, its formats, the colors used last. */
#include "window.h"

#include <math.h>
#include <string.h>

#include "color.h"
#include "history.h"
#include "picker.h"

#define RECENT_MAX 16
#define FAVORITES_MAX 200
#define STRIP_ROW 11          /* as many as fit across the window */
#define FAVORITES_HEIGHT 92   /* then they scroll */
#define PLANE_HEIGHT 170
#define HUE_HEIGHT 18

typedef struct
{
  GtkWidget *window;
  GtkWidget *plane;      /* saturation across, brightness up */
  GtkWidget *hue;
  GtkWidget *opacity;
  GtkWidget *swatch;
  GtkWidget *entry;
  GtkWidget *pick;
  GtkWidget *status;
  GtkWidget *value[COLOR_N_FORMATS];
  GtkWidget *label[COLOR_N_FORMATS];
  GtkWidget *recent;
  GtkWidget *favorites_box;
  GtkWidget *star;

  /* The color, as the window handles it: a grey keeps its hue. */
  gdouble h, s, v, a;

  cairo_surface_t *plane_picture;   /* of plane_hue, to draw it once */
  gdouble          plane_hue;

  History    *history;
  History    *favorites;
  ColorFormat preferred;            /* the format copied last */
  gboolean    setting;              /* the program moves the slider */
  guint       status_timer;
} ColorWindow;

gchar *
color_config_file (const gchar *name)
{
  return g_build_filename (g_get_user_config_dir (), "manzolo-color", name,
                           NULL);
}

static void
get_color (ColorWindow *w, Color *color)
{
  color_from_hsv (color, w->h, w->s, w->v);
  color->a = w->a;
}

/* ---- settings ----------------------------------------------------------- */

static void
settings_load (ColorWindow *w)
{
  GKeyFile *file = g_key_file_new ();
  gchar    *path = color_config_file ("settings.ini");
  Color     color = { 0.227, 0.482, 0.835, 1.0 };

  w->preferred = COLOR_HEX;
  if (g_key_file_load_from_file (file, path, G_KEY_FILE_NONE, NULL))
    {
      gchar *last = g_key_file_get_string (file, "color", "last", NULL);
      gchar *format = g_key_file_get_string (file, "color", "format", NULL);

      color_parse (last, &color);
      color_format_from_id (format, &w->preferred);
      g_free (last);
      g_free (format);
    }
  color_to_hsv (&color, &w->h, &w->s, &w->v);
  w->a = color.a;
  g_free (path);
  g_key_file_free (file);
}

static void
settings_save (ColorWindow *w)
{
  GKeyFile *file = g_key_file_new ();
  gchar    *path = color_config_file ("settings.ini");
  gchar    *folder = g_path_get_dirname (path);
  gchar    *hex;
  Color     color;

  get_color (w, &color);
  hex = color_format (&color, COLOR_HEX);
  g_key_file_set_string (file, "color", "last", hex);
  g_key_file_set_string (file, "color", "format",
                         color_format_id (w->preferred));
  g_mkdir_with_parents (folder, 0700);
  g_key_file_save_to_file (file, path, NULL);
  g_free (hex);
  g_free (folder);
  g_free (path);
  g_key_file_free (file);
}

/* ---- the line at the bottom --------------------------------------------- */

static gboolean
status_clear (gpointer user_data)
{
  ColorWindow *w = user_data;

  gtk_label_set_text (GTK_LABEL (w->status), "");
  w->status_timer = 0;
  return G_SOURCE_REMOVE;
}

static void
status_say (ColorWindow *w, const gchar *text)
{
  gtk_label_set_text (GTK_LABEL (w->status), text);
  if (w->status_timer != 0)
    g_source_remove (w->status_timer);
  w->status_timer = g_timeout_add_seconds (6, status_clear, w);
}

/* ---- showing the color -------------------------------------------------- */

static void recent_refresh (ColorWindow *w);

/* The star is full when the color shown is a favorite. */
static void
star_refresh (ColorWindow *w)
{
  Color    color;
  gboolean kept;

  get_color (w, &color);
  kept = history_contains (w->favorites, &color);
  gtk_image_set_from_icon_name (
      GTK_IMAGE (gtk_button_get_image (GTK_BUTTON (w->star))),
      kept ? "starred-symbolic" : "non-starred-symbolic",
      GTK_ICON_SIZE_BUTTON);
  gtk_widget_set_tooltip_text (w->star,
                               kept ? "Remove from the favorites (Ctrl+D)"
                                    : "Add to the favorites (Ctrl+D)");
}

/* The color changed: every part of the window that shows it follows. */
static void
refresh (ColorWindow *w)
{
  Color    color;
  gboolean exact;
  guint    i;

  get_color (w, &color);
  for (i = 0; i < COLOR_N_FORMATS; i++)
    {
      gchar *text = color_format (&color, i);

      gtk_label_set_text (GTK_LABEL (w->value[i]), text);
      g_free (text);
    }
  color_nearest_name (&color, &exact);
  gtk_label_set_text (GTK_LABEL (w->label[COLOR_NAME]),
                      exact ? "CSS name" : "Nearest name");

  w->setting = TRUE;
  gtk_range_set_value (GTK_RANGE (w->opacity), w->a * 100.0);
  w->setting = FALSE;
  gtk_widget_queue_draw (w->plane);
  gtk_widget_queue_draw (w->hue);
  gtk_widget_queue_draw (w->swatch);
  star_refresh (w);
}

static void
set_color (ColorWindow *w, const Color *color)
{
  gdouble h, s, v;

  color_to_hsv (color, &h, &s, &v);
  /* A grey has no hue, black no saturation: what was there stays. */
  if (s > 0.0 && v > 0.0)
    w->h = h;
  if (v > 0.0)
    w->s = s;
  w->v = v;
  w->a = CLAMP (color->a, 0.0, 1.0);
  refresh (w);
}

/* A color that was used: it goes among the last ones. */
static void
remember (ColorWindow *w)
{
  Color color;

  get_color (w, &color);
  if (!history_add (w->history, &color))
    g_warning ("could not write the colors used last");
  recent_refresh (w);
}

static void
copy_format (ColorWindow *w, ColorFormat format, const gchar *before)
{
  Color  color;
  gchar *text, *said;
  GtkClipboard *clipboard = gtk_clipboard_get (GDK_SELECTION_CLIPBOARD);

  get_color (w, &color);
  text = color_format (&color, format);
  gtk_clipboard_set_text (clipboard, text, -1);
  gtk_clipboard_store (clipboard);
  said = g_strdup_printf ("%s%s copied", before, text);
  status_say (w, said);
  g_free (said);
  g_free (text);
}

/* ---- the plane of saturation and brightness ----------------------------- */

static void
plane_picture (ColorWindow *w, gint width, gint height)
{
  guchar *data;
  gint    stride, x, y;

  if (w->plane_picture != NULL && w->plane_hue == w->h &&
      cairo_image_surface_get_width (w->plane_picture) == width &&
      cairo_image_surface_get_height (w->plane_picture) == height)
    return;
  g_clear_pointer (&w->plane_picture, cairo_surface_destroy);
  w->plane_picture = cairo_image_surface_create (CAIRO_FORMAT_RGB24, width,
                                                 height);
  w->plane_hue = w->h;
  data = cairo_image_surface_get_data (w->plane_picture);
  stride = cairo_image_surface_get_stride (w->plane_picture);
  for (y = 0; y < height; y++)
    {
      guint32 *row = (guint32 *) (data + y * stride);
      gdouble  v = height > 1 ? 1.0 - (gdouble) y / (height - 1) : 1.0;

      for (x = 0; x < width; x++)
        {
          Color  c;
          guint8 rgb[3];

          color_from_hsv (&c, w->h, width > 1 ? (gdouble) x / (width - 1) : 0,
                          v);
          color_to_bytes (&c, rgb);
          row[x] = (rgb[0] << 16) | (rgb[1] << 8) | rgb[2];
        }
    }
  cairo_surface_mark_dirty (w->plane_picture);
}

/* A ring seen on any color: white inside black. */
static void
draw_ring (cairo_t *cr, gdouble x, gdouble y)
{
  cairo_set_line_width (cr, 1.0);
  cairo_set_source_rgb (cr, 0, 0, 0);
  cairo_arc (cr, x, y, 7.0, 0, 2 * G_PI);
  cairo_stroke (cr);
  cairo_set_line_width (cr, 2.0);
  cairo_set_source_rgb (cr, 1, 1, 1);
  cairo_arc (cr, x, y, 5.5, 0, 2 * G_PI);
  cairo_stroke (cr);
}

static gboolean
plane_draw (GtkWidget *area, cairo_t *cr, gpointer user_data)
{
  ColorWindow *w = user_data;
  gint         width = gtk_widget_get_allocated_width (area);
  gint         height = gtk_widget_get_allocated_height (area);

  plane_picture (w, width, height);
  cairo_set_source_surface (cr, w->plane_picture, 0, 0);
  cairo_paint (cr);
  draw_ring (cr, w->s * (width - 1), (1.0 - w->v) * (height - 1));
  return TRUE;
}

static void
plane_point (ColorWindow *w, gdouble x, gdouble y)
{
  gint width = gtk_widget_get_allocated_width (w->plane);
  gint height = gtk_widget_get_allocated_height (w->plane);

  w->s = width > 1 ? CLAMP (x / (width - 1), 0.0, 1.0) : 0.0;
  w->v = height > 1 ? CLAMP (1.0 - y / (height - 1), 0.0, 1.0) : 1.0;
  refresh (w);
}

static gboolean
plane_press (GtkWidget *area, GdkEventButton *event, gpointer user_data)
{
  if (event->button == GDK_BUTTON_PRIMARY)
    plane_point (user_data, event->x, event->y);
  return TRUE;
}

static gboolean
plane_motion (GtkWidget *area, GdkEventMotion *event, gpointer user_data)
{
  if (event->state & GDK_BUTTON1_MASK)
    plane_point (user_data, event->x, event->y);
  return TRUE;
}

/* ---- the bar of hues ---------------------------------------------------- */

static gboolean
hue_draw (GtkWidget *area, cairo_t *cr, gpointer user_data)
{
  ColorWindow     *w = user_data;
  gint             width = gtk_widget_get_allocated_width (area);
  gint             height = gtk_widget_get_allocated_height (area);
  cairo_pattern_t *rainbow = cairo_pattern_create_linear (0, 0, width, 0);
  gdouble          x = w->h / 360.0 * (width - 1);
  gint             i;

  for (i = 0; i <= 6; i++)
    {
      Color c;

      color_from_hsv (&c, i * 60.0, 1.0, 1.0);
      cairo_pattern_add_color_stop_rgb (rainbow, i / 6.0, c.r, c.g, c.b);
    }
  cairo_set_source (cr, rainbow);
  cairo_paint (cr);
  cairo_pattern_destroy (rainbow);

  cairo_set_line_width (cr, 1.0);
  cairo_set_source_rgb (cr, 0, 0, 0);
  cairo_rectangle (cr, floor (x) - 2.5, 0.5, 6, height - 1);
  cairo_stroke (cr);
  cairo_set_source_rgb (cr, 1, 1, 1);
  cairo_rectangle (cr, floor (x) - 1.5, 1.5, 4, height - 3);
  cairo_stroke (cr);
  return TRUE;
}

static void
hue_point (ColorWindow *w, gdouble x)
{
  gint width = gtk_widget_get_allocated_width (w->hue);

  /* Not quite 360: that would be red again, at the wrong end of the bar. */
  w->h = width > 1 ? CLAMP (x / (width - 1), 0.0, 1.0) * 359.999 : 0.0;
  refresh (w);
}

static gboolean
hue_press (GtkWidget *area, GdkEventButton *event, gpointer user_data)
{
  if (event->button == GDK_BUTTON_PRIMARY)
    hue_point (user_data, event->x);
  return TRUE;
}

static gboolean
hue_motion (GtkWidget *area, GdkEventMotion *event, gpointer user_data)
{
  if (event->state & GDK_BUTTON1_MASK)
    hue_point (user_data, event->x);
  return TRUE;
}

static void
opacity_changed (GtkRange *range, gpointer user_data)
{
  ColorWindow *w = user_data;

  if (w->setting)
    return;
  w->a = gtk_range_get_value (range) / 100.0;
  refresh (w);
}

/* ---- swatches ----------------------------------------------------------- */

/* The squares that show through a color that is not opaque. */
static void
draw_checks (cairo_t *cr, gint width, gint height)
{
  gint x, y, size = 6;

  cairo_set_source_rgb (cr, 1, 1, 1);
  cairo_paint (cr);
  cairo_set_source_rgb (cr, 0.78, 0.78, 0.78);
  for (y = 0; y * size < height; y++)
    for (x = y % 2; x * size < width; x += 2)
      cairo_rectangle (cr, x * size, y * size, size, size);
  cairo_fill (cr);
}

static void
draw_color (cairo_t *cr, const Color *color, gint width, gint height)
{
  if (color->a < 1.0)
    draw_checks (cr, width, height);
  cairo_set_source_rgba (cr, color->r, color->g, color->b, color->a);
  cairo_paint (cr);
  cairo_set_line_width (cr, 1.0);
  cairo_set_source_rgba (cr, 0, 0, 0, 0.25);
  cairo_rectangle (cr, 0.5, 0.5, width - 1, height - 1);
  cairo_stroke (cr);
}

static gboolean
swatch_draw (GtkWidget *area, cairo_t *cr, gpointer user_data)
{
  Color color;

  get_color (user_data, &color);
  draw_color (cr, &color, gtk_widget_get_allocated_width (area),
              gtk_widget_get_allocated_height (area));
  return TRUE;
}

static gboolean
recent_draw (GtkWidget *area, cairo_t *cr, gpointer user_data)
{
  Color *color = g_object_get_data (G_OBJECT (area), "color");

  draw_color (cr, color, gtk_widget_get_allocated_width (area),
              gtk_widget_get_allocated_height (area));
  return TRUE;
}

static void
recent_clicked (GtkButton *button, gpointer user_data)
{
  set_color (user_data, g_object_get_data (G_OBJECT (button), "color"));
}

static void favorite_remove (ColorWindow *w, const Color *color);

/* The right button on a favorite takes it out. */
static gboolean
favorite_press (GtkWidget *button, GdkEventButton *event, gpointer user_data)
{
  Color color;

  if (event->button != GDK_BUTTON_SECONDARY)
    return FALSE;
  /* A copy: the button, and its color, go away with the favorite. */
  color = *(Color *) g_object_get_data (G_OBJECT (button), "color");
  favorite_remove (user_data, &color);
  return TRUE;
}

/* Fills `box` with a button for each color of the list, or with `none`. */
static void
strip_fill (ColorWindow *w, GtkWidget *box, const History *list,
            const gchar *none, gboolean favorites)
{
  GList *children = gtk_container_get_children (GTK_CONTAINER (box));
  GList *l;
  guint  i;
  Color  color;

  for (l = children; l != NULL; l = l->next)
    gtk_widget_destroy (l->data);
  g_list_free (children);

  if (history_length (list) == 0)
    {
      GtkWidget *label = gtk_label_new (none);

      gtk_style_context_add_class (gtk_widget_get_style_context (label),
                                   "dim-label");
      gtk_widget_set_halign (label, GTK_ALIGN_START);
      gtk_container_add (GTK_CONTAINER (box), label);
    }
  for (i = 0; history_get (list, i, &color); i++)
    {
      GtkWidget *button = gtk_button_new ();
      GtkWidget *area = gtk_drawing_area_new ();
      Color     *kept = g_memdup2 (&color, sizeof color);
      gchar     *hex = color_format (&color, COLOR_HEX);
      gchar     *tip = favorites
                           ? g_strdup_printf ("%s (right click to remove)", hex)
                           : g_strdup (hex);

      gtk_widget_set_size_request (area, 20, 20);
      g_object_set_data_full (G_OBJECT (area), "color", kept, g_free);
      g_object_set_data (G_OBJECT (button), "color", kept);
      g_signal_connect (area, "draw", G_CALLBACK (recent_draw), NULL);
      gtk_container_add (GTK_CONTAINER (button), area);
      gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
      gtk_style_context_add_class (gtk_widget_get_style_context (button),
                                   "recent-color");
      gtk_widget_set_tooltip_text (button, tip);
      g_signal_connect (button, "clicked", G_CALLBACK (recent_clicked), w);
      if (favorites)
        g_signal_connect (button, "button-press-event",
                          G_CALLBACK (favorite_press), w);
      gtk_container_add (GTK_CONTAINER (box), button);
      g_free (tip);
      g_free (hex);
    }
  gtk_widget_show_all (box);
}

static void
recent_refresh (ColorWindow *w)
{
  strip_fill (w, w->recent, w->history,
              "The colors you pick or copy stay here", FALSE);
}

static void
favorites_refresh (ColorWindow *w)
{
  strip_fill (w, w->favorites_box, w->favorites,
              "The star keeps a color here", TRUE);
  star_refresh (w);
}

/* ---- favorites ---------------------------------------------------------- */

static void
favorites_say (ColorWindow *w, const Color *color, const gchar *what,
               gboolean written)
{
  gchar *hex = color_format (color, COLOR_HEX);
  gchar *said = written
                    ? g_strdup_printf ("%s %s", hex, what)
                    : g_strdup ("The favorites could not be saved on disk");

  status_say (w, said);
  g_free (said);
  g_free (hex);
}

static void
favorite_remove (ColorWindow *w, const Color *color)
{
  gboolean written = history_remove (w->favorites, color);

  favorites_refresh (w);
  favorites_say (w, color, "removed from the favorites", written);
}

void
color_window_toggle_favorite (GtkWidget *window)
{
  ColorWindow *w = g_object_get_data (G_OBJECT (window), "color-window");
  Color        color;
  gboolean     written;

  get_color (w, &color);
  if (history_contains (w->favorites, &color))
    {
      favorite_remove (w, &color);
      return;
    }
  /* Never one pushed out in silence: these were chosen. */
  if (history_is_full (w->favorites))
    {
      status_say (w, "The favorites are full: remove one first");
      return;
    }
  written = history_add (w->favorites, &color);
  favorites_refresh (w);
  favorites_say (w, &color, "added to the favorites", written);
}

static void
star_clicked (GtkButton *button, gpointer user_data)
{
  color_window_toggle_favorite (((ColorWindow *) user_data)->window);
}

/* ---- typing a color, copying one ---------------------------------------- */

static void
entry_activated (GtkEntry *entry, gpointer user_data)
{
  ColorWindow     *w = user_data;
  GtkStyleContext *style = gtk_widget_get_style_context (GTK_WIDGET (entry));
  Color            color;

  if (color_parse (gtk_entry_get_text (entry), &color))
    {
      gtk_style_context_remove_class (style, "error");
      set_color (w, &color);
      remember (w);
      status_say (w, "");
    }
  else
    {
      gtk_style_context_add_class (style, "error");
      status_say (w, "Not a color: try #1e90ff, rgb(30, 144, 255), "
                     "hsl(210, 100%, 56%) or a CSS name");
    }
}

static void
entry_changed (GtkEntry *entry, gpointer user_data)
{
  gtk_style_context_remove_class (
      gtk_widget_get_style_context (GTK_WIDGET (entry)), "error");
}

static void
copy_clicked (GtkButton *button, gpointer user_data)
{
  ColorWindow *w = user_data;

  w->preferred = GPOINTER_TO_UINT (
      g_object_get_data (G_OBJECT (button), "format"));
  copy_format (w, w->preferred, "");
  remember (w);
  settings_save (w);
}

/* ---- picking from the screen -------------------------------------------- */

/* The window that is waiting for a color, if it is still there. */
static ColorWindow *waiting;

static void
picked (const Color *color, const gchar *error, gpointer user_data)
{
  ColorWindow *w = user_data;

  if (waiting != w)
    return;   /* closed in the meantime */
  waiting = NULL;
  gtk_widget_set_sensitive (w->pick, TRUE);
  if (color != NULL)
    {
      Color opaque = *color;

      opaque.a = 1.0;
      set_color (w, &opaque);
      remember (w);
      copy_format (w, w->preferred, "Picked: ");
      settings_save (w);
      gtk_window_present (GTK_WINDOW (w->window));
    }
  else if (error != NULL)
    status_say (w, error);
  else
    status_say (w, "Nothing picked");
}

void
color_window_pick (GtkWidget *window)
{
  ColorWindow *w = g_object_get_data (G_OBJECT (window), "color-window");

  if (picker_busy ())
    return;
  gtk_widget_set_sensitive (w->pick, FALSE);
  status_say (w, "Click anywhere on the screen; Esc to give up");
  waiting = w;
  picker_pick (picked, w);
}

static void
pick_clicked (GtkButton *button, gpointer user_data)
{
  ColorWindow *w = user_data;

  color_window_pick (w->window);
}

/* ---- the window --------------------------------------------------------- */

static void
window_destroyed (GtkWidget *window, gpointer user_data)
{
  ColorWindow *w = user_data;

  settings_save (w);
  if (waiting == w)
    waiting = NULL;
  if (w->status_timer != 0)
    g_source_remove (w->status_timer);
  g_clear_pointer (&w->plane_picture, cairo_surface_destroy);
  history_free (w->history);
  history_free (w->favorites);
  g_free (w);
}

static GtkWidget *
drawing_area (ColorWindow *w, gint height, GCallback draw, GCallback press,
              GCallback motion)
{
  GtkWidget *area = gtk_drawing_area_new ();

  gtk_widget_set_size_request (area, -1, height);
  gtk_widget_add_events (area, GDK_BUTTON_PRESS_MASK |
                                   GDK_BUTTON1_MOTION_MASK);
  g_signal_connect (area, "draw", draw, w);
  if (press != NULL)
    g_signal_connect (area, "button-press-event", press, w);
  if (motion != NULL)
    g_signal_connect (area, "motion-notify-event", motion, w);
  return area;
}

static GtkWidget *
strip_title (const gchar *text)
{
  GtkWidget *label = gtk_label_new (text);

  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  return label;
}

static GtkWidget *
strip_new (void)
{
  GtkWidget *box = gtk_flow_box_new ();

  gtk_flow_box_set_selection_mode (GTK_FLOW_BOX (box), GTK_SELECTION_NONE);
  gtk_flow_box_set_max_children_per_line (GTK_FLOW_BOX (box), RECENT_MAX);
  /* Or it asks for the height of a single column. */
  gtk_flow_box_set_min_children_per_line (GTK_FLOW_BOX (box), STRIP_ROW);
  gtk_flow_box_set_homogeneous (GTK_FLOW_BOX (box), FALSE);
  gtk_widget_set_halign (box, GTK_ALIGN_START);
  gtk_widget_set_valign (box, GTK_ALIGN_START);
  return box;
}

static void
add_style (void)
{
  static gboolean done;
  GtkCssProvider *css;

  if (done)
    return;
  done = TRUE;
  css = gtk_css_provider_new ();
  gtk_css_provider_load_from_data (
      css,
      ".color-value { font-family: monospace; }"
      "button.recent-color { padding: 2px; min-width: 0; min-height: 0; }"
      "button.copy-color { padding: 2px 6px; min-height: 0; }",
      -1, NULL);
  gtk_style_context_add_provider_for_screen (
      gdk_screen_get_default (), GTK_STYLE_PROVIDER (css),
      GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
  g_object_unref (css);
}

GtkWidget *
color_window_present (GtkApplication *app)
{
  GtkWindow   *existing = gtk_application_get_active_window (app);
  ColorWindow *w;
  GtkWidget   *box, *row, *grid, *label, *image;
  gchar       *path;
  guint        i;

  if (existing != NULL)
    {
      gtk_window_present (existing);
      return GTK_WIDGET (existing);
    }

  add_style ();
  w = g_new0 (ColorWindow, 1);
  settings_load (w);
  path = color_config_file ("recent");
  w->history = history_new (path, RECENT_MAX);
  g_free (path);
  path = color_config_file ("favorites");
  w->favorites = history_new (path, FAVORITES_MAX);
  g_free (path);

  w->window = gtk_application_window_new (app);
  gtk_window_set_title (GTK_WINDOW (w->window), "Manzolo Color");
  gtk_window_set_icon_name (GTK_WINDOW (w->window), APP_ID);
  gtk_window_set_default_size (GTK_WINDOW (w->window), 400, -1);
  g_object_set_data (G_OBJECT (w->window), "color-window", w);
  g_signal_connect (w->window, "destroy", G_CALLBACK (window_destroyed), w);

  box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 8);
  gtk_container_set_border_width (GTK_CONTAINER (box), 12);
  gtk_container_add (GTK_CONTAINER (w->window), box);

  w->plane = drawing_area (w, PLANE_HEIGHT, G_CALLBACK (plane_draw),
                           G_CALLBACK (plane_press),
                           G_CALLBACK (plane_motion));
  gtk_widget_set_tooltip_text (w->plane, "Saturation and brightness");
  gtk_box_pack_start (GTK_BOX (box), w->plane, TRUE, TRUE, 0);

  w->hue = drawing_area (w, HUE_HEIGHT, G_CALLBACK (hue_draw),
                         G_CALLBACK (hue_press), G_CALLBACK (hue_motion));
  gtk_widget_set_tooltip_text (w->hue, "Hue");
  gtk_box_pack_start (GTK_BOX (box), w->hue, FALSE, FALSE, 0);

  row = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 8);
  label = gtk_label_new ("Opacity");
  gtk_box_pack_start (GTK_BOX (row), label, FALSE, FALSE, 0);
  w->opacity = gtk_scale_new_with_range (GTK_ORIENTATION_HORIZONTAL, 0, 100,
                                         1);
  gtk_scale_set_value_pos (GTK_SCALE (w->opacity), GTK_POS_RIGHT);
  g_signal_connect (w->opacity, "value-changed",
                    G_CALLBACK (opacity_changed), w);
  gtk_box_pack_start (GTK_BOX (row), w->opacity, TRUE, TRUE, 0);
  gtk_box_pack_start (GTK_BOX (box), row, FALSE, FALSE, 0);

  /* The color itself, and the button this program is for. */
  row = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 8);
  w->swatch = drawing_area (w, 44, G_CALLBACK (swatch_draw), NULL, NULL);
  gtk_box_pack_start (GTK_BOX (row), w->swatch, TRUE, TRUE, 0);
  w->star = gtk_button_new ();
  gtk_button_set_image (GTK_BUTTON (w->star), gtk_image_new ());
  gtk_button_set_always_show_image (GTK_BUTTON (w->star), TRUE);
  g_signal_connect (w->star, "clicked", G_CALLBACK (star_clicked), w);
  gtk_box_pack_start (GTK_BOX (row), w->star, FALSE, FALSE, 0);
  w->pick = gtk_button_new ();
  {
    GtkWidget *inside = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);

    image = gtk_image_new_from_icon_name ("color-select-symbolic",
                                          GTK_ICON_SIZE_BUTTON);
    gtk_box_pack_start (GTK_BOX (inside), image, FALSE, FALSE, 0);
    gtk_box_pack_start (GTK_BOX (inside),
                        gtk_label_new_with_mnemonic ("_Pick from Screen"),
                        FALSE, FALSE, 0);
    gtk_container_add (GTK_CONTAINER (w->pick), inside);
  }
  gtk_style_context_add_class (gtk_widget_get_style_context (w->pick),
                               "suggested-action");
  gtk_widget_set_tooltip_text (
      w->pick, "Take the color of any point of the screen (Ctrl+P)");
  g_signal_connect (w->pick, "clicked", G_CALLBACK (pick_clicked), w);
  gtk_box_pack_start (GTK_BOX (row), w->pick, FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (box), row, FALSE, FALSE, 0);

  w->entry = gtk_entry_new ();
  gtk_entry_set_placeholder_text (
      GTK_ENTRY (w->entry),
      "Type or paste a color: #1e90ff, rgb(30, 144, 255), tomato…");
  g_signal_connect (w->entry, "activate", G_CALLBACK (entry_activated), w);
  g_signal_connect (w->entry, "changed", G_CALLBACK (entry_changed), w);
  gtk_box_pack_start (GTK_BOX (box), w->entry, FALSE, FALSE, 0);

  grid = gtk_grid_new ();
  gtk_grid_set_column_spacing (GTK_GRID (grid), 12);
  gtk_grid_set_row_spacing (GTK_GRID (grid), 2);
  for (i = 0; i < COLOR_N_FORMATS; i++)
    {
      GtkWidget *copy = gtk_button_new_from_icon_name ("edit-copy-symbolic",
                                                       GTK_ICON_SIZE_MENU);
      gchar     *tip = g_strdup_printf ("Copy the %s",
                                        color_format_label (i));

      w->label[i] = gtk_label_new (color_format_label (i));
      gtk_label_set_xalign (GTK_LABEL (w->label[i]), 0.0);
      gtk_style_context_add_class (
          gtk_widget_get_style_context (w->label[i]), "dim-label");
      gtk_grid_attach (GTK_GRID (grid), w->label[i], 0, i, 1, 1);

      w->value[i] = gtk_label_new ("");
      gtk_label_set_xalign (GTK_LABEL (w->value[i]), 0.0);
      gtk_label_set_selectable (GTK_LABEL (w->value[i]), TRUE);
      gtk_widget_set_hexpand (w->value[i], TRUE);
      gtk_style_context_add_class (
          gtk_widget_get_style_context (w->value[i]), "color-value");
      gtk_grid_attach (GTK_GRID (grid), w->value[i], 1, i, 1, 1);

      gtk_button_set_relief (GTK_BUTTON (copy), GTK_RELIEF_NONE);
      gtk_style_context_add_class (gtk_widget_get_style_context (copy),
                                   "copy-color");
      gtk_widget_set_tooltip_text (copy, tip);
      g_object_set_data (G_OBJECT (copy), "format", GUINT_TO_POINTER (i));
      g_signal_connect (copy, "clicked", G_CALLBACK (copy_clicked), w);
      gtk_grid_attach (GTK_GRID (grid), copy, 2, i, 1, 1);
      g_free (tip);
    }
  gtk_box_pack_start (GTK_BOX (box), grid, FALSE, FALSE, 0);

  gtk_box_pack_start (GTK_BOX (box),
                      gtk_separator_new (GTK_ORIENTATION_HORIZONTAL), FALSE,
                      FALSE, 0);
  gtk_box_pack_start (GTK_BOX (box), strip_title ("Favorites"), FALSE, FALSE,
                      0);
  w->favorites_box = strip_new ();
  {
    GtkWidget *scroll = gtk_scrolled_window_new (NULL, NULL);

    gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (scroll),
                                    GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_propagate_natural_height (
        GTK_SCROLLED_WINDOW (scroll), TRUE);
    gtk_scrolled_window_set_max_content_height (GTK_SCROLLED_WINDOW (scroll),
                                                FAVORITES_HEIGHT);
    gtk_container_add (GTK_CONTAINER (scroll), w->favorites_box);
    gtk_box_pack_start (GTK_BOX (box), scroll, FALSE, FALSE, 0);
  }
  gtk_box_pack_start (GTK_BOX (box), strip_title ("Recent"), FALSE, FALSE, 0);
  w->recent = strip_new ();
  gtk_box_pack_start (GTK_BOX (box), w->recent, FALSE, FALSE, 0);

  w->status = gtk_label_new ("");
  gtk_label_set_xalign (GTK_LABEL (w->status), 0.0);
  gtk_label_set_line_wrap (GTK_LABEL (w->status), TRUE);
  gtk_label_set_max_width_chars (GTK_LABEL (w->status), 40);
  gtk_style_context_add_class (gtk_widget_get_style_context (w->status),
                               "dim-label");
  gtk_box_pack_start (GTK_BOX (box), w->status, FALSE, FALSE, 0);

  recent_refresh (w);
  favorites_refresh (w);
  refresh (w);
  gtk_widget_show_all (w->window);
  /* Not in the entry: its hint would be hidden at once. */
  gtk_widget_grab_focus (w->pick);
  return w->window;
}
