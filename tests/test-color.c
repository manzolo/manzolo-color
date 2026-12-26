/* test-color.c - colors with known answers, written and read back. */
#include <math.h>
#include <string.h>

#include "color.h"

static void
check_format (const gchar *from, ColorFormat format, const gchar *expected)
{
  Color  color;
  gchar *text;

  g_assert_true (color_parse (from, &color));
  text = color_format (&color, format);
  g_assert_cmpstr (text, ==, expected);
  g_free (text);
}

/* The answers come from Python's colorsys, not from this program. */
static void
test_formats (void)
{
  static const struct
  {
    const gchar *hex, *rgb, *hsl, *hsv, *cmyk, *decimal, *floats, *code;
  } known[] = {
    { "#3A7BD5", "rgb(58, 123, 213)", "hsl(215, 65%, 53%)",
      "hsv(215, 73%, 84%)", "cmyk(73%, 42%, 0%, 16%)", "58, 123, 213",
      "0.227, 0.482, 0.835", "0x3A7BD5" },
    { "#FF0000", "rgb(255, 0, 0)", "hsl(0, 100%, 50%)", "hsv(0, 100%, 100%)",
      "cmyk(0%, 100%, 100%, 0%)", "255, 0, 0", "1, 0, 0", "0xFF0000" },
    { "#000000", "rgb(0, 0, 0)", "hsl(0, 0%, 0%)", "hsv(0, 0%, 0%)",
      "cmyk(0%, 0%, 0%, 100%)", "0, 0, 0", "0, 0, 0", "0x000000" },
    { "#FFFFFF", "rgb(255, 255, 255)", "hsl(0, 0%, 100%)",
      "hsv(0, 0%, 100%)", "cmyk(0%, 0%, 0%, 0%)", "255, 255, 255", "1, 1, 1",
      "0xFFFFFF" },
    { "#808080", "rgb(128, 128, 128)", "hsl(0, 0%, 50%)", "hsv(0, 0%, 50%)",
      "cmyk(0%, 0%, 0%, 50%)", "128, 128, 128", "0.502, 0.502, 0.502",
      "0x808080" },
    { "#1E90FF", "rgb(30, 144, 255)", "hsl(210, 100%, 56%)",
      "hsv(210, 88%, 100%)", "cmyk(88%, 44%, 0%, 0%)", "30, 144, 255",
      "0.118, 0.565, 1", "0x1E90FF" },
    { "#663399", "rgb(102, 51, 153)", "hsl(270, 50%, 40%)",
      "hsv(270, 67%, 60%)", "cmyk(33%, 67%, 0%, 40%)", "102, 51, 153",
      "0.4, 0.2, 0.6", "0x663399" },
    { "#12AB56", "rgb(18, 171, 86)", "hsl(147, 81%, 37%)",
      "hsv(147, 89%, 67%)", "cmyk(89%, 0%, 50%, 33%)", "18, 171, 86",
      "0.071, 0.671, 0.337", "0x12AB56" },
    { "#FFA500", "rgb(255, 165, 0)", "hsl(39, 100%, 50%)",
      "hsv(39, 100%, 100%)", "cmyk(0%, 35%, 100%, 0%)", "255, 165, 0",
      "1, 0.647, 0", "0xFFA500" },
  };
  guint i;

  for (i = 0; i < G_N_ELEMENTS (known); i++)
    {
      check_format (known[i].hex, COLOR_HEX, known[i].hex);
      check_format (known[i].hex, COLOR_RGB, known[i].rgb);
      check_format (known[i].hex, COLOR_HSL, known[i].hsl);
      check_format (known[i].hex, COLOR_HSV, known[i].hsv);
      check_format (known[i].hex, COLOR_CMYK, known[i].cmyk);
      check_format (known[i].hex, COLOR_DECIMAL, known[i].decimal);
      check_format (known[i].hex, COLOR_FLOAT, known[i].floats);
      check_format (known[i].hex, COLOR_CODE, known[i].code);
    }
}

