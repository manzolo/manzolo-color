#!/bin/bash
# portal.sh - picks colors through a desktop portal, as on Wayland. The
# portal is ours (fake-portal), on a session bus of ours that can start no
# service: the real desktop never hears of it. Skipped (77) where
# xvfb-run or dbus-daemon is missing.
#
#   COLOR_BUILD=build tests/portal.sh
set -u
export LC_ALL=C.UTF-8
build=${COLOR_BUILD:-build}
for tool in xvfb-run dbus-daemon; do
  command -v $tool >/dev/null || { echo "no $tool: skipped"; exit 77; }
done
if [ -z "${PORTAL_INSIDE:-}" ]; then
  export PORTAL_INSIDE=1
  exec xvfb-run -a -n 320 -s "-screen 0 800x600x24" "$0" "$@"
fi

work=$(mktemp -d)
trap 'kill ${portal:-} ${bus:-} 2>/dev/null; rm -rf "$work"' EXIT
cat > "$work/bus.conf" <<CONF
<!DOCTYPE busconfig PUBLIC "-//freedesktop//DTD D-Bus Bus Configuration 1.0//EN"
 "http://www.freedesktop.org/standards/dbus/1.0/busconfig.dtd">
<busconfig>
  <type>session</type>
  <listen>unix:dir=$work</listen>
  <auth>EXTERNAL</auth>
  <policy context="default">
    <allow send_destination="*" eavesdrop="true"/>
    <allow eavesdrop="true"/>
    <allow own="*"/>
  </policy>
</busconfig>
CONF
dbus-daemon --config-file="$work/bus.conf" --nofork --print-address \
  >"$work/address" 2>"$work/bus.log" & bus=$!
for i in $(seq 50); do [ -s "$work/address" ] && break; sleep 0.1; done
[ -s "$work/address" ] || { echo "FAILED: no bus: $(cat "$work/bus.log")"; exit 1; }
export DBUS_SESSION_BUS_ADDRESS=$(head -1 "$work/address")
export XDG_CONFIG_HOME=$work/config XDG_DATA_HOME=$work/data \
       GDK_BACKEND=x11 NO_AT_BRIDGE=1 GTK_THEME=Adwaita GIO_USE_VFS=local \
       MANZOLO_COLOR_PICKER=portal
failed=0

# check WHAT STATUS OUTPUT MODE [R G B]
check () {
  local what=$1 want_status=$2 want_out=$3; shift 3
  portal=
  if [ "$1" != none ]; then
    "$build/fake-portal" "$@" >"$work/ready" 2>&1 & portal=$!
    for i in $(seq 50); do grep -q ready "$work/ready" && break; sleep 0.1; done
  fi
  out=$(timeout 20 "$build/manzolo-color" --print 2>"$work/err"); status=$?
  [ -n "$portal" ] && kill $portal 2>/dev/null && wait $portal 2>/dev/null
  if [ "$status" != "$want_status" ] || [ "$out" != "$want_out" ]; then
    echo "FAILED: $what: status $status, \"$out\" (expected $want_status," \
         "\"$want_out\"); $(cat "$work/err")"
    failed=1
  else
    echo "ok: $what ($status${out:+, $out}${want_out:+}$( [ -s "$work/err" ] && echo ", said: $(head -1 "$work/err")"))"
  fi
}

# 18/255, 171/255, 86/255.
check "a color from the portal" 0 "#12AB56" ok 0.070588 0.670588 0.337255
check "white" 0 "#FFFFFF" ok 1 1 1
check "an answer before the call returns" 0 "#12AB56" early 0.070588 0.670588 0.337255
check "an answer on a path of the portal's" 0 "#AB1256" moved 0.670588 0.070588 0.337255
check "the user gave up" 1 "" cancel
check "the desktop could not" 2 "" fail
check "an answer without a color" 2 "" empty
check "no portal on this desktop" 2 "" none
[ "$(tr '\n' ' ' < "$work/config/manzolo-color/recent")" = "#AB1256 #12AB56 #FFFFFF " ] ||
  { echo "FAILED: the colors used last are \"$(tr '\n' ' ' < "$work/config/manzolo-color/recent")\""; failed=1; }
exit $failed
