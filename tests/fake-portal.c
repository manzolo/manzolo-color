/* fake-portal.c - a desktop portal that answers PickColor as told, on the
 * session bus of a test (never the real one: see tests/portal.sh).
 *
 *   fake-portal MODE [R G B]
 *
 * MODE: ok      a color (R G B from 0 to 1) a moment after the call
 *       early   the same color, before the call returns
 *       moved   the same color, on a request path of the portal's choice,
 *               as old portals did
 *       cancel  the user gave up
 *       fail    the desktop could not
 *       empty   an answer without a color
 * Prints "ready" when it owns the portal's name.
 */
#include <gio/gio.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const gchar *mode;
static gdouble      red, green, blue;

typedef struct
{
  GDBusConnection *bus;
  gchar           *sender, *path;
} Answer;

static gboolean
send_answer (gpointer user_data)
{
  Answer         *answer = user_data;
  GVariantBuilder results;
  guint32         response = 0;

  g_variant_builder_init (&results, G_VARIANT_TYPE ("a{sv}"));
  if (g_str_equal (mode, "cancel"))
    response = 1;
  else if (g_str_equal (mode, "fail"))
    response = 2;
  else if (!g_str_equal (mode, "empty"))
    g_variant_builder_add (&results, "{sv}", "color",
                           g_variant_new ("(ddd)", red, green, blue));
  g_dbus_connection_emit_signal (
      answer->bus, answer->sender, answer->path,
      "org.freedesktop.portal.Request", "Response",
      g_variant_new ("(ua{sv})", response, &results), NULL);
  g_dbus_connection_flush_sync (answer->bus, NULL, NULL);
  g_free (answer->sender);
  g_free (answer->path);
  g_free (answer);
  return G_SOURCE_REMOVE;
}

static void
method_call (GDBusConnection *bus, const gchar *sender, const gchar *path,
             const gchar *interface, const gchar *method,
             GVariant *parameters, GDBusMethodInvocation *invocation,
             gpointer user_data)
{
  Answer      *answer = g_new0 (Answer, 1);
  GVariant    *options;
  const gchar *token = "none";
  gchar       *name = g_strdup (sender + 1);

  g_variant_get (parameters, "(s@a{sv})", NULL, &options);
  g_variant_lookup (options, "handle_token", "&s", &token);
  g_strdelimit (name, ".", '_');
  answer->bus = bus;
  answer->sender = g_strdup (sender);
  if (g_str_equal (mode, "moved"))
    answer->path = g_strdup ("/org/freedesktop/portal/desktop/request/old/7");
  else
    answer->path = g_strdup_printf (
        "/org/freedesktop/portal/desktop/request/%s/%s", name, token);
  g_free (name);
  g_variant_unref (options);

  if (g_str_equal (mode, "early"))
    {
      gchar *request = g_strdup (answer->path);

      send_answer (answer);
      g_dbus_method_invocation_return_value (invocation,
                                             g_variant_new ("(o)", request));
      g_free (request);
      return;
    }
  g_dbus_method_invocation_return_value (invocation,
                                         g_variant_new ("(o)", answer->path));
  g_timeout_add (200, send_answer, answer);
}

static void
bus_acquired (GDBusConnection *bus, const gchar *name, gpointer user_data)
{
  static const GDBusInterfaceVTable vtable = { method_call, NULL, NULL };
  GDBusNodeInfo *info = g_dbus_node_info_new_for_xml (
      "<node><interface name='org.freedesktop.portal.Screenshot'>"
      "<method name='PickColor'>"
      "<arg type='s' direction='in'/><arg type='a{sv}' direction='in'/>"
      "<arg type='o' direction='out'/>"
      "</method></interface></node>",
      NULL);

  g_dbus_connection_register_object (bus, "/org/freedesktop/portal/desktop",
                                     info->interfaces[0], &vtable, NULL,
                                     NULL, NULL);
}

static void
name_acquired (GDBusConnection *bus, const gchar *name, gpointer user_data)
{
  g_print ("ready\n");
}

static void
name_lost (GDBusConnection *bus, const gchar *name, gpointer user_data)
{
  g_printerr ("fake-portal: could not own %s\n", name);
  exit (1);
}

int
main (int argc, char **argv)
{
  if (argc != 2 && argc != 5)
    return 2;
  mode = argv[1];
  if (argc == 5)
    {
      red = g_ascii_strtod (argv[2], NULL);
      green = g_ascii_strtod (argv[3], NULL);
      blue = g_ascii_strtod (argv[4], NULL);
    }
  setvbuf (stdout, NULL, _IONBF, 0);
  g_bus_own_name (G_BUS_TYPE_SESSION, "org.freedesktop.portal.Desktop",
                  G_BUS_NAME_OWNER_FLAGS_NONE, bus_acquired, name_acquired,
                  name_lost, NULL, NULL);
  g_main_loop_run (g_main_loop_new (NULL, FALSE));
  return 0;
}
