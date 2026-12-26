#!/bin/bash
# pick.sh - picks colors from a screen with a real pointer. On an X server
# nobody sees (Xvfb) a rectangle is painted, its left half #12AB56 and its
# right half #AB1256, meeting between x=649 and x=650: the pointer goes
# there, the button is pressed, and the color taken must be the one of that
# very pixel. Skipped (77) where xvfb-run or xdotool is missing.
#
#   COLOR_BUILD=build tests/pick.sh
set -u
export LC_ALL=C.UTF-8
build=${COLOR_BUILD:-build}
for tool in xvfb-run xdotool; do
  command -v $tool >/dev/null || { echo "no $tool: skipped"; exit 77; }
done
if [ -z "${PICK_INSIDE:-}" ]; then
  export PICK_INSIDE=1
  exec xvfb-run -a -n 300 -s "-screen 0 1000x700x24" "$0" "$@"
fi

work=$(mktemp -d)
trap 'kill $painter ${app:-} 2>/dev/null; rm -rf "$work"' EXIT
export XDG_CONFIG_HOME=$work/config XDG_DATA_HOME=$work/data \
       DBUS_SESSION_BUS_ADDRESS=disabled: GDK_BACKEND=x11 NO_AT_BRIDGE=1 \
       GTK_THEME=Adwaita
recent=$work/config/manzolo-color/recent
failed=0
fail () { echo "FAILED: $*"; failed=1; }

"$build/paint-color" 600 300 100 100 '#12AB56' '#AB1256' & painter=$!
sleep 1

# pick ARGS -- ACTIONS: starts "manzolo-color --print ARGS", waits for it to
# hold the pointer, does ACTIONS with xdotool; the answer in $out, $status.
pick () {
  local args=()
  while [ "$1" != -- ]; do args+=("$1"); shift; done
  shift
  # Never for ever: a picker that does not answer is a failure (124), not
  # a test that hangs.
  timeout 15 "$build/manzolo-color" --print "${args[@]}" \
    >"$work/out" 2>"$work/err" &
  local pid=$!
  sleep 1
  xdotool "$@"
  wait $pid; status=$?
  out=$(cat "$work/out")
}
expect () {   # expect WHAT STATUS OUTPUT
  if [ "$status" != "$2" ] || [ "$out" != "$3" ]; then
    fail "$1: status $status, \"$out\" (expected $2, \"$3\"); $(cat "$work/err")"
  else
    echo "ok: $1 ($3)"
  fi
}

xdotool mousemove 649 350
pick -- click 1
expect "the last pixel of the left half" 0 "#12AB56"

xdotool mousemove 650 350
pick -- click 1
expect "the first pixel of the right half" 0 "#AB1256"

pick --format=rgb -- click 1
expect "the same as RGB" 0 "rgb(171, 18, 86)"

# The pointer moves while choosing: the color is where the button comes up.
xdotool mousemove 10 10
pick -- mousemove 620 320 sleep 0.3 click 1
expect "after moving the pointer" 0 "#12AB56"

# The lens is drawn below and right of the pointer: from (560, 260) it
# covers the rectangle. The pointer jumps under it and the button is
# pressed at once: the color is the screen's, never the lens's own.
xdotool mousemove 560 260
pick -- mousemove 650 350 click 1
expect "where the lens was a moment before" 0 "#AB1256"
xdotool mousemove 560 260
pick -- mousemove 605 305 click 1
expect "where the lens was, on the other color" 0 "#12AB56"

# The corners of the rectangle, a pixel inside and a pixel outside.
xdotool mousemove 600 300
pick -- click 1
expect "the top left corner" 0 "#12AB56"
xdotool mousemove 699 399
pick -- click 1
expect "the bottom right corner" 0 "#AB1256"
xdotool mousemove 700 400
pick -- click 1
expect "just outside the corner" 0 "#000000"

# The corner of the screen, where the lens has pixels to invent.
xdotool mousemove 999 699
pick -- click 1
expect "the corner of the screen" 0 "#000000"

# The arrows move the pointer by one pixel, Return takes.
xdotool mousemove 650 350
pick -- key Left sleep 0.3 key Return
expect "one pixel left with the arrow" 0 "#12AB56"
xdotool mousemove 640 350
pick -- key shift+Right sleep 0.3 key Return
expect "ten pixels right with Shift+arrow" 0 "#AB1256"

# Giving up: Esc, or the right button. No color, status 1.
xdotool mousemove 650 350
pick -- key Escape
expect "Esc gives up" 1 ""
pick -- click 3
expect "the right button gives up" 1 ""

pick --format=html -- sleep 0
expect "an unknown format is refused" 2 ""

# The colors taken are among the last ones, newest first, none twice.
if [ "$(tr '\n' ' ' < "$recent")" != "#AB1256 #12AB56 #000000 " ]; then
  fail "the colors used last are \"$(tr '\n' ' ' < "$recent")\""
else
  echo "ok: the colors used last ($(tr '\n' ' ' < "$recent"))"
fi

# The window: --pick opens it and chooses at once; the color taken is
# kept, and is the one the window starts with the next time.
rm -f "$recent"
xdotool mousemove 630 330
"$build/manzolo-color" --pick >"$work/log" 2>&1 & app=$!
for i in $(seq 50); do
  win=$(xdotool search --name '^Manzolo Color$' 2>/dev/null | head -1)
  [ -n "$win" ] && break
  sleep 0.2
done
[ -n "$win" ] || fail "the window did not open: $(cat "$work/log")"
sleep 1
xdotool click 1
sleep 1
[ "$(cat "$recent" 2>/dev/null)" = "#12AB56" ] ||
  fail "picked from the window: \"$(cat "$recent" 2>/dev/null)\""
grep -q '^last=#12AB56$' "$work/config/manzolo-color/settings.ini" ||
  fail "the color picked is not in the settings"
kill -0 $app 2>/dev/null || fail "the window closed after picking"
# Again, with the key of the window this time (Ctrl+P), then Esc: nothing
# changes.
xdotool windowfocus "$win" 2>/dev/null
xdotool mousemove 660 330 key ctrl+p
sleep 1
xdotool key Escape
sleep 0.5
[ "$(cat "$recent" 2>/dev/null)" = "#12AB56" ] ||
  fail "Esc after Ctrl+P changed the colors: \"$(cat "$recent")\""
xdotool key ctrl+p
sleep 1
xdotool click 1
sleep 1
[ "$(tr '\n' ' ' < "$recent")" = "#AB1256 #12AB56 " ] ||
  fail "picked with Ctrl+P: \"$(tr '\n' ' ' < "$recent")\""
if grep -E 'CRITICAL|WARNING' "$work/log"; then
  fail "the window complained"
fi
[ $failed = 0 ] && echo "ok: the window picks, with --pick and with Ctrl+P"
exit $failed
