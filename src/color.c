/* color.c - a color, the ways of writing it and of reading it back. */
#include "color.h"

#include <math.h>
#include <string.h>

/* ---- names -------------------------------------------------------------- */

typedef struct
{
  const gchar *name;
  guint32      rgb;
} NamedColor;

/* The CSS named colors. Where two names share a color, the one to answer
 * with comes first. */
static const NamedColor names[] = {
  { "aliceblue", 0xF0F8FF },
  { "antiquewhite", 0xFAEBD7 },
  { "aqua", 0x00FFFF },
  { "aquamarine", 0x7FFFD4 },
  { "azure", 0xF0FFFF },
  { "beige", 0xF5F5DC },
  { "bisque", 0xFFE4C4 },
  { "black", 0x000000 },
  { "blanchedalmond", 0xFFEBCD },
  { "blue", 0x0000FF },
  { "blueviolet", 0x8A2BE2 },
  { "brown", 0xA52A2A },
  { "burlywood", 0xDEB887 },
  { "cadetblue", 0x5F9EA0 },
  { "chartreuse", 0x7FFF00 },
  { "chocolate", 0xD2691E },
  { "coral", 0xFF7F50 },
  { "cornflowerblue", 0x6495ED },
  { "cornsilk", 0xFFF8DC },
  { "crimson", 0xDC143C },
  { "cyan", 0x00FFFF },
  { "darkblue", 0x00008B },
  { "darkcyan", 0x008B8B },
  { "darkgoldenrod", 0xB8860B },
  { "darkgray", 0xA9A9A9 },
  { "darkgreen", 0x006400 },
  { "darkgrey", 0xA9A9A9 },
  { "darkkhaki", 0xBDB76B },
  { "darkmagenta", 0x8B008B },
  { "darkolivegreen", 0x556B2F },
  { "darkorange", 0xFF8C00 },
  { "darkorchid", 0x9932CC },
  { "darkred", 0x8B0000 },
  { "darksalmon", 0xE9967A },
  { "darkseagreen", 0x8FBC8F },
  { "darkslateblue", 0x483D8B },
  { "darkslategray", 0x2F4F4F },
  { "darkslategrey", 0x2F4F4F },
  { "darkturquoise", 0x00CED1 },
  { "darkviolet", 0x9400D3 },
  { "deeppink", 0xFF1493 },
  { "deepskyblue", 0x00BFFF },
  { "dimgray", 0x696969 },
  { "dimgrey", 0x696969 },
  { "dodgerblue", 0x1E90FF },
  { "firebrick", 0xB22222 },
  { "floralwhite", 0xFFFAF0 },
  { "forestgreen", 0x228B22 },
  { "fuchsia", 0xFF00FF },
  { "gainsboro", 0xDCDCDC },
  { "ghostwhite", 0xF8F8FF },
  { "gold", 0xFFD700 },
  { "goldenrod", 0xDAA520 },
  { "gray", 0x808080 },
  { "green", 0x008000 },
  { "greenyellow", 0xADFF2F },
  { "grey", 0x808080 },
  { "honeydew", 0xF0FFF0 },
  { "hotpink", 0xFF69B4 },
  { "indianred", 0xCD5C5C },
  { "indigo", 0x4B0082 },
  { "ivory", 0xFFFFF0 },
  { "khaki", 0xF0E68C },
  { "lavender", 0xE6E6FA },
  { "lavenderblush", 0xFFF0F5 },
  { "lawngreen", 0x7CFC00 },
  { "lemonchiffon", 0xFFFACD },
  { "lightblue", 0xADD8E6 },
  { "lightcoral", 0xF08080 },
  { "lightcyan", 0xE0FFFF },
  { "lightgoldenrodyellow", 0xFAFAD2 },
  { "lightgray", 0xD3D3D3 },
  { "lightgreen", 0x90EE90 },
  { "lightgrey", 0xD3D3D3 },
  { "lightpink", 0xFFB6C1 },
  { "lightsalmon", 0xFFA07A },
  { "lightseagreen", 0x20B2AA },
  { "lightskyblue", 0x87CEFA },
  { "lightslategray", 0x778899 },
  { "lightslategrey", 0x778899 },
  { "lightsteelblue", 0xB0C4DE },
  { "lightyellow", 0xFFFFE0 },
  { "lime", 0x00FF00 },
  { "limegreen", 0x32CD32 },
  { "linen", 0xFAF0E6 },
  { "magenta", 0xFF00FF },
  { "maroon", 0x800000 },
  { "mediumaquamarine", 0x66CDAA },
  { "mediumblue", 0x0000CD },
  { "mediumorchid", 0xBA55D3 },
  { "mediumpurple", 0x9370DB },
  { "mediumseagreen", 0x3CB371 },
  { "mediumslateblue", 0x7B68EE },
  { "mediumspringgreen", 0x00FA9A },
  { "mediumturquoise", 0x48D1CC },
  { "mediumvioletred", 0xC71585 },
  { "midnightblue", 0x191970 },
  { "mintcream", 0xF5FFFA },
  { "mistyrose", 0xFFE4E1 },
  { "moccasin", 0xFFE4B5 },
  { "navajowhite", 0xFFDEAD },
  { "navy", 0x000080 },
  { "oldlace", 0xFDF5E6 },
  { "olive", 0x808000 },
  { "olivedrab", 0x6B8E23 },
  { "orange", 0xFFA500 },
  { "orangered", 0xFF4500 },
  { "orchid", 0xDA70D6 },
  { "palegoldenrod", 0xEEE8AA },
  { "palegreen", 0x98FB98 },
  { "paleturquoise", 0xAFEEEE },
  { "palevioletred", 0xDB7093 },
  { "papayawhip", 0xFFEFD5 },
  { "peachpuff", 0xFFDAB9 },
  { "peru", 0xCD853F },
  { "pink", 0xFFC0CB },
  { "plum", 0xDDA0DD },
  { "powderblue", 0xB0E0E6 },
  { "purple", 0x800080 },
  { "rebeccapurple", 0x663399 },
  { "red", 0xFF0000 },
  { "rosybrown", 0xBC8F8F },
  { "royalblue", 0x4169E1 },
  { "saddlebrown", 0x8B4513 },
  { "salmon", 0xFA8072 },
  { "sandybrown", 0xF4A460 },
  { "seagreen", 0x2E8B57 },
  { "seashell", 0xFFF5EE },
  { "sienna", 0xA0522D },
  { "silver", 0xC0C0C0 },
  { "skyblue", 0x87CEEB },
  { "slateblue", 0x6A5ACD },
  { "slategray", 0x708090 },
  { "slategrey", 0x708090 },
  { "snow", 0xFFFAFA },
  { "springgreen", 0x00FF7F },
  { "steelblue", 0x4682B4 },
  { "tan", 0xD2B48C },
  { "teal", 0x008080 },
  { "thistle", 0xD8BFD8 },
  { "tomato", 0xFF6347 },
  { "turquoise", 0x40E0D0 },
  { "violet", 0xEE82EE },
  { "wheat", 0xF5DEB3 },
  { "white", 0xFFFFFF },
  { "whitesmoke", 0xF5F5F5 },
  { "yellow", 0xFFFF00 },
  { "yellowgreen", 0x9ACD32 },
};

