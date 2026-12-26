/* picker-win32.h - picking a color from the screen on Windows. */
#ifndef PICKER_WIN32_H
#define PICKER_WIN32_H

#include "picker.h"

#ifdef G_OS_WIN32
typedef void (*PickerAnswer) (PickerDone done, gpointer data,
                              const Color *color, const gchar *error);

/* Calls answer (done, data, ...) once, as picker_pick() promises. */
void win32_pick (PickerAnswer answer, PickerDone done, gpointer data);
#endif

#endif
