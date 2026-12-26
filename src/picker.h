/* picker.h - takes the color of a point of the screen, chosen with the
 * mouse. */
#ifndef PICKER_H
#define PICKER_H

#include <gtk/gtk.h>

#include "color.h"

/* Called once when the choice ends: with the color; or with `color` NULL
 * and `error` NULL if the user gave up (Esc, right button); or with
 * `color` NULL and why it could not be done. */
typedef void (*PickerDone) (const Color *color,
                            const gchar *error,
                            gpointer     data);

/* Starts the choice and returns at once. On Wayland the desktop does it
 * (the portal's PickColor); on X11 the program itself, with a lens that
 * follows the pointer. MANZOLO_COLOR_PICKER=portal asks the desktop on X11
 * too. */
void picker_pick (PickerDone done, gpointer data);

/* TRUE between picker_pick() and its answer. */
gboolean picker_busy (void);

#endif