/* ---- formats ------------------------------------------------------------ */

static const struct
{
  const gchar *id;
  const gchar *label;
} formats[COLOR_N_FORMATS] = {
  [COLOR_HEX] = { "hex", "HEX" },
  [COLOR_RGB] = { "rgb", "RGB" },
  [COLOR_HSL] = { "hsl", "HSL" },
  [COLOR_HSV] = { "hsv", "HSV" },
  [COLOR_CMYK] = { "cmyk", "CMYK" },
  [COLOR_DECIMAL] = { "decimal", "Decimal" },
  [COLOR_FLOAT] = { "float", "Float" },
  [COLOR_CODE] = { "code", "0x" },
  [COLOR_NAME] = { "name", "CSS name" },
};

const gchar *
color_format_id (ColorFormat format)
{
  return format < COLOR_N_FORMATS ? formats[format].id : NULL;
}

const gchar *
color_format_label (ColorFormat format)
{
  return format < COLOR_N_FORMATS ? formats[format].label : NULL;
}

gboolean
color_format_from_id (const gchar *id, ColorFormat *format)
{
  guint i;

  if (id == NULL)
    return FALSE;
  for (i = 0; i < COLOR_N_FORMATS; i++)
    if (g_ascii_strcasecmp (id, formats[i].id) == 0)
      {
        *format = i;
        return TRUE;
      }
  return FALSE;
}

