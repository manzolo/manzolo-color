/* picker.c - takes the color of a point of the screen.
 *
 * Two ways. On Wayland a program cannot look at the screen: it asks the
 * desktop, through the portal (org.freedesktop.portal.Screenshot,
 * PickColor), and the desktop shows its own pointer and lens. On X11 the
 * program grabs mouse and keyboard, reads the pixels of the root window
 * and shows a lens of its own next to the pointer.
 */
#include "picker.h"

#include <math.h>
#include <string.h>

#ifdef GDK_WINDOWING_X11
#include <gdk/gdkx.h>
#endif

static gboolean busy;

gboolean
picker_busy (void)
{
  return busy;
}

/* Ends a choice: every way out passes from here. */
static void
answer (PickerDone done, gpointer data, const Color *color,
        const gchar *error)
{
  busy = FALSE;
  done (color, error, data);
}

/* ---- the portal --------------------------------------------------------- */

#define PORTAL_NAME "org.freedesktop.portal.Desktop"
#define PORTAL_PATH "/org/freedesktop/portal/desktop"

typedef struct
{
  GDBusConnection *bus;
  guint            subscription;
  gchar           *request;   /* the path the answer comes on */
  gboolean         calling;   /* PickColor has not returned yet */
  gboolean         answered;
  PickerDone       done;
  gpointer         data;
} PortalPick;

static void
portal_pick_free (PortalPick *pick)
{
  if (pick->subscription != 0)
    g_dbus_connection_signal_unsubscribe (pick->bus, pick->subscription);
  g_clear_object (&pick->bus);
  g_free (pick->request);
  g_free (pick);
}

static void
portal_answer (PortalPick *pick, const Color *color, const gchar *error)
{
  if (pick->answered)
    return;
  pick->answered = TRUE;
  answer (pick->done, pick->data, color, error);
  /* The answer can come before the call returns: that one frees. */
  if (!pick->calling)
    portal_pick_free (pick);
}

static void
portal_response (GDBusConnection *bus,
                 const gchar     *sender,
                 const gchar     *path,
                 const gchar     *interface,
                 const gchar     *signal,
                 GVariant        *parameters,
                 gpointer         user_data)
{
  PortalPick *pick = user_data;
  guint32     response;
  GVariant   *results;
  Color       color = { 0, 0, 0, 1 };

  if (!g_variant_is_of_type (parameters, G_VARIANT_TYPE ("(ua{sv})")))
    return;
  g_variant_get (parameters, "(u@a{sv})", &response, &results);
  if (response == 0 &&
      g_variant_lookup (results, "color", "(ddd)", &color.r, &color.g,
                        &color.b))
    portal_answer (pick, &color, NULL);
  else if (response == 0)
    portal_answer (pick, NULL, "The desktop answered without a color");
  else if (response == 1)
    portal_answer (pick, NULL, NULL);
  else
    portal_answer (pick, NULL, "The desktop could not pick a color");
  g_variant_unref (results);
}

static void
portal_listen (PortalPick *pick, const gchar *request)
{
  if (pick->subscription != 0)
    g_dbus_connection_signal_unsubscribe (pick->bus, pick->subscription);
  g_free (pick->request);
  pick->request = g_strdup (request);
  pick->subscription = g_dbus_connection_signal_subscribe (
      pick->bus, PORTAL_NAME, "org.freedesktop.portal.Request", "Response",
      request, NULL, G_DBUS_SIGNAL_FLAGS_NONE, portal_response,
      pick, NULL);
}

static void
portal_called (GObject *source, GAsyncResult *result, gpointer user_data)
{
  PortalPick *pick = user_data;
  GError     *error = NULL;
  GVariant   *reply = g_dbus_connection_call_finish (pick->bus, result,
                                                     &error);

  /* Still "calling" while answering here: the one who frees is below. */
  if (reply == NULL)
    {
      gchar *message;

      g_dbus_error_strip_remote_error (error);
      message = g_strdup_printf (
          "This desktop cannot pick a color from the screen (%s)",
          error->message);
      g_error_free (error);
      portal_answer (pick, NULL, message);
      g_free (message);
    }
  else
    {
      const gchar *request;

      g_variant_get (reply, "(&o)", &request);
      /* Old portals answer on a path of their own choice. */
      if (!pick->answered && !g_str_equal (request, pick->request))
        portal_listen (pick, request);
      g_variant_unref (reply);
    }
  pick->calling = FALSE;
  if (pick->answered)
    portal_pick_free (pick);
}

