#!/bin/sh
# The list kept up to date (0.28.0) with a real window: a file that comes on disk while the list
# is scrolled down leaves the list where it was (it used to jump back to the top), with the same
# file picked. Screenshots go to OUT (default shots/).
#   sh tests/gui/live.sh BUILD_DIR [OUT]
set -eu
build=$(cd "${1:?usage: live.sh BUILD_DIR [OUT]}" && pwd)
here=$(cd "$(dirname "$0")" && pwd)
out=${2:-shots}
mkdir -p "$out"
out=$(cd "$out" && pwd)

if [ -z "${LIVE_INNER:-}" ]; then
    export LIVE_INNER=1 DISPLAY=:94
    Xvfb :94 -noreset -screen 0 1280x800x24 >/dev/null 2>&1 &
    xvfb=$!
    trap 'kill $xvfb 2>/dev/null || true' EXIT
    sleep 1
    dbus-run-session -- sh ${LIVE_TRACE:+-x} "$0" "$build" "$out"
    exit $?
fi

work=$(mktemp -d)
export HOME="$work/home" XDG_CONFIG_HOME="$work/home/.config" XDG_CACHE_HOME="$work/home/.cache"
mkdir -p "$XDG_CONFIG_HOME/uqportal" && printf 'view = list\n' > "$XDG_CONFIG_HOME/uqportal/config"
export XDG_DATA_HOME="$work/home/.local/share" XDG_STATE_HOME="$work/home/.local/state" XDG_CURRENT_DESKTOP=Hyprland
export QT_QUICK_BACKEND=software QT_QPA_PLATFORM=xcb UQPORTAL_NO_RESTART=1
export UQPORTAL_UQ_TOKENS="$here/tokens.json"
D="$HOME/Long"
mkdir -p "$D"
for i in $(seq -w 1 300); do echo x > "$D/file$i.txt"; done

fail() { echo "FAIL: $*" >&2; import -window root "$out/live-fail.png" 2>/dev/null || true; tail -n 20 "$out/live.log" >&2 || true; exit 1; }
# The list's rows, without the status line and the hover preview's corner.
rows() { import -window root -crop "380x560+205+95" +repage rgb:- | md5sum; }

"$build/uqportal" "$D" 2>"$out/live.log" &
app=$!
trap 'kill $app 2>/dev/null || true; rm -rf "$work"' EXIT
id=
for _ in $(seq 60); do
    id=$(xdotool search --name '^Long' 2>/dev/null | head -n1 || true)
    [ -n "$id" ] && break
    sleep 0.2
done
[ -n "$id" ] || fail "no file manager window"
xdotool windowmove "$id" 0 0 windowsize "$id" 1120 690
sleep 1.2
xdotool mousemove 1000 640 click 1 # the list has the keyboard
sleep 0.3
xdotool key End
sleep 0.6
xdotool mousemove 1110 400 # off the rows: no hover tint, no preview
sleep 0.8
import -window root "$out/live-01-end.png"
before=$(rows)

# One more file after the last: the rows on screen stay as they were.
echo y > "$D/file999.txt"
sleep 1.5
import -window root "$out/live-02-file-came.png"
[ "$(rows)" = "$before" ] || fail "the list moved when a file came"
# One before the first: every row moves down one, the view doesn't go back to the top.
echo y > "$D/file000.txt"
sleep 1.5
import -window root "$out/live-03-file-came-above.png"
[ "$(rows)" != "$before" ] || fail "the new first file didn't show"
xdotool key Up
sleep 0.4
import -window root "$out/live-04-up.png"
# The keyboard was on file300; Up goes to file299, which is still on screen near the bottom.
status=$(import -window root -crop "500x30+0+660" +repage png:- | md5sum)
xdotool key End
sleep 0.4
[ "$(import -window root -crop "500x30+0+660" +repage png:- | md5sum)" != "$status" ] || fail "Up didn't move from the kept row"
echo "live: ok"
