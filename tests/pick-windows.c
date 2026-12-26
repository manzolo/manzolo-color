/* pick-windows.c - picks colors from the real screen of Windows with the
 * real pointer (SendInput). A rectangle is painted, its left half #12AB56
 * and its right half #AB1256: the color taken must be the one of the very
 * pixel under the pointer.
 *
 *   pick-windows PATH\\TO\\manzolo-color.exe
 *
 * It needs the desktop of a user logged in. Win32 only, so that it can try
 * the program of the zip on a computer without MSYS2.
 */
#include <stdio.h>
#include <string.h>
#include <windows.h>

#define X 300
#define Y 300
#define SIZE 100

static const char *program;
static int         failed;

static LRESULT CALLBACK
paint (HWND window, UINT message, WPARAM w, LPARAM l)
{
  if (message == WM_PAINT)
    {
      PAINTSTRUCT ps;
      HDC         dc = BeginPaint (window, &ps);
      RECT        left = { 0, 0, SIZE / 2, SIZE };
      RECT        right = { SIZE / 2, 0, SIZE, SIZE };
      HBRUSH      a = CreateSolidBrush (RGB (0x12, 0xAB, 0x56));
      HBRUSH      b = CreateSolidBrush (RGB (0xAB, 0x12, 0x56));

      FillRect (dc, &left, a);
      FillRect (dc, &right, b);
      DeleteObject (a);
      DeleteObject (b);
      EndPaint (window, &ps);
      return 0;
    }
  if (message == WM_LBUTTONDOWN || message == WM_LBUTTONUP)
    {
      printf ("FAILED: the click reached the window under the pointer\n");
      failed = 1;
    }
  return DefWindowProc (window, message, w, l);
}

/* Waits, painting when asked. */
static void
pump (DWORD ms)
{
  DWORD end = GetTickCount () + ms;
  MSG   message;

  while ((int) (end - GetTickCount ()) > 0)
    {
      while (PeekMessage (&message, NULL, 0, 0, PM_REMOVE))
        DispatchMessage (&message);
      Sleep (10);
    }
}

static void
button (DWORD down, DWORD up)
{
  INPUT input[2];

  memset (input, 0, sizeof input);
  input[0].type = input[1].type = INPUT_MOUSE;
  input[0].mi.dwFlags = down;
  input[1].mi.dwFlags = up;
  if (SendInput (2, input, sizeof (INPUT)) != 2)
    printf ("SendInput refused (%lu)\n", GetLastError ());
}

static void
press (WORD key)
{
  INPUT input[2];

  memset (input, 0, sizeof input);
  input[0].type = input[1].type = INPUT_KEYBOARD;
  input[0].ki.wVk = input[1].ki.wVk = key;
  input[1].ki.dwFlags = KEYEVENTF_KEYUP;
  if (key == VK_LEFT || key == VK_RIGHT)
    {
      input[0].ki.dwFlags |= KEYEVENTF_EXTENDEDKEY;
      input[1].ki.dwFlags |= KEYEVENTF_EXTENDEDKEY;
    }
  SendInput (2, input, sizeof (INPUT));
}

/* Starts "manzolo-color --print OPTIONS" with the pointer at (x, y), jumps
 * to (x2, y2) if x2 >= 0, does `action`, compares the answer. */