static void
portal_pick (PickerDone done, gpointer data)
{
  PortalPick     *pick;
  GError         *error = NULL;
  GDBusConnection *bus = g_bus_get_sync (G_BUS_TYPE_SESSION, NULL, &error);
  gchar          *sender, *token, *request;
  GVariantBuilder options;

  if (bus == NULL)
    {
      gchar *message = g_strdup_printf (
          "This desktop cannot pick a color from the screen (%s)",
          error->message);

      g_error_free (error);
      answer (done, data, NULL, message);
      g_free (message);
      return;
    }

  pick = g_new0 (PortalPick, 1);
  pick->bus = bus;
  pick->done = done;
  pick->data = data;
  pick->calling = TRUE;

  /* The path of the answer is known before asking, so that listening
   * starts first: ":1.42" and a word of ours make ".../1_42/word". */
  sender = g_strdup (g_dbus_connection_get_unique_name (bus) + 1);
  g_strdelimit (sender, ".", '_');
  token = g_strdup_printf ("manzolo_color_%u", g_random_int ());
  request = g_strdup_printf (PORTAL_PATH "/request/%s/%s", sender, token);
  portal_listen (pick, request);

  g_variant_builder_init (&options, G_VARIANT_TYPE ("a{sv}"));
  g_variant_builder_add (&options, "{sv}", "handle_token",
                         g_variant_new_string (token));
  g_dbus_connection_call (bus, PORTAL_NAME, PORTAL_PATH,
                          "org.freedesktop.portal.Screenshot", "PickColor",
                          g_variant_new ("(sa{sv})", "", &options),
                          G_VARIANT_TYPE ("(o)"), G_DBUS_CALL_FLAGS_NONE,
                          G_MAXINT, NULL, portal_called, pick);
  g_free (request);
  g_free (token);
  g_free (sender);
}

/* ---- X11 ---------------------------------------------------------------- */

#ifdef GDK_WINDOWING_X11

#define LENS_CELLS 15      /* pixels of the screen across the lens */
#define LENS_ZOOM 8        /* how big each is drawn */
#define LENS_LABEL 24      /* the strip with the color's code */
#define LENS_AWAY 24       /* from the pointer: the lens never under it */

typedef struct
{
  GtkWidget *grab;         /* owns mouse and keyboard while choosing */
  GtkWidget *lens;
  GtkWidget *lens_area;
  GdkSeat   *seat;
  gint       x, y;         /* the pointer, on the root window */
  gint       lens_x, lens_y;
  guint      again;        /* a second look, once the screen has settled */
  gboolean   taken;
  guint8     cells[LENS_CELLS * LENS_CELLS][3];
  PickerDone done;
  gpointer   data;
} X11Pick;

/* Reads the pixels around (x, y). Past the edge of the screen: black. */
static void
x11_read (X11Pick *pick)
{
  GdkWindow *root = gdk_screen_get_root_window (
      gtk_widget_get_screen (pick->grab));
  gint       half = LENS_CELLS / 2;
  gint       width = gdk_window_get_width (root);
  gint       height = gdk_window_get_height (root);
  gint       x0 = CLAMP (pick->x - half, 0, width - 1);
  gint       y0 = CLAMP (pick->y - half, 0, height - 1);
  gint       x1 = CLAMP (pick->x + half, 0, width - 1);
  gint       y1 = CLAMP (pick->y + half, 0, height - 1);
  GdkPixbuf *shot;
  gint       i, j;

  memset (pick->cells, 0, sizeof pick->cells);
  shot = gdk_pixbuf_get_from_window (root, x0, y0, x1 - x0 + 1, y1 - y0 + 1);
  if (shot == NULL)
    return;
  {
    const guint8 *pixels = gdk_pixbuf_read_pixels (shot);
    gint          stride = gdk_pixbuf_get_rowstride (shot);
    gint          channels = gdk_pixbuf_get_n_channels (shot);
    /* On a screen drawn at twice the size, a shot has twice the pixels. */
    gint          scale = MAX (1, gdk_pixbuf_get_width (shot) /
                                      (x1 - x0 + 1));

    for (j = 0; j < LENS_CELLS; j++)
      for (i = 0; i < LENS_CELLS; i++)
        {
          gint sx = pick->x - half + i, sy = pick->y - half + j;

          if (sx >= x0 && sx <= x1 && sy >= y0 && sy <= y1)
            memcpy (pick->cells[j * LENS_CELLS + i],
                    pixels + (sy - y0) * scale * stride +
                        (sx - x0) * scale * channels,
                    3);
        }
  }
  g_object_unref (shot);
}

static void
x11_color (X11Pick *pick, Color *color)
{
  const guint8 *centre = pick->cells[(LENS_CELLS / 2) * LENS_CELLS +
                                     LENS_CELLS / 2];

  color_from_bytes (color, centre[0], centre[1], centre[2]);
}

