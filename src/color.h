/* color.h - a color, the ways of writing it and of reading it back.
 * Nothing here needs a display. */
#ifndef COLOR_H
#define COLOR_H

#include <glib.h>

/* Red, green, blue and opacity, each from 0 to 1. */
typedef struct
{
  gdouble r, g, b, a;
} Color;

typedef enum
{
  COLOR_HEX,      /* #3A7BD5 */
  COLOR_RGB,      /* rgb(58, 123, 213) */
  COLOR_HSL,      /* hsl(215, 65%, 53%) */
  COLOR_HSV,      /* hsv(215, 73%, 84%) */
  COLOR_CMYK,     /* cmyk(73%, 42%, 0%, 16%) */
  COLOR_DECIMAL,  /* 58, 123, 213 */
  COLOR_FLOAT,    /* 0.227, 0.482, 0.835 */
  COLOR_CODE,     /* 0x3A7BD5 */
  COLOR_NAME,     /* the nearest CSS name: royalblue */
  COLOR_N_FORMATS
} ColorFormat;

/* The word for a format in the settings and on the command line ("hex"). */
const gchar *color_format_id (ColorFormat format);
/* What the window calls it ("HEX"). */
const gchar *color_format_label (ColorFormat format);
/* FALSE if there is no format with that id. */
gboolean     color_format_from_id (const gchar *id, ColorFormat *format);

/* The color written in a format; to be freed. A color that is not opaque
 * takes its opacity along where the format has a place for it. */
gchar *color_format (const Color *color, ColorFormat format);

/* Reads any of the formats above (but a name must be exact), the short
 * forms #abc and #abcd, and what CSS allows inside rgb(), hsl(). FALSE,
 * and `color` untouched, if the text is not a color. */
gboolean color_parse (const gchar *text, Color *color);

/* The color as three bytes, as a screen shows it. */
void color_to_bytes (const Color *color, guint8 rgb[3]);
void color_from_bytes (Color *color, guint8 r, guint8 g, guint8 b);

/* Hue in degrees (0 to 360), the rest from 0 to 1. */
void color_to_hsv (const Color *color, gdouble *h, gdouble *s, gdouble *v);
void color_from_hsv (Color *color, gdouble h, gdouble s, gdouble v);
void color_to_hsl (const Color *color, gdouble *h, gdouble *s, gdouble *l);
void color_from_hsl (Color *color, gdouble h, gdouble s, gdouble l);

/* The CSS name closest to the color; `exact` (may be NULL) says whether it
 * is that very color. */
const gchar *color_nearest_name (const Color *color, gboolean *exact);

/* TRUE if black text reads better than white on this color. */
gboolean color_is_light (const Color *color);

#endif
