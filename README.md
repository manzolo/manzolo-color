# Manzolo Color

A small color picker for Linux and Windows, written in C with GTK3: choose a color,
type one, or **take it from any point of the screen with the mouse**, and
copy it in the notation you need.

![The window: the color, its notations, the colors used last](docs/screenshots/window.png)

## What it does

- **Pick from Screen** (the button, or Ctrl+P): click anywhere on the
  screen and that pixel's color is yours. Esc or the right button gives up.
  The color taken is copied at once, in the notation you copied last (HEX
  to begin with).
- **Every notation, ready to copy**: one click on the icon at the end of
  the line.

  | | |
  |---|---|
  | HEX | `#3A7BD5` |
  | RGB | `rgb(58, 123, 213)` |
  | HSL | `hsl(215, 65%, 53%)` |
  | HSV | `hsv(215, 73%, 84%)` |
  | CMYK | `cmyk(73%, 42%, 0%, 16%)` |
  | Decimal | `58, 123, 213` |
  | Float | `0.227, 0.482, 0.835` |
  | 0x | `0x3A7BD5` |
  | CSS name | `royalblue` (the nearest, or the exact one) |

  With the opacity below 100 the notations that can say it do:
  `#3A7BD5CC`, `rgba(58, 123, 213, 0.8)`, `hsla(…)`.
- **Type or paste a color** in any of those notations (and `#abc`,
  `rgb(30 144 255 / 50%)`, `tomato`…), then Enter.
- **By hand**: saturation and brightness on the plane, hue on the bar,
  opacity on the slider.
- **Favorites**: the star next to the color (or Ctrl+D) keeps it; a click
  takes it back, the right button removes it. They stay until you remove
  them.
- **The colors used last** (picked, typed or copied) stay at the bottom, a
  click away, also after closing.

## Picking from the screen: Wayland, X11, Windows

On **Wayland** a program may not look at the screen, so the desktop does
it: the program asks the desktop portal (`org.freedesktop.portal.Screenshot`,
`PickColor`) and the desktop shows its own pointer. It needs
`xdg-desktop-portal` with a backend that can pick colors. Where there is
none, the program says so.

On **X11** the program does it itself: the pointer becomes a cross and a
lens follows it, showing the pixels around it enlarged and the code of the
one in the middle. The arrow keys move the pointer one pixel at a time
(ten with Shift), Enter or Space takes the color.

![The lens on X11, with the code of the pixel in the middle](docs/screenshots/lens.png)

On **Windows** (10 and 11) it works as on X11, with the same lens and keys.
Over the window of a program run as administrator Windows does not pass the
click on: pick with Enter, or run this one as administrator too.

## From a terminal or a script

```sh
manzolo-color --pick                  # the window, picking at once
manzolo-color --print                 # no window: pick, print "#3A7BD5", end
manzolo-color --print --format=rgb    # hex, rgb, hsl, hsv, cmyk, decimal,
                                      # float, code, name
```

`--print` ends with 0 if a color was taken, 1 if you gave up, 2 if it
could not be done. `--pick` is handy behind a key of the desktop.

## Install

The packages are in the [releases](https://github.com/manzolo/manzolo-color/releases):
`.deb` (Debian 13, Ubuntu 26.04), `.rpm` (Fedora), `.pkg.tar.zst` (Arch) and
a zip for Windows, to unpack anywhere: start `bin\manzolo-color.exe`.

## Build

```sh
sudo apt install build-essential meson ninja-build libgtk-3-dev
make build      # compile into ./build
make test       # run the tests
make run        # start it
make install    # under /usr/local (PREFIX=... for elsewhere)
make deb        # a Debian package, built in a clean Debian 13 container
```

## Tests

- `tests/test-color.c`, `tests/test-history.c`: notations with known
  answers (computed apart, with Python), reading, the list of the last
  colors. No display needed.
- `tests/pick.sh`: a real pointer on a screen nobody sees (Xvfb, xdotool).
  A rectangle is painted in two known colors and the color must be the one
  of the very pixel under the pointer, at the border between the two, at
  the corners, where the lens was a moment before.
- `tests/favorites.sh`: adding, taking and removing favorites in the real
  window, with keys and clicks.
- `tests/portal.sh`: the Wayland way, with a portal of the tests' own
  (`tests/fake-portal.c`) on a session bus of the tests' own: a color,
  giving up, a desktop that cannot, no portal at all.

- `tests/pick-windows.c`: the same as `pick.sh` on the real screen of
  Windows.

`pick.sh`, `favorites.sh` and `portal.sh` are skipped where Xvfb, xdotool or dbus-daemon is missing;
`packaging/ci-test.sh` runs them all in a clean Debian 13 container.

## Files

The colors used last are in `~/.config/manzolo-color/recent` and the
favorites in `~/.config/manzolo-color/favorites`, one color per line; the last color and the notation copied last in
`~/.config/manzolo-color/settings.ini`.

## Not there

- Several palettes with a name each; a contrast checker.

MIT license.