static gboolean
lens_draw (GtkWidget *area, cairo_t *cr, gpointer user_data)
{
  X11Pick *pick = user_data;
  Color    color;
  gchar   *hex;
  gint     i, j, size = LENS_CELLS * LENS_ZOOM, half = LENS_CELLS / 2;
  cairo_text_extents_t extents;

  for (j = 0; j < LENS_CELLS; j++)
    for (i = 0; i < LENS_CELLS; i++)
      {
        const guint8 *c = pick->cells[j * LENS_CELLS + i];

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

  x11_color (pick, &color);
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

/* Where the lens was, the windows under it take a moment to draw
 * themselves again: what was read there is read once more. */
static gboolean
x11_look_again (gpointer user_data)
{
  X11Pick *pick = user_data;

  pick->again = 0;
  x11_read (pick);
  gtk_widget_queue_draw (pick->lens_area);
  return G_SOURCE_REMOVE;
}

/* The pointer is at (x, y): reads the screen there and moves the lens,
 * below and to the right of the pointer, or where there is room. */
static void
x11_moved (X11Pick *pick, gint x, gint y)
{
  GdkDisplay  *display = gtk_widget_get_display (pick->grab);
  GdkMonitor  *monitor = gdk_display_get_monitor_at_point (display, x, y);
  GdkRectangle area;
  gint         width = LENS_CELLS * LENS_ZOOM;
  gint         height = width + LENS_LABEL;
  gint         lx = x + LENS_AWAY, ly = y + LENS_AWAY;

  pick->x = x;
  pick->y = y;

  gdk_monitor_get_geometry (monitor, &area);
  if (lx + width > area.x + area.width)
    lx = x - LENS_AWAY - width;
  if (ly + height > area.y + area.height)
    ly = y - LENS_AWAY - height;
  /* The lens first, so that it is never in its own picture; but a pointer
   * that jumps can land where the lens was a moment ago. */
  if (gtk_widget_get_visible (pick->lens) &&
      x + LENS_CELLS > pick->lens_x && x - LENS_CELLS < pick->lens_x + width &&
      y + LENS_CELLS > pick->lens_y && y - LENS_CELLS < pick->lens_y + height &&
      pick->again == 0)
    pick->again = g_timeout_add (60, x11_look_again, pick);
  pick->lens_x = lx;
  pick->lens_y = ly;
  gtk_window_move (GTK_WINDOW (pick->lens), lx, ly);
  if (!gtk_widget_get_visible (pick->lens))
    gtk_widget_show_all (pick->lens);
  gdk_display_sync (display);
  x11_read (pick);
  gtk_widget_queue_draw (pick->lens_area);
}

/* The color is read last, with the lens gone and the screen given the
 * time to draw what the lens covered. */
static gboolean
x11_answer (gpointer user_data)
{
  X11Pick   *pick = user_data;
  Color      color;
  PickerDone done = pick->done;
  gpointer   data = pick->data;
  gboolean   taken = pick->taken;

  if (taken)
    {
      x11_read (pick);
      x11_color (pick, &color);
    }
  gtk_widget_destroy (pick->grab);
  g_free (pick);
  answer (done, data, taken ? &color : NULL, NULL);
  return G_SOURCE_REMOVE;
}

static void
x11_finish (X11Pick *pick, gboolean taken)
{
  if (pick->lens == NULL)
    return;   /* already ending */
  pick->taken = taken;
  if (pick->again != 0)
    g_source_remove (pick->again);
  pick->again = 0;
  gdk_seat_ungrab (pick->seat);
  gtk_grab_remove (pick->grab);
  gtk_widget_destroy (pick->lens);
  pick->lens = NULL;
  gtk_widget_hide (pick->grab);
  gdk_display_sync (gdk_display_get_default ());
  g_timeout_add (taken ? 60 : 0, x11_answer, pick);
}

static gboolean
x11_motion (GtkWidget *widget, GdkEventMotion *event, gpointer user_data)
{
  X11Pick *pick = user_data;

  if (pick->lens != NULL)
    x11_moved (pick, (gint) event->x_root, (gint) event->y_root);
  return TRUE;
}

static gboolean
x11_press (GtkWidget *widget, GdkEventButton *event, gpointer user_data)
{
  return TRUE;   /* the choice is made when the button comes up */
}

static gboolean
x11_release (GtkWidget *widget, GdkEventButton *event, gpointer user_data)
{
  X11Pick *pick = user_data;

  if (event->button == GDK_BUTTON_PRIMARY)
    {
      pick->x = (gint) event->x_root;
      pick->y = (gint) event->y_root;
      x11_finish (pick, TRUE);
    }
  else
    x11_finish (pick, FALSE);
  return TRUE;
}

static gboolean
x11_key (GtkWidget *widget, GdkEventKey *event, gpointer user_data)
{
  X11Pick *pick = user_data;
  gint     step = (event->state & GDK_SHIFT_MASK) ? 10 : 1;
  gint     dx = 0, dy = 0;

  if (pick->lens == NULL)
    return TRUE;

  switch (event->keyval)
    {
    case GDK_KEY_Escape:
      x11_finish (pick, FALSE);
      return TRUE;
    case GDK_KEY_Return:
    case GDK_KEY_KP_Enter:
    case GDK_KEY_space:
      x11_finish (pick, TRUE);
      return TRUE;
    case GDK_KEY_Left:  dx = -step; break;
    case GDK_KEY_Right: dx = step; break;
    case GDK_KEY_Up:    dy = -step; break;
    case GDK_KEY_Down:  dy = step; break;
    default:
      return TRUE;
    }
  /* The arrows move the pointer a pixel at a time, where the hand cannot. */
  gdk_device_warp (gdk_seat_get_pointer (pick->seat),
                   gtk_widget_get_screen (pick->grab), pick->x + dx,
                   pick->y + dy);
  x11_moved (pick, pick->x + dx, pick->y + dy);
  return TRUE;
}

static gboolean
x11_grab_broken (GtkWidget *widget, GdkEvent *event, gpointer user_data)
{
  x11_finish (user_data, FALSE);
  return TRUE;
}

static void
x11_pick (PickerDone done, gpointer data)
{
  X11Pick    *pick = g_new0 (X11Pick, 1);
  GdkDisplay *display = gdk_display_get_default ();
  GdkCursor  *cursor;
  GdkGrabStatus status;
  gint        size = LENS_CELLS * LENS_ZOOM;

  pick->done = done;
  pick->data = data;
  pick->seat = gdk_display_get_default_seat (display);

  pick->grab = gtk_invisible_new ();
  gtk_widget_add_events (pick->grab,
                         GDK_POINTER_MOTION_MASK | GDK_BUTTON_PRESS_MASK |
                             GDK_BUTTON_RELEASE_MASK | GDK_KEY_PRESS_MASK);
  gtk_widget_show (pick->grab);

  pick->lens = gtk_window_new (GTK_WINDOW_POPUP);
  gtk_window_set_type_hint (GTK_WINDOW (pick->lens),
                            GDK_WINDOW_TYPE_HINT_TOOLTIP);
  pick->lens_area = gtk_drawing_area_new ();
  gtk_widget_set_size_request (pick->lens_area, size, size + LENS_LABEL);
  g_signal_connect (pick->lens_area, "draw", G_CALLBACK (lens_draw), pick);
  gtk_container_add (GTK_CONTAINER (pick->lens), pick->lens_area);

  cursor = gdk_cursor_new_from_name (display, "crosshair");
  status = gdk_seat_grab (pick->seat, gtk_widget_get_window (pick->grab),
                          GDK_SEAT_CAPABILITY_ALL, FALSE, cursor, NULL, NULL,
                          NULL);
  g_clear_object (&cursor);
  if (status != GDK_GRAB_SUCCESS)
    {
      gtk_widget_destroy (pick->lens);
      gtk_widget_destroy (pick->grab);
      g_free (pick);
      answer (done, data, NULL,
              "Another program is holding the mouse: try again");
      return;
    }
  gtk_grab_add (pick->grab);

  g_signal_connect (pick->grab, "motion-notify-event",
                    G_CALLBACK (x11_motion), pick);
  g_signal_connect (pick->grab, "button-press-event", G_CALLBACK (x11_press),
                    pick);
  g_signal_connect (pick->grab, "button-release-event",
                    G_CALLBACK (x11_release), pick);
  g_signal_connect (pick->grab, "key-press-event", G_CALLBACK (x11_key),
                    pick);
  g_signal_connect (pick->grab, "grab-broken-event",
                    G_CALLBACK (x11_grab_broken), pick);

  {
    gint x, y;

    gdk_device_get_position (gdk_seat_get_pointer (pick->seat), NULL, &x,
                             &y);
    x11_moved (pick, x, y);
  }
}

#endif /* GDK_WINDOWING_X11 */

/* ---- which way ---------------------------------------------------------- */

void
picker_pick (PickerDone done, gpointer data)
{
  const gchar *forced = g_getenv ("MANZOLO_COLOR_PICKER");
  gboolean     x11 = FALSE;

  if (busy)
    return;
  busy = TRUE;

#ifdef GDK_WINDOWING_X11
  x11 = GDK_IS_X11_DISPLAY (gdk_display_get_default ());
  if (forced != NULL && g_str_equal (forced, "portal"))
    x11 = FALSE;
  if (x11)
    {
      x11_pick (done, data);
      return;
    }
#endif
  (void) forced;
  (void) x11;
#ifdef G_OS_UNIX
  portal_pick (done, data);
#else
  answer (done, data, NULL,
          "Picking a color from the screen is not available here yet");
#endif
}
