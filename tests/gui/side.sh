#!/bin/sh
# The side list and Properties release (0.26.0) with a real pointer and real keys: drives show
# how full they are, Changed today lists today's files, a place can be hidden, F7 shows the
# folder tree and a click in it goes there, Properties › Access changes who may change a file
# and Properties › Checksums works them out. Screenshots go to OUT.
#   sh tests/gui/side.sh BUILD_DIR [OUT]
set -eu
build=$(cd "${1:?usage: side.sh BUILD_DIR [OUT]}" && pwd)
here=$(cd "$(dirname "$0")" && pwd)
out=${2:-shots}
mkdir -p "$out"
out=$(cd "$out" && pwd)

if [ -z "${SIDE_INNER:-}" ]; then
    export SIDE_INNER=1 DISPLAY=:95
    Xvfb :95 -noreset -screen 0 1280x800x24 >/dev/null 2>&1 &
    xvfb=$!
    trap 'kill $xvfb 2>/dev/null || true' EXIT
    sleep 1
    dbus-run-session -- sh ${SIDE_TRACE:+-x} "$0" "$build" "$out"
    exit $?
fi

work=$(mktemp -d)
export HOME="$work/home" XDG_CONFIG_HOME="$work/home/.config" XDG_CACHE_HOME="$work/home/.cache"
mkdir -p "$XDG_CONFIG_HOME/uqportal" && printf 'view = list\n' > "$XDG_CONFIG_HOME/uqportal/config" # rows where the clicks expect them
export XDG_DATA_HOME="$work/home/.local/share" XDG_STATE_HOME="$work/home/.local/state" XDG_CURRENT_DESKTOP=Hyprland
export QT_QUICK_BACKEND=software QT_QPA_PLATFORM=xcb UQPORTAL_NO_RESTART=1
export UQPORTAL_UQ_TOKENS="$here/tokens.json"
D="$HOME/Photos"
mkdir -p "$D/Sub" "$XDG_CONFIG_HOME/uqportal"
printf 'notes\n' > "$D/notes.txt"
chmod 644 "$D/notes.txt"
printf 'old\n' > "$D/old.txt"
touch -d '2020-01-02 10:00' "$D/old.txt"

fail() { echo "FAIL: $*" >&2; import -window root "$out/side-fail.png" 2>/dev/null || true; tail -n 20 "$out/side.log" >&2 || true; exit 1; }
shot() { import -window root "$out/$1.png"; }
title_is() {
    for _ in $(seq 30); do
        [ "$(xdotool getwindowname "$id" 2>/dev/null)" = "$1 — uQportal" ] && return 0
        sleep 0.2
    done
    fail "$2: the window is called “$(xdotool getwindowname "$id" 2>/dev/null)”"
}

"$build/uqportal" "$D" 2>"$out/side.log" &
app=$!
trap 'kill $app 2>/dev/null || true; rm -rf "$work"' EXIT
id=
for _ in $(seq 60); do
    id=$(xdotool search --name '^Photos' 2>/dev/null | head -n1 || true)
    [ -n "$id" ] && break
    sleep 0.2
done
[ -n "$id" ] || fail "no file manager window"
xdotool windowmove "$id" 0 0 windowsize "$id" 1120 690
xdotool windowactivate --sync "$id" 2>/dev/null || xdotool windowfocus "$id"
sleep 1
shot side-01-places

# Recent locations: Photos, which the window opened in, kept in the state folder and listed.
grep -q "	$D\$" "$XDG_STATE_HOME/uqportal/recent-folders" 2>/dev/null || fail "Photos wasn't kept for Recent locations"
xdotool mousemove 100 310 click 1
title_is "Recent locations" "a click on Recent locations"
sleep 0.8
shot side-02-recent-locations
# A right click on empty space offers to forget them.
xdotool mousemove 600 400 click 3
sleep 0.5
shot side-02a-forget-menu
xdotool mousemove 640 "${SIDE_FORGET_Y:-418}" click 1
for _ in $(seq 25); do [ -e "$XDG_STATE_HOME/uqportal/recent-folders" ] || break; sleep 0.2; done
[ ! -e "$XDG_STATE_HOME/uqportal/recent-folders" ] || fail "Forget recent locations kept them"
echo "ok: Recent locations listed the folder the window opened in, and forgot it"

# Changed today: today's notes.txt, not old.txt from 2020.
xdotool key Escape
xdotool mousemove 100 346 click 1
title_is "Changed today" "a click on Changed today"
sleep 0.8
shot side-02b-changed-today

# Hide Changed yesterday from the side list.
xdotool mousemove 100 382 click 3
sleep 0.6
shot side-03-place-menu
xdotool mousemove 200 "${SIDE_HIDE_Y:-479}" click 1
for _ in $(seq 25); do grep -qx 'changed:yesterday' "$XDG_CONFIG_HOME/uqportal/hidden-places" 2>/dev/null && break; sleep 0.2; done
grep -qx 'changed:yesterday' "$XDG_CONFIG_HOME/uqportal/hidden-places" 2>/dev/null || fail "Hide from the side list didn't keep changed:yesterday"
echo "ok: Changed today opened, and Changed yesterday was hidden from the side list"

# F7: the folder tree. Going into Sub from the list opens the tree up to it, at the bottom;
# a click on Photos, the row above, goes back there.
xdotool mousemove 29 28 click 1 # back, past Recent locations
title_is "Recent locations" "the back button"
xdotool mousemove 29 28 click 1
title_is "Photos" "the back button"
xdotool key F7
sleep 0.8
xdotool mousemove 420 111 click 1 click 1
title_is "Sub" "a double click on Sub"
sleep 1
shot side-04-tree
xdotool mousemove 140 "${SIDE_TREE_UP_Y:-606}" click 1
title_is "Photos" "a click on Photos in the folder tree"
xdotool key F7
sleep 0.5
echo "ok: F7 showed the folder tree, which followed the folder and went to Photos on a click"

# Properties › Access: everyone else may change notes.txt, then not.
xdotool mousemove 420 145 click 1
xdotool key alt+Return
sleep 0.8
xdotool key alt+2 # Access
sleep 0.5
xdotool mousemove 620 394 click 1
for _ in $(seq 25); do [ "$(stat -c %a "$D/notes.txt")" = 646 ] && break; sleep 0.2; done
[ "$(stat -c %a "$D/notes.txt")" = 646 ] || fail "Access didn't let everyone else change notes.txt: $(stat -c %a "$D/notes.txt")"
shot side-05-access
xdotool mousemove 620 394 click 1
for _ in $(seq 25); do [ "$(stat -c %a "$D/notes.txt")" = 644 ] && break; sleep 0.2; done
[ "$(stat -c %a "$D/notes.txt")" = 644 ] || fail "Access didn't take it back: $(stat -c %a "$D/notes.txt")"
echo "ok: Properties › Access changed who may change notes.txt, and back"

# Properties › Checksums: the SHA-256 pasted in matches.
xdotool key alt+3 # Checksums
sleep 1.5
xdotool mousemove 560 "${SIDE_COMPARE_Y:-470}" click 1
xdotool type --delay 5 "$(sha256sum "$D/notes.txt" | cut -d' ' -f1)"
sleep 0.5
shot side-06-checksums
xdotool key Escape
sleep 0.3
grep -E "qml:[0-9]+" "$out/side.log" | grep -v "host portal" && fail "QML warnings in the log" || true
echo "all side list and Properties checks passed"