/* Each way of writing a color leads to the same color. */
static void
test_parse (void)
{
  static const gchar *same[] = {
    "#1e90ff", "#1E90FF", "1e90ff", "0x1E90FF", "  #1e90ff;  ", "dodgerblue",
    "DodgerBlue", "rgb(30, 144, 255)", "rgb(30 144 255)", "RGB(30,144,255)",
    "rgba(30, 144, 255, 1)", "rgb(30 144 255 / 100%)", "30, 144, 255",
    "30 144 255", "hsl(210, 100%, 56%)", "hsl(210deg 100% 56%)",
    "hsv(210, 88%, 100%)", "hsb(210, 88, 100)", "cmyk(88%, 44%, 0%, 0%)",
    "rgb(11.8%, 56.5%, 100%)", "0.118, 0.565, 1.0",
  };
  static const gchar *wrong[] = {
    "", "   ", "#", "#12", "#12345", "#1234567", "#12345g", "1234", "blu",
    "rgb(1, 2)", "rgb(1, 2, 3, 4, 5)", "rgb(1, 2, x)", "rgb(1, 2, 3",
    "hsl(1, 2)", "cmyk(1, 2, 3)", "300, 2, 3", "1, 2", "foo(1, 2, 3)",
    "#1e90ff extra", "-1, 2, 3", "1.5, 0.2, 0.3", "rgb(nan, 1, 1)",
  };
  Color color, untouched = { 0.1, 0.2, 0.3, 0.4 };
  guint i;

  for (i = 0; i < G_N_ELEMENTS (same); i++)
    {
      guint8 rgb[3];

      if (!color_parse (same[i], &color))
        g_error ("\"%s\" was not read", same[i]);
      color_to_bytes (&color, rgb);
      /* Rounded percentages cannot say every byte: a step or two is theirs. */
      if (abs (rgb[0] - 30) > 2 || abs (rgb[1] - 144) > 2 ||
          abs (rgb[2] - 255) > 2 || color.a != 1.0)
        g_error ("\"%s\" read as %d, %d, %d (%g)", same[i], rgb[0], rgb[1],
                 rgb[2], color.a);
    }
  /* The exact ones, exactly. */
  check_format ("1e90ff", COLOR_HEX, "#1E90FF");
  check_format ("rgb(30 144 255)", COLOR_HEX, "#1E90FF");
  check_format ("30, 144, 255", COLOR_HEX, "#1E90FF");
  check_format ("#abc", COLOR_HEX, "#AABBCC");
  check_format ("abc", COLOR_HEX, "#AABBCC");
  check_format ("hsl(0, 100%, 50%)", COLOR_HEX, "#FF0000");
  check_format ("hsl(120, 100%, 25%)", COLOR_HEX, "#008000");
  check_format ("hsl(-120, 100%, 50%)", COLOR_HEX, "#0000FF");
  check_format ("hsv(60, 100%, 100%)", COLOR_HEX, "#FFFF00");
  check_format ("cmyk(0%, 100%, 100%, 0%)", COLOR_HEX, "#FF0000");
  check_format ("rgb(300, -5, 128)", COLOR_HEX, "#FF0080");

  for (i = 0; i < G_N_ELEMENTS (wrong); i++)
    {
      color = untouched;
      if (color_parse (wrong[i], &color))
        g_error ("\"%s\" was read as a color", wrong[i]);
      g_assert_cmpmem (&color, sizeof color, &untouched, sizeof untouched);
    }
  g_assert_false (color_parse (NULL, &color));
}

static void
test_opacity (void)
{
  check_format ("#3A7BD5CC", COLOR_HEX, "#3A7BD5CC");
  check_format ("#3A7BD5CC", COLOR_RGB, "rgba(58, 123, 213, 0.8)");
  check_format ("#3A7BD5CC", COLOR_HSL, "hsla(215, 65%, 53%, 0.8)");
  check_format ("#3A7BD5CC", COLOR_DECIMAL, "58, 123, 213, 204");
  check_format ("#3A7BD5CC", COLOR_FLOAT, "0.227, 0.482, 0.835, 0.8");
  check_format ("#3A7BD5CC", COLOR_CODE, "0x3A7BD5CC");
  check_format ("#abcd", COLOR_HEX, "#AABBCCDD");
  check_format ("rgba(58, 123, 213, 0.5)", COLOR_HEX, "#3A7BD580");
  check_format ("rgb(58 123 213 / 50%)", COLOR_HEX, "#3A7BD580");
  check_format ("hsla(0, 100%, 50%, 0.25)", COLOR_RGB,
                "rgba(255, 0, 0, 0.25)");
  check_format ("58, 123, 213, 204", COLOR_HEX, "#3A7BD5CC");
  /* Opaque written out is still opaque. */
  check_format ("#3A7BD5FF", COLOR_HEX, "#3A7BD5");
}

