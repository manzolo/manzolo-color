#!/bin/sh
# Every test of the program, picking from a screen too (on Xvfb), in a clean
# Debian 13: what the GitHub Action runs. By hand:
#
#   docker run --rm -v "$PWD:/src:ro" -v "$PWD/dist:/out" debian:13 \
#     sh /src/packaging/ci-test.sh
#
# The source is read from $1 (default /src) and not written to.
set -eu

src=${1:-/src}
export DEBIAN_FRONTEND=noninteractive

apt-get update -qq
apt-get install -y -qq --no-install-recommends \
  build-essential meson ninja-build pkg-config libgtk-3-dev \
  dbus-daemon bash fonts-dejavu-core shared-mime-info adwaita-icon-theme \
  librsvg2-common xvfb xauth xdotool >/dev/null

# As a user, not as root: root reads even a file nobody may read, and the
# tests try that.
useradd -m tester
mkdir /tmp/work
tar -C "$src" --exclude=./build --exclude=./dist --exclude=./.git -cf - . |
  tar -C /tmp/work -xf -
chown -R tester /tmp/work

su tester -c 'cd /tmp/work && meson setup build >/dev/null &&
              meson test -C build --print-errorlogs'
# A test that was skipped did not pass: here nothing may be missing.
if grep -q SKIP /tmp/work/build/meson-logs/testlog.txt; then
  echo "a test was skipped" >&2
  exit 1
fi