/* ---- conversions -------------------------------------------------------- */

static gdouble
clamp01 (gdouble v)
{
  if (!(v > 0.0))   /* NaN too */
    return 0.0;
  return v > 1.0 ? 1.0 : v;
}

static guint8
to_byte (gdouble v)
{
  return (guint8) floor (clamp01 (v) * 255.0 + 0.5);
}

void
color_to_bytes (const Color *color, guint8 rgb[3])
{
  rgb[0] = to_byte (color->r);
  rgb[1] = to_byte (color->g);
  rgb[2] = to_byte (color->b);
}

void
color_from_bytes (Color *color, guint8 r, guint8 g, guint8 b)
{
  color->r = r / 255.0;
  color->g = g / 255.0;
  color->b = b / 255.0;
  color->a = 1.0;
}

/* The hue of a color that has one, in degrees. */
static gdouble
hue_of (gdouble r, gdouble g, gdouble b, gdouble max, gdouble delta)
{
  gdouble h;

  if (delta <= 0.0)
    return 0.0;
  if (max == r)
    h = (g - b) / delta;
  else if (max == g)
    h = 2.0 + (b - r) / delta;
  else
    h = 4.0 + (r - g) / delta;
  h *= 60.0;
  if (h < 0.0)
    h += 360.0;
  return h;
}

void
color_to_hsv (const Color *color, gdouble *h, gdouble *s, gdouble *v)
{
  gdouble max = MAX (color->r, MAX (color->g, color->b));
  gdouble min = MIN (color->r, MIN (color->g, color->b));

  *h = hue_of (color->r, color->g, color->b, max, max - min);
  *s = max > 0.0 ? (max - min) / max : 0.0;
  *v = max;
}

void
color_from_hsv (Color *color, gdouble h, gdouble s, gdouble v)
{
  gdouble f, p, q, t;
  gint    sector;

  h = fmod (h, 360.0);
  if (h < 0.0)
    h += 360.0;
  s = clamp01 (s);
  v = clamp01 (v);
  h /= 60.0;
  sector = (gint) floor (h) % 6;
  f = h - floor (h);
  p = v * (1.0 - s);
  q = v * (1.0 - s * f);
  t = v * (1.0 - s * (1.0 - f));
  switch (sector)
    {
    case 0: color->r = v; color->g = t; color->b = p; break;
    case 1: color->r = q; color->g = v; color->b = p; break;
    case 2: color->r = p; color->g = v; color->b = t; break;
    case 3: color->r = p; color->g = q; color->b = v; break;
    case 4: color->r = t; color->g = p; color->b = v; break;
    default: color->r = v; color->g = p; color->b = q; break;
    }
}

void
color_to_hsl (const Color *color, gdouble *h, gdouble *s, gdouble *l)
{
  gdouble max = MAX (color->r, MAX (color->g, color->b));
  gdouble min = MIN (color->r, MIN (color->g, color->b));
  gdouble delta = max - min;

  *h = hue_of (color->r, color->g, color->b, max, delta);
  *l = (max + min) / 2.0;
  if (delta <= 0.0)
    *s = 0.0;
  else
    *s = delta / (1.0 - fabs (2.0 * *l - 1.0));
}

void
color_from_hsl (Color *color, gdouble h, gdouble s, gdouble l)
{
  gdouble v;

  s = clamp01 (s);
  l = clamp01 (l);
  /* Through HSV: the same hue, another way of saying how light. */
  v = l + s * MIN (l, 1.0 - l);
  color_from_hsv (color, h, v > 0.0 ? 2.0 * (1.0 - l / v) : 0.0, v);
}

gboolean
color_is_light (const Color *color)
{
  /* The luma of the picture, good enough to choose between two inks. */
  return 0.299 * color->r + 0.587 * color->g + 0.114 * color->b > 0.6;
}

