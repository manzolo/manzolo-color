/* lens.h - the pixels around the pointer, enlarged: what is shown while a
 * color is being chosen, where the program does it by itself. */
#ifndef LENS_H
#define LENS_H

#include <gtk/gtk.h>

#include "color.h"

#define LENS_CELLS 15      /* pixels of the screen across the lens */
#define LENS_ZOOM 8        /* how big each is drawn */
#define LENS_LABEL 24      /* the strip with the color's code */
#define LENS_AWAY 24       /* from the pointer: the lens never under it */

typedef guint8 Pixel[3];

/* A window without borders showing `cells`, LENS_CELLS * LENS_CELLS of
 * them, row by row; not shown yet. `area` is the part to redraw. */
GtkWidget *lens_new (Pixel *cells, GtkWidget **area);

/* The color in the middle: the one that would be taken. */
void lens_color (Pixel *cells, Color *color);

#endif
