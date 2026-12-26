/* picker-win32.c - picking a color from the screen on Windows.
 *
 * A window cannot hold the mouse outside of itself there, so the program
 * listens to mouse and keyboard before the other programs do (the
 * low-level hooks), keeps for itself the click that chooses, and reads the
 * pixels of the desktop. The same lens as on X11 follows the pointer.
 * Everything is in real pixels, whatever the scale of each monitor.
 */
#include "picker-win32.h"

#ifdef G_OS_WIN32

#include <gdk/gdkwin32.h>
#include <string.h>
#include <windows.h>

#include "lens.h"

#define LOOK_EVERY 30      /* ms: the lens follows, and the screen changes */
#define SETTLE 120         /* ms for the desktop to be drawn without lens */

typedef struct
{
  HHOOK        mouse, keyboard;
  GtkWidget   *lens, *lens_area;
  Pixel        cells[LENS_CELLS * LENS_CELLS];
  POINT        at;
  guint        timer;
  gboolean     pressed;    /* the button went down after the start */
  gboolean     ending, taken;
  PickerAnswer answer;
  PickerDone   done;
  gpointer     data;
} WinPick;

/* The hooks have no argument of their own. One choice at a time. */
static WinPick *current;

/* The pixels around `at`. Outside of every monitor: black. */
static void
win_read (WinPick *pick)
{
  HDC        screen = GetDC (NULL), memory = CreateCompatibleDC (screen);
  BITMAPINFO info;
  HBITMAP    bitmap;
  void      *bits = NULL;
  gint       half = LENS_CELLS / 2, i, j;

  memset (pick->cells, 0, sizeof pick->cells);
  memset (&info, 0, sizeof info);
  info.bmiHeader.biSize = sizeof info.bmiHeader;
  info.bmiHeader.biWidth = LENS_CELLS;
  info.bmiHeader.biHeight = -LENS_CELLS;   /* the first row on top */
  info.bmiHeader.biPlanes = 1;
  info.bmiHeader.biBitCount = 32;
  info.bmiHeader.biCompression = BI_RGB;
  bitmap = CreateDIBSection (screen, &info, DIB_RGB_COLORS, &bits, NULL, 0);
  if (bitmap != NULL)
    {
      HGDIOBJ before = SelectObject (memory, bitmap);

      BitBlt (memory, 0, 0, LENS_CELLS, LENS_CELLS, screen,
              pick->at.x - half, pick->at.y - half, SRCCOPY);
      GdiFlush ();
      for (j = 0; j < LENS_CELLS; j++)
        for (i = 0; i < LENS_CELLS; i++)
          {
            const guint8 *p = (guint8 *) bits + (j * LENS_CELLS + i) * 4;
            POINT         point = { pick->at.x - half + i,
                                    pick->at.y - half + j };
            guint8       *cell = pick->cells[j * LENS_CELLS + i];

            if (MonitorFromPoint (point, MONITOR_DEFAULTTONULL) == NULL)
              continue;
            cell[0] = p[2];
            cell[1] = p[1];
            cell[2] = p[0];
          }
      SelectObject (memory, before);
      DeleteObject (bitmap);
    }
  DeleteDC (memory);
  ReleaseDC (NULL, screen);
}

/* The lens below and right of the pointer, or where there is room. */
static void
win_place_lens (WinPick *pick)
{
  HWND        window = gdk_win32_window_get_handle (
      gtk_widget_get_window (pick->lens));
  MONITORINFO monitor = { sizeof monitor };
  RECT        rect;
  gint        width, height, x, y;

  GetWindowRect (window, &rect);
  width = rect.right - rect.left;
  height = rect.bottom - rect.top;
  GetMonitorInfo (MonitorFromPoint (pick->at, MONITOR_DEFAULTTONEAREST),
                  &monitor);
  x = pick->at.x + LENS_AWAY;
  y = pick->at.y + LENS_AWAY;
  if (x + width > monitor.rcMonitor.right)
    x = pick->at.x - LENS_AWAY - width;
  if (y + height > monitor.rcMonitor.bottom)
    y = pick->at.y - LENS_AWAY - height;
  SetWindowPos (window, HWND_TOPMOST, x, y, 0, 0,
                SWP_NOSIZE | SWP_NOACTIVATE);
}

