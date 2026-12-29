#!/bin/sh
# Folder columns (View › Folder columns, Ctrl+3) with real keys and a real pointer: the folders
# above show to the list's left with the way taken picked, a click on a folder in a column goes
# there, a click on a file goes to its folder with it picked, and Ctrl+1 takes the columns away.
# Screenshots go to OUT (default shots/).
#   sh tests/gui/columns.sh BUILD_DIR [OUT]
set -eu
build=$(cd "${1:?usage: columns.sh BUILD_DIR [OUT]}" && pwd)
here=$(cd "$(dirname "$0")" && pwd)
out=${2:-shots}
mkdir -p "$out"
out=$(cd "$out" && pwd)

if [ -z "${COLS_INNER:-}" ]; then
    export COLS_INNER=1 DISPLAY=:93
    Xvfb :93 -noreset -screen 0 1280x800x24 >/dev/null 2>&1 &
    xvfb=$!
    trap 'kill $xvfb 2>/dev/null || true' EXIT
    sleep 1
    dbus-run-session -- sh ${COLS_TRACE:+-x} "$0" "$build" "$out"
    exit $?
fi

work=$(mktemp -d)
export HOME="$work/home" XDG_CONFIG_HOME="$work/home/.config" XDG_CACHE_HOME="$work/home/.cache"
mkdir -p "$XDG_CONFIG_HOME/uqportal" && printf 'view = columns\n' > "$XDG_CONFIG_HOME/uqportal/config"
export XDG_DATA_HOME="$work/home/.local/share" XDG_STATE_HOME="$work/home/.local/state" XDG_CURRENT_DESKTOP=Hyprland
export QT_QPA_PLATFORM=xcb QT_QUICK_BACKEND=software UQPORTAL_NO_RESTART=1
export UQPORTAL_UQ_TOKENS="$here/tokens.json"
mkdir -p "$HOME/Documents/Reports/2026" "$HOME/Documents/Letters" "$HOME/Music" "$HOME/Pictures"
printf 'q1\n' > "$HOME/Documents/Reports/2026/q1.txt"
printf 'q2\n' > "$HOME/Documents/Reports/2026/q2.txt"
printf 'old\n' > "$HOME/Documents/Reports/2025.txt"
printf 'hi\n' > "$HOME/Documents/Letters/aunt.txt"
printf 'cv\n' > "$HOME/Documents/cv.txt"

fail() { echo "FAIL: $*" >&2; import -window root "$out/columns-fail.png" 2>/dev/null || true; tail -n 20 "$out/columns.log" >&2 || true; exit 1; }
shot() { import -window root "$out/$1.png"; }
title() { xdotool getwindowname "$id" 2>/dev/null || true; }
# Waits until the window's title starts with $1.
until_title() {
    for _ in $(seq 40); do case "$(title)" in "$1"*) return 0 ;; esac; sleep 0.2; done
    return 1
}
setting() { "$build/uqportal" config | sed -n "s/.*\"$1\": *\"\([^\"]*\)\".*/\1/p"; }

"$build/uqportal" "$HOME/Documents/Reports/2026" 2>"$out/columns.log" &
app=$!
trap 'kill $app 2>/dev/null || true; rm -rf "$work"' EXIT
id=
for _ in $(seq 60); do
    id=$(xdotool search --name '^2026' 2>/dev/null | head -n1 || true)
    [ -n "$id" ] && break
    sleep 0.2
done
[ -n "$id" ] || fail "no file manager window"
xdotool windowmove "$id" 0 0 windowsize "$id" 1180 690
sleep 1.5
xdotool mousemove 1250 780; sleep 0.8; shot columns-three

# Three columns of 200 px from the list's left edge (the side list ends at x=200): home,
# Documents, Reports. Rows are 28 px high from y=62, folders first.
x0=${COLS_X0:-200}
row() { echo $((${COLS_Y0:-76} + $1 * 28)); }
# Documents column (second): Letters is row 0.
xdotool mousemove $((x0 + 200 + 60)) "$(row 0)" click 1
until_title "Letters" || fail "a folder in a column didn't open (title: $(title))"
sleep 0.8
xdotool mousemove 1250 780; sleep 0.8; shot columns-letters
# The home column (first): Documents, Music, Pictures; Music is row 1.
xdotool mousemove $((x0 + 60)) "$(row 1)" click 1
until_title "Music" || fail "Music in the home column didn't open (title: $(title))"
sleep 0.6
# Back to Reports/2026 by the path bar, then a file in the Reports column (2025.txt after the folder).
xdotool key --window "$id" ctrl+l ctrl+a
sleep 0.3
xdotool type --delay 20 "$HOME/Documents/Reports/2026"
xdotool key Return
until_title "2026" || fail "typing the path didn't go back (title: $(title))"
sleep 0.8
xdotool mousemove $((x0 + 400 + 60)) "$(row 1)" click 1
until_title "Reports" || fail "a file in a column didn't open its folder (title: $(title))"
sleep 0.8
xdotool mousemove 1250 780; sleep 0.8; shot columns-file-picked

xdotool key --window "$id" ctrl+1
for _ in $(seq 25); do [ "$(setting view)" = list ] && break; sleep 0.2; done
[ "$(setting view)" = list ] || fail "Ctrl+1 didn't turn the columns off"
xdotool key --window "$id" ctrl+3
for _ in $(seq 25); do [ "$(setting view)" = columns ] && break; sleep 0.2; done
[ "$(setting view)" = columns ] || fail "Ctrl+3 didn't turn the columns on"
! grep -E "ParentColumns.qml|TypeError|ReferenceError" "$out/columns.log" || fail "QML warnings"
echo "columns.sh: ok"