const gchar *
color_nearest_name (const Color *color, gboolean *exact)
{
  guint8  rgb[3];
  guint   i, best = 0;
  gdouble best_distance = G_MAXDOUBLE;

  color_to_bytes (color, rgb);
  for (i = 0; i < G_N_ELEMENTS (names); i++)
    {
      gint    r = (names[i].rgb >> 16) & 0xFF;
      gint    g = (names[i].rgb >> 8) & 0xFF;
      gint    b = names[i].rgb & 0xFF;
      /* "Redmean": closer to what the eye calls near than plain RGB. */
      gdouble mean = (rgb[0] + r) / 2.0;
      gdouble dr = rgb[0] - r, dg = rgb[1] - g, db = rgb[2] - b;
      gdouble distance = (2.0 + mean / 256.0) * dr * dr + 4.0 * dg * dg +
                         (2.0 + (255.0 - mean) / 256.0) * db * db;

      if (distance < best_distance)
        {
          best_distance = distance;
          best = i;
        }
    }
  if (exact != NULL)
    *exact = best_distance == 0.0;
  return names[best].name;
}

/* ---- writing ------------------------------------------------------------ */

/* A number with at most `decimals` digits after the point, without the
 * zeros nobody needs, and with a point whatever the language. */
static const gchar *
number (gchar buffer[G_ASCII_DTOSTR_BUF_SIZE], gdouble value, gint decimals)
{
  gchar format[8];
  gchar *end;

  g_snprintf (format, sizeof format, "%%.%df", decimals);
  g_ascii_formatd (buffer, G_ASCII_DTOSTR_BUF_SIZE, format, value);
  if (strchr (buffer, '.') != NULL)
    {
      end = buffer + strlen (buffer) - 1;
      while (*end == '0')
        *end-- = '\0';
      if (*end == '.')
        *end = '\0';
    }
  if (g_str_equal (buffer, "-0"))
    strcpy (buffer, "0");
  return buffer;
}

static gint
rounded (gdouble value)
{
  return (gint) floor (value + 0.5);
}

gchar *
color_format (const Color *color, ColorFormat format)
{
  guint8   rgb[3];
  Color    shown;
  gdouble  h, s, x;
  gboolean opaque = to_byte (color->a) == 255;
  gchar    a[G_ASCII_DTOSTR_BUF_SIZE];
  gchar    n1[G_ASCII_DTOSTR_BUF_SIZE], n2[G_ASCII_DTOSTR_BUF_SIZE],
           n3[G_ASCII_DTOSTR_BUF_SIZE];

  /* Every format says the color the screen shows: the one of the bytes. */
  color_to_bytes (color, rgb);
  color_from_bytes (&shown, rgb[0], rgb[1], rgb[2]);
  number (a, clamp01 (color->a), 2);

  switch (format)
    {
    case COLOR_HEX:
      if (opaque)
        return g_strdup_printf ("#%02X%02X%02X", rgb[0], rgb[1], rgb[2]);
      return g_strdup_printf ("#%02X%02X%02X%02X", rgb[0], rgb[1], rgb[2],
                              to_byte (color->a));
    case COLOR_CODE:
      if (opaque)
        return g_strdup_printf ("0x%02X%02X%02X", rgb[0], rgb[1], rgb[2]);
      return g_strdup_printf ("0x%02X%02X%02X%02X", rgb[0], rgb[1], rgb[2],
                              to_byte (color->a));
    case COLOR_RGB:
      if (opaque)
        return g_strdup_printf ("rgb(%d, %d, %d)", rgb[0], rgb[1], rgb[2]);
      return g_strdup_printf ("rgba(%d, %d, %d, %s)", rgb[0], rgb[1], rgb[2],
                              a);
    case COLOR_HSL:
      color_to_hsl (&shown, &h, &s, &x);
      if (opaque)
        return g_strdup_printf ("hsl(%d, %d%%, %d%%)", rounded (h) % 360,
                                rounded (s * 100), rounded (x * 100));
      return g_strdup_printf ("hsla(%d, %d%%, %d%%, %s)", rounded (h) % 360,
                              rounded (s * 100), rounded (x * 100), a);
    case COLOR_HSV:
      color_to_hsv (&shown, &h, &s, &x);
      return g_strdup_printf ("hsv(%d, %d%%, %d%%)", rounded (h) % 360,
                              rounded (s * 100), rounded (x * 100));
    case COLOR_CMYK:
      {
        gdouble k = 1.0 - MAX (shown.r, MAX (shown.g, shown.b));
        gdouble c = 0, m = 0, y = 0;

        if (k < 1.0)
          {
            c = (1.0 - shown.r - k) / (1.0 - k);
            m = (1.0 - shown.g - k) / (1.0 - k);
            y = (1.0 - shown.b - k) / (1.0 - k);
          }
        return g_strdup_printf ("cmyk(%d%%, %d%%, %d%%, %d%%)",
                                rounded (c * 100), rounded (m * 100),
                                rounded (y * 100), rounded (k * 100));
      }
    case COLOR_DECIMAL:
      if (opaque)
        return g_strdup_printf ("%d, %d, %d", rgb[0], rgb[1], rgb[2]);
      return g_strdup_printf ("%d, %d, %d, %d", rgb[0], rgb[1], rgb[2],
                              to_byte (color->a));
    case COLOR_FLOAT:
      number (n1, shown.r, 3);
      number (n2, shown.g, 3);
      number (n3, shown.b, 3);
      if (opaque)
        return g_strdup_printf ("%s, %s, %s", n1, n2, n3);
      return g_strdup_printf ("%s, %s, %s, %s", n1, n2, n3, a);
    case COLOR_NAME:
      return g_strdup (color_nearest_name (color, NULL));
    default:
      return NULL;
    }
}