static gboolean
win_look (gpointer user_data)
{
  WinPick              *pick = user_data;
  DPI_AWARENESS_CONTEXT before = SetThreadDpiAwarenessContext (
      DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

  if (!pick->ending)
    {
      GetCursorPos (&pick->at);
      win_place_lens (pick);
      win_read (pick);
      gtk_widget_queue_draw (pick->lens_area);
    }
  SetThreadDpiAwarenessContext (before);
  return G_SOURCE_CONTINUE;
}

static gboolean
win_answer (gpointer user_data)
{
  WinPick *pick = user_data;
  Color    color;

  if (pick->taken)
    {
      DPI_AWARENESS_CONTEXT before = SetThreadDpiAwarenessContext (
          DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

      win_read (pick);
      SetThreadDpiAwarenessContext (before);
      lens_color (pick->cells, &color);
    }
  pick->answer (pick->done, pick->data, pick->taken ? &color : NULL, NULL);
  g_free (pick);
  return G_SOURCE_REMOVE;
}

/* Out of the hook: takes everything away, then reads the color with the
 * lens gone from the screen. */
static gboolean
win_end (gpointer user_data)
{
  WinPick *pick = user_data;

  UnhookWindowsHookEx (pick->mouse);
  UnhookWindowsHookEx (pick->keyboard);
  current = NULL;
  g_source_remove (pick->timer);
  gtk_widget_destroy (pick->lens);
  gdk_display_flush (gdk_display_get_default ());
  g_timeout_add (pick->taken ? SETTLE : 0, win_answer, pick);
  return G_SOURCE_REMOVE;
}

static void
win_finish (WinPick *pick, gboolean taken)
{
  if (pick->ending)
    return;
  pick->ending = TRUE;
  pick->taken = taken;
  g_idle_add_full (G_PRIORITY_DEFAULT, win_end, pick, NULL);
}

/* The hooks run in this thread, while it waits for messages. What they
 * answer with 1 no other program sees. */
static LRESULT CALLBACK
win_mouse (int code, WPARAM what, LPARAM info)
{
  WinPick *pick = current;

  if (code == HC_ACTION && pick != NULL)
    {
      const MSLLHOOKSTRUCT *mouse = (const MSLLHOOKSTRUCT *) info;

      switch (what)
        {
        case WM_LBUTTONDOWN:
        case WM_RBUTTONDOWN:
          pick->pressed = TRUE;
          return 1;
        case WM_LBUTTONUP:
        case WM_RBUTTONUP:
          /* The end of a click begun before the choice is not ours. */
          if (!pick->pressed)
            break;
          if (!pick->ending)
            pick->at = mouse->pt;
          win_finish (pick, what == WM_LBUTTONUP);
          return 1;
        default:
          break;
        }
    }
  return CallNextHookEx (NULL, code, what, info);
}

static LRESULT CALLBACK
win_keyboard (int code, WPARAM what, LPARAM info)
{
  WinPick *pick = current;

  if (code == HC_ACTION && pick != NULL)
    {
      const KBDLLHOOKSTRUCT *key = (const KBDLLHOOKSTRUCT *) info;
      gboolean down = what == WM_KEYDOWN || what == WM_SYSKEYDOWN;
      gint     step = (GetAsyncKeyState (VK_SHIFT) & 0x8000) ? 10 : 1;
      gint     dx = 0, dy = 0;

      switch (key->vkCode)
        {
        case VK_ESCAPE:
          if (down)
            win_finish (pick, FALSE);
          return 1;
        case VK_RETURN:
        case VK_SPACE:
          if (down && !pick->ending)
            {
              DPI_AWARENESS_CONTEXT before = SetThreadDpiAwarenessContext (
                  DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

              GetCursorPos (&pick->at);
              SetThreadDpiAwarenessContext (before);
              win_finish (pick, TRUE);
            }
          return 1;
        case VK_LEFT:  dx = -step; break;
        case VK_RIGHT: dx = step; break;
        case VK_UP:    dy = -step; break;
        case VK_DOWN:  dy = step; break;
        default:
          return CallNextHookEx (NULL, code, what, info);
        }
      /* The arrows move the pointer a pixel at a time. */
      if (down && !pick->ending)
        {
          DPI_AWARENESS_CONTEXT before = SetThreadDpiAwarenessContext (
              DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
          POINT at;

          GetCursorPos (&at);
          SetCursorPos (at.x + dx, at.y + dy);
          SetThreadDpiAwarenessContext (before);
        }
      return 1;
    }
  return CallNextHookEx (NULL, code, what, info);
}

void
win32_pick (PickerAnswer answer, PickerDone done, gpointer data)
{
  WinPick  *pick = g_new0 (WinPick, 1);
  HINSTANCE module = GetModuleHandle (NULL);

  pick->answer = answer;
  pick->done = done;
  pick->data = data;
  current = pick;
  pick->mouse = SetWindowsHookEx (WH_MOUSE_LL, win_mouse, module, 0);
  pick->keyboard = SetWindowsHookEx (WH_KEYBOARD_LL, win_keyboard, module, 0);
  if (pick->mouse == NULL || pick->keyboard == NULL)
    {
      if (pick->mouse != NULL)
        UnhookWindowsHookEx (pick->mouse);
      if (pick->keyboard != NULL)
        UnhookWindowsHookEx (pick->keyboard);
      current = NULL;
      g_free (pick);
      answer (done, data, NULL,
              "Windows did not let the program follow the mouse");
      return;
    }
  pick->lens = lens_new (pick->cells, &pick->lens_area);
  gtk_widget_realize (pick->lens);
  win_look (pick);
  gtk_widget_show_all (pick->lens);
  win_look (pick);
  pick->timer = g_timeout_add (LOOK_EVERY, win_look, pick);
}

#endif
