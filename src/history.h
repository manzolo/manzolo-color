/* history.h - a list of colors, newest first, kept in a file: the colors
 * used last, and the favorites. */
#ifndef HISTORY_H
#define HISTORY_H

#include "color.h"

typedef struct _History History;

/* Reads `path` if it is there; keeps at most `max` colors. */
History *history_new (const gchar *path, guint max);
void     history_free (History *history);

/* Puts the color first; one already there moves, it is not repeated.
 * Writes the file: FALSE if that failed. */
gboolean history_add (History *history, const Color *color);
gboolean history_contains (const History *history, const Color *color);
/* Takes the color out, if it is there, and writes the file. */
gboolean history_remove (History *history, const Color *color);
/* TRUE if one more color would push the oldest out. */
gboolean history_is_full (const History *history);
/* Forgets them all, and writes the file. */
gboolean history_clear (History *history);

guint    history_length (const History *history);
/* The i-th color, 0 the newest. FALSE past the end. */
gboolean history_get (const History *history, guint i, Color *color);

#endif