static void
check (const char *what, const char *options, int x, int y, int x2, int y2,
       const char *action, DWORD want_status, const char *want)
{
  char                command[1024], file[MAX_PATH], folder[MAX_PATH];
  char                out[256] = "";
  SECURITY_ATTRIBUTES inherit = { sizeof inherit, NULL, TRUE };
  STARTUPINFO         start = { sizeof start };
  PROCESS_INFORMATION process;
  HANDLE              output;
  DWORD               status = 999, got = 0;
  const char         *a;

  GetTempPath (sizeof folder, folder);
  GetTempFileName (folder, "mzc", 0, file);
  output = CreateFile (file, GENERIC_WRITE, FILE_SHARE_READ, &inherit,
                       CREATE_ALWAYS, 0, NULL);
  start.dwFlags = STARTF_USESTDHANDLES;
  start.hStdOutput = start.hStdError = output;
  snprintf (command, sizeof command, "\"%s\" --print %s", program, options);
  SetCursorPos (x, y);
  if (!CreateProcess (NULL, command, NULL, NULL, TRUE, 0, NULL, NULL, &start,
                      &process))
    {
      printf ("FAILED: cannot start %s (%lu)\n", program, GetLastError ());
      failed = 1;
      return;
    }
  CloseHandle (output);
  WaitForInputIdle (process.hProcess, 20000);
  pump (3000);
  if (x2 >= 0)
    SetCursorPos (x2, y2);
  for (a = action; *a != 0; a++)
    {
      switch (*a)
        {
        case 'c': button (MOUSEEVENTF_LEFTDOWN, MOUSEEVENTF_LEFTUP); break;
        case 'r': button (MOUSEEVENTF_RIGHTDOWN, MOUSEEVENTF_RIGHTUP); break;
        case 'e': press (VK_ESCAPE); break;
        case 'n': press (VK_RETURN); break;
        case 'l': press (VK_LEFT); break;
        }
      pump (200);
    }
  if (WaitForSingleObject (process.hProcess, 8000) != WAIT_OBJECT_0)
    TerminateProcess (process.hProcess, 124);
  WaitForSingleObject (process.hProcess, 2000);
  GetExitCodeProcess (process.hProcess, &status);
  CloseHandle (process.hProcess);
  CloseHandle (process.hThread);
  output = CreateFile (file, GENERIC_READ, FILE_SHARE_READ, NULL,
                       OPEN_EXISTING, 0, NULL);
  ReadFile (output, out, sizeof out - 1, &got, NULL);
  CloseHandle (output);
  DeleteFile (file);
  out[got] = 0;
  out[strcspn (out, "\r\n")] = 0;
  if (status != want_status || strcmp (out, want) != 0)
    {
      printf ("FAILED: %s: status %lu, \"%s\" (expected %lu, \"%s\")\n",
              what, status, out, want_status, want);
      failed = 1;
    }
  else
    printf ("ok: %s (%lu %s)\n", what, status, out);
}

int
main (int argc, char **argv)
{
  WNDCLASS class = { 0 };
  HWND     window;
  HDC      screen;
  COLORREF seen;

  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc != 2)
    return 2;
  program = argv[1];
  SetProcessDpiAwarenessContext (DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  class.lpfnWndProc = paint;
  class.hInstance = GetModuleHandle (NULL);
  class.lpszClassName = "paint";
  RegisterClass (&class);
  window = CreateWindowEx (WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
                           "paint", "", WS_POPUP, X, Y, SIZE, SIZE, NULL, NULL,
                           class.hInstance, NULL);
  ShowWindow (window, SW_SHOWNOACTIVATE);
  pump (1000);
  /* Is there a screen at all, and is it ours? */
  screen = GetDC (NULL);
  seen = GetPixel (screen, X + 10, Y + 10);
  ReleaseDC (NULL, screen);
  if (seen != RGB (0x12, 0xAB, 0x56))
    {
      printf ("FAILED: no desktop to try on (pixel %06lx)\n", seen);
      return 1;
    }
  printf ("scale of the monitor: %u%%\n", GetDpiForWindow (window) * 100 / 96);

  check ("the last pixel of the left half", "", X + 49, Y + 50, -1, 0, "c",
         0, "#12AB56");
  check ("the first pixel of the right half, as RGB", "--format=rgb", X + 50,
         Y + 50, -1, 0, "c", 0, "rgb(171, 18, 86)");
  check ("the top left corner", "", X, Y, -1, 0, "c", 0, "#12AB56");
  check ("the bottom right corner", "", X + 99, Y + 99, -1, 0, "c", 0,
         "#AB1256");
  check ("where the lens was a moment before", "", X - 40, Y - 40, X + 60,
         Y + 60, "c", 0, "#AB1256");
  check ("one pixel left with the arrow", "", X + 50, Y + 50, -1, 0, "ln", 0,
         "#12AB56");
  check ("Esc gives up", "", X + 50, Y + 50, -1, 0, "e", 1, "");
  check ("the right button gives up", "", X + 50, Y + 50, -1, 0, "r", 1, "");
  return failed;
}
