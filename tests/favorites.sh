#!/bin/bash
# favorites.sh - the favorites in the real window, with real keys and clicks,
# on a screen nobody sees (Xvfb). Skipped (77) where xvfb-run or xdotool is
# missing.
#
#   COLOR_BUILD=build tests/favorites.sh
set -u
export LC_ALL=C.UTF-8
build=${COLOR_BUILD:-build}
for tool in xvfb-run xdotool; do
  command -v $tool >/dev/null || { echo "no $tool: skipped"; exit 77; }
done
if [ -z "${FAVORITES_INSIDE:-}" ]; then
  export FAVORITES_INSIDE=1
  exec xvfb-run -a -n 340 -s "-screen 0 900x900x24" "$0" "$@"
fi

work=$(mktemp -d)
trap 'kill ${app:-} 2>/dev/null; rm -rf "$work"' EXIT
export XDG_CONFIG_HOME=$work/config XDG_DATA_HOME=$work/data \
       DBUS_SESSION_BUS_ADDRESS=disabled: GDK_BACKEND=x11 NO_AT_BRIDGE=1 \
       GTK_THEME=Adwaita
folder=$work/config/manzolo-color
mkdir -p "$folder"
failed=0
start () {
  "$build/manzolo-color" >>"$work/log" 2>&1 & app=$!
  win=
  for i in $(seq 50); do
    win=$(xdotool search --name '^Manzolo Color$' 2>/dev/null | head -1)
    [ -n "$win" ] && break
    sleep 0.2
  done
  [ -n "$win" ] || { echo "FAILED: no window: $(cat "$work/log")"; exit 1; }
  sleep 1
  xdotool windowfocus "$win"; sleep 0.3
}
stop () { xdotool key ctrl+q; wait $app; }
is () {   # is WHAT EXPECTED: the favorites on disk
  local got; got=$(tr '\n' ' ' < "$folder/favorites" 2>/dev/null)
  if [ "$got" = "$2" ]; then echo "ok: $1 ($got)"
  else echo "FAILED: $1: \"$got\" (expected \"$2\")"; failed=1; fi
}
click () {   # click BUTTON COLOR: on the first patch of that color
  local at; at=$("$build/find-color" "$2") ||
    { echo "FAILED: $2 is not on the screen"; failed=1; return; }
  xdotool mousemove $at click "$1"; sleep 0.7
}

printf '[color]\nlast=#AB1256\nformat=hex\n' > "$folder/settings.ini"
printf '#12AB56\n#663399\n' > "$folder/favorites"

start
# Side by side, not one under the other.
read -r x1 y1 < <("$build/find-color" '#12AB56')
read -r x2 y2 < <("$build/find-color" '#663399')
if [ "${y1:-a}" = "${y2:-b}" ] && [ "$x1" -lt "$x2" ]; then
  echo "ok: the favorites are in a row"
else
  echo "FAILED: favorites at ${x1:-?},${y1:-?} and ${x2:-?},${y2:-?}"; failed=1
fi
xdotool key ctrl+d; sleep 0.7
is "Ctrl+D keeps the color shown" "#AB1256 #12AB56 #663399 "
xdotool key ctrl+d; sleep 0.7
is "Ctrl+D again takes it out" "#12AB56 #663399 "
click 1 '#12AB56'
stop
if grep -q '^last=#12AB56$' "$folder/settings.ini"; then
  echo "ok: a click on a favorite takes its color"
else
  echo "FAILED: after the click the color is $(grep last "$folder/settings.ini")"
  failed=1
fi
is "they are still there after closing" "#12AB56 #663399 "

start
click 3 '#663399'
is "the right button takes a favorite out" "#12AB56 "
xdotool key ctrl+d; sleep 0.7
is "the last one goes too" ""
stop
if grep -E 'CRITICAL|WARNING' "$work/log"; then
  echo "FAILED: the window complained"; failed=1
fi
exit $failed