static void
test_names (void)
{
  Color    color;
  gboolean exact;

  g_assert_true (color_parse ("#663399", &color));
  g_assert_cmpstr (color_nearest_name (&color, &exact), ==, "rebeccapurple");
  g_assert_true (exact);
  g_assert_true (color_parse ("#663398", &color));
  g_assert_cmpstr (color_nearest_name (&color, &exact), ==, "rebeccapurple");
  g_assert_false (exact);
  /* Two names, one color: the first of the list answers. */
  g_assert_true (color_parse ("#00FFFF", &color));
  g_assert_cmpstr (color_nearest_name (&color, NULL), ==, "aqua");
  g_assert_true (color_parse ("cyan", &color));
  g_assert_true (color_parse ("grey", &color));
  check_format ("tomato", COLOR_HEX, "#FF6347");
  check_format ("#FF6347", COLOR_NAME, "tomato");
  check_format ("#FE0101", COLOR_NAME, "red");
  check_format ("#020202", COLOR_NAME, "black");
}

/* Through HSV and HSL and back, every color stays itself. */
static void
test_round_trip (void)
{
  guint r, g, b;

  for (r = 0; r < 256; r += 15)
    for (g = 0; g < 256; g += 17)
      for (b = 0; b < 256; b += 5)
        {
          Color  color, back;
          guint8 rgb[3];
          gdouble h, s, x;

          color_from_bytes (&color, r, g, b);
          color_to_hsv (&color, &h, &s, &x);
          g_assert_true (h >= 0.0 && h < 360.0);
          color_from_hsv (&back, h, s, x);
          color_to_bytes (&back, rgb);
          g_assert_true (rgb[0] == r && rgb[1] == g && rgb[2] == b);

          color_to_hsl (&color, &h, &s, &x);
          g_assert_true (s >= 0.0 && s <= 1.0 + 1e-9);
          color_from_hsl (&back, h, s, x);
          color_to_bytes (&back, rgb);
          g_assert_true (rgb[0] == r && rgb[1] == g && rgb[2] == b);
        }
}

static void
test_format_ids (void)
{
  ColorFormat format;
  guint       i;

  for (i = 0; i < COLOR_N_FORMATS; i++)
    {
      g_assert_nonnull (color_format_label (i));
      g_assert_true (color_format_from_id (color_format_id (i), &format));
      g_assert_cmpuint (format, ==, i);
    }
  g_assert_true (color_format_from_id ("RGB", &format));
  g_assert_cmpuint (format, ==, COLOR_RGB);
  g_assert_false (color_format_from_id ("html", &format));
  g_assert_false (color_format_from_id (NULL, &format));
}

static void
test_light (void)
{
  Color color;

  g_assert_true (color_parse ("white", &color) && color_is_light (&color));
  g_assert_true (color_parse ("yellow", &color) && color_is_light (&color));
  g_assert_true (color_parse ("black", &color) && !color_is_light (&color));
  g_assert_true (color_parse ("navy", &color) && !color_is_light (&color));
}

int
main (int argc, char **argv)
{
  g_test_init (&argc, &argv, NULL);
  g_test_add_func ("/color/formats", test_formats);
  g_test_add_func ("/color/parse", test_parse);
  g_test_add_func ("/color/opacity", test_opacity);
  g_test_add_func ("/color/names", test_names);
  g_test_add_func ("/color/round-trip", test_round_trip);
  g_test_add_func ("/color/format-ids", test_format_ids);
  g_test_add_func ("/color/light", test_light);
  return g_test_run ();
}