/* ---- reading ------------------------------------------------------------ */

static gboolean
parse_hex (const gchar *digits, gboolean bare, Color *color)
{
  gsize  n = strlen (digits), i;
  guint  v[8];

  for (i = 0; i < n; i++)
    {
      if (i >= 8 || !g_ascii_isxdigit (digits[i]))
        return FALSE;
      v[i] = g_ascii_xdigit_value (digits[i]);
    }
  /* Without "#" in front, four digits are more likely a number. */
  if (n == 3 || (n == 4 && !bare))
    {
      color->r = (v[0] * 17) / 255.0;
      color->g = (v[1] * 17) / 255.0;
      color->b = (v[2] * 17) / 255.0;
      color->a = n == 4 ? (v[3] * 17) / 255.0 : 1.0;
      return TRUE;
    }
  if (n == 6 || n == 8)
    {
      color->r = (v[0] * 16 + v[1]) / 255.0;
      color->g = (v[2] * 16 + v[3]) / 255.0;
      color->b = (v[4] * 16 + v[5]) / 255.0;
      color->a = n == 8 ? (v[6] * 16 + v[7]) / 255.0 : 1.0;
      return TRUE;
    }
  return FALSE;
}

typedef struct
{
  gdouble  value;
  gboolean percent;
  gboolean fraction;  /* written with a point */
} Number;

/* The numbers of "58, 123 213 / 80%": up to `max`, parted by commas,
 * spaces or a slash. -1 if there is anything else. */
static gint
parse_numbers (const gchar *text, Number *numbers, gint max)
{
  gint n = 0;

  for (;;)
    {
      gchar *end;

      while (*text == ' ' || *text == ',' || *text == '/' || *text == '\t')
        text++;
      if (*text == '\0')
        return n;
      if (n == max)
        return -1;
      numbers[n].value = g_ascii_strtod (text, &end);
      if (end == text || !isfinite (numbers[n].value))
        return -1;
      numbers[n].fraction = memchr (text, '.', end - text) != NULL;
      numbers[n].percent = *end == '%';
      if (numbers[n].percent)
        end++;
      else if (g_str_has_prefix (end, "deg"))
        end += 3;
      else if (*end == '\xC2' && end[1] == '\xB0')   /* the degree sign */
        end += 2;
      if (*end != '\0' && *end != ' ' && *end != ',' && *end != '/' &&
          *end != '\t')
        return -1;
      text = end;
      n++;
    }
}

/* A part of a whole: "65%" or "0.65", and "65" where percent is the habit. */
static gdouble
share (const Number *n, gboolean percent_habit)
{
  if (n->percent || (percent_habit && (n->value > 1.0 || !n->fraction)))
    return clamp01 (n->value / 100.0);
  return clamp01 (n->value);
}

static gboolean
parse_function (const gchar *name, const gchar *arguments, Color *color)
{
  Number   n[5];
  gint     count = parse_numbers (arguments, n, 5);
  Color    c = { 0, 0, 0, 1 };
  gboolean ok = FALSE;

  if (g_str_equal (name, "rgb") || g_str_equal (name, "rgba"))
    {
      if (count != 3 && count != 4)
        return FALSE;
      c.r = n[0].percent ? clamp01 (n[0].value / 100) : clamp01 (n[0].value / 255);
      c.g = n[1].percent ? clamp01 (n[1].value / 100) : clamp01 (n[1].value / 255);
      c.b = n[2].percent ? clamp01 (n[2].value / 100) : clamp01 (n[2].value / 255);
      ok = TRUE;
    }
  else if (g_str_equal (name, "hsl") || g_str_equal (name, "hsla"))
    {
      if (count != 3 && count != 4)
        return FALSE;
      color_from_hsl (&c, n[0].value, share (&n[1], TRUE), share (&n[2], TRUE));
      ok = TRUE;
    }
  else if (g_str_equal (name, "hsv") || g_str_equal (name, "hsva") ||
           g_str_equal (name, "hsb"))
    {
      if (count != 3 && count != 4)
        return FALSE;
      color_from_hsv (&c, n[0].value, share (&n[1], TRUE), share (&n[2], TRUE));
      ok = TRUE;
    }
  else if (g_str_equal (name, "cmyk"))
    {
      gdouble k;

      if (count != 4)
        return FALSE;
      k = share (&n[3], TRUE);
      c.r = (1.0 - share (&n[0], TRUE)) * (1.0 - k);
      c.g = (1.0 - share (&n[1], TRUE)) * (1.0 - k);
      c.b = (1.0 - share (&n[2], TRUE)) * (1.0 - k);
      *color = c;
      return TRUE;
    }
  if (!ok)
    return FALSE;
  if (count == 4)
    c.a = share (&n[3], FALSE);
  *color = c;
  return TRUE;
}

/* "58, 123, 213" as bytes, "0.227, 0.482, 0.835" as parts of one; a fourth
 * number is the opacity, in the same measure. */
static gboolean
parse_plain_numbers (const gchar *text, Color *color)
{
  Number   n[4];
  gint     count = parse_numbers (text, n, 4), i;
  gboolean fractions = FALSE;
  gdouble  v[4] = { 0, 0, 0, 1 };

  if (count != 3 && count != 4)
    return FALSE;
  for (i = 0; i < count; i++)
    {
      if (n[i].percent || n[i].value < 0.0 || n[i].value > 255.0)
        return FALSE;
      fractions |= n[i].fraction;
    }
  for (i = 0; i < count; i++)
    {
      if (fractions && n[i].value > 1.0)
        return FALSE;
      v[i] = fractions ? n[i].value : n[i].value / 255.0;
    }
  color->r = v[0];
  color->g = v[1];
  color->b = v[2];
  color->a = v[3];
  return TRUE;
}

gboolean
color_parse (const gchar *text, Color *color)
{
  gchar    *clean, *open;
  gboolean  ok = FALSE;
  Color     c;
  guint     i;

  if (text == NULL)
    return FALSE;
  clean = g_ascii_strdown (text, -1);
  g_strstrip (clean);
  /* Copied from a stylesheet with what ends the line. */
  while (*clean != '\0' && clean[strlen (clean) - 1] == ';')
    {
      clean[strlen (clean) - 1] = '\0';
      g_strchomp (clean);
    }

  open = strchr (clean, '(');
  if (*clean == '\0')
    ;
  else if (*clean == '#')
    ok = parse_hex (clean + 1, FALSE, &c);
  else if (g_str_has_prefix (clean, "0x"))
    ok = parse_hex (clean + 2, FALSE, &c);
  else if (open != NULL)
    {
      gsize length = strlen (clean);

      if (clean[length - 1] == ')')
        {
          clean[length - 1] = '\0';
          *open = '\0';
          g_strchomp (clean);
          ok = parse_function (clean, open + 1, &c);
        }
    }
  else
    {
      for (i = 0; i < G_N_ELEMENTS (names) && !ok; i++)
        if (g_str_equal (clean, names[i].name))
          {
            color_from_bytes (&c, (names[i].rgb >> 16) & 0xFF,
                              (names[i].rgb >> 8) & 0xFF,
                              names[i].rgb & 0xFF);
            ok = TRUE;
          }
      if (!ok)
        ok = parse_hex (clean, TRUE, &c);
      if (!ok)
        ok = parse_plain_numbers (clean, &c);
    }
  g_free (clean);
  if (ok)
    *color = c;
  return ok;
}
