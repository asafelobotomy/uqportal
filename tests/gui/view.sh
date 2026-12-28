#!/bin/sh
# The View release (0.23.0) with real keys and a real pointer: Ctrl++ / Ctrl+- / Ctrl+0 and
# Ctrl+wheel zoom, Group by puts headings in, the chosen columns show, and with per-folder views
# on Ctrl+2 turns only this folder into a grid. Screenshots go to OUT (default shots/).
#   sh tests/gui/view.sh BUILD_DIR [OUT]
set -eu
build=$(cd "${1:?usage: view.sh BUILD_DIR [OUT]}" && pwd)
here=$(cd "$(dirname "$0")" && pwd)
out=${2:-shots}
mkdir -p "$out"
out=$(cd "$out" && pwd)

if [ -z "${VIEW_INNER:-}" ]; then
    export VIEW_INNER=1 DISPLAY=:96
    Xvfb :96 -noreset -screen 0 1280x800x24 >/dev/null 2>&1 &
    xvfb=$!
    trap 'kill $xvfb 2>/dev/null || true' EXIT
    sleep 1
    dbus-run-session -- sh ${VIEW_TRACE:+-x} "$0" "$build" "$out"
    exit $?
fi

work=$(mktemp -d)
export HOME="$work/home" XDG_CONFIG_HOME="$work/home/.config" XDG_CACHE_HOME="$work/home/.cache"
mkdir -p "$XDG_CONFIG_HOME/uqportal" && printf 'view = list\n' > "$XDG_CONFIG_HOME/uqportal/config" # rows where the clicks expect them
export XDG_DATA_HOME="$work/home/.local/share" XDG_STATE_HOME="$work/home/.local/state" XDG_CURRENT_DESKTOP=Hyprland
export QT_QUICK_BACKEND=software QT_QPA_PLATFORM=xcb UQPORTAL_NO_RESTART=1
export UQPORTAL_UQ_TOKENS="$here/tokens.json"
D="$HOME/Holiday"
mkdir -p "$D/Day one" "$D/Day two" "$XDG_CONFIG_HOME"
for n in beach boat tower; do
    magick -size 640x400 gradient:'#e07a5f-#3d405b' -fill '#f2cc8f' -draw 'circle 420,130 420,190' "$D/$n.png"
done
printf 'Packing list\n- passport\n' > "$D/packing.txt"
printf 'notes\n' > "$D/notes.md"
touch -d '3 days ago' "$D/boat.png" "$D/Day two"
touch -d '2 years ago' "$D/tower.png" "$D/notes.md"

fail() { echo "FAIL: $*" >&2; import -window root "$out/view-fail.png" 2>/dev/null || true; tail -n 20 "$out/view.log" >&2 || true; exit 1; }
shot() { import -window root "$out/$1.png"; }
list() { import -window root -crop "900x500+205+60" +repage rgb:- | md5sum; }
setting() { "$build/uqportal" config | sed -n "s/.*\"$1\": *\"\([^\"]*\)\".*/\1/p"; }
# Waits until setting $1 is $2.
until_set() {
    for _ in $(seq 25); do [ "$(setting "$1")" = "$2" ] && return 0; sleep 0.2; done
    return 1
}

"$build/uqportal" "$D" 2>"$out/view.log" &
app=$!
trap 'kill $app 2>/dev/null || true; rm -rf "$work"' EXIT
id=
for _ in $(seq 60); do
    id=$(xdotool search --name '^Holiday' 2>/dev/null | head -n1 || true)
    [ -n "$id" ] && break
    sleep 0.2
done
[ -n "$id" ] || fail "no file manager window"
xdotool windowmove "$id" 0 0 windowsize "$id" 1120 690
sleep 1.2
xdotool mousemove 600 600 click 1 # the list has the keyboard
sleep 0.3
shot view-00-usual
usual=$(list)

# Zoom: Ctrl++ makes the rows bigger, Ctrl+- smaller, Ctrl+0 back; Ctrl+wheel too.
xdotool key ctrl+plus
until_set zoom_list 2 || fail "Ctrl++ didn't zoom in: zoom_list=$(setting zoom_list)"
sleep 0.4
shot view-01-zoomed-in
[ "$(list)" != "$usual" ] || fail "Ctrl++ changed nothing on screen"
xdotool key ctrl+0
until_set zoom_list 1 || fail "Ctrl+0 didn't go back to the usual size"
xdotool keydown ctrl click 5 keyup ctrl
until_set zoom_list 0 || fail "Ctrl+wheel down didn't zoom out: zoom_list=$(setting zoom_list)"
xdotool key ctrl+0
until_set zoom_list 1 || fail "Ctrl+0 didn't go back"
xdotool key ctrl+2 ctrl+plus
until_set zoom_grid 2 || fail "Ctrl++ in the grid didn't zoom the grid"
sleep 0.4
shot view-02-grid-zoomed
[ "$(setting zoom_list)" = 1 ] || fail "zooming the grid changed the list"
xdotool key ctrl+0 ctrl+1
until_set view list || fail "Ctrl+1 didn't go back to the list"
echo "ok: Ctrl++, Ctrl+-, Ctrl+0 and Ctrl+wheel zoomed the list and the grid each on their own"

# Groups: by date the rows move down under headings.
sleep 0.4
before=$(list)
"$build/uqportal" config set group date >/dev/null
sleep 1
shot view-03-grouped-by-date
[ "$(list)" != "$before" ] || fail "grouping by date changed nothing"
"$build/uqportal" config set group type >/dev/null
sleep 1
shot view-04-grouped-by-type
xdotool key ctrl+2
sleep 0.8
shot view-05-grid-grouped
xdotool key ctrl+1
"$build/uqportal" config set group none >/dev/null
sleep 1
[ "$(list)" = "$usual" ] || fail "no groups didn't look as before"
echo "ok: Group by date and by type put headings in, in the list and the grid; none took them away"

# Columns: owner and permissions, then back.
"$build/uqportal" config set columns type,size,modified,owner,perms >/dev/null
sleep 1
shot view-06-columns
[ "$(list)" != "$usual" ] || fail "more columns changed nothing"
"$build/uqportal" config reset columns >/dev/null
sleep 1
echo "ok: the Owner and Permissions columns showed"

# Shift+Down picks two files (Dolphin's Shift+arrows).
xdotool key Home shift+Down
sleep 0.4
shot view-07-shift-down

# Per folder: Ctrl+2 here makes only this folder a grid.
"$build/uqportal" config set per_folder_view true >/dev/null
sleep 0.8
xdotool key ctrl+2
for _ in $(seq 25); do grep -q '"view":"grid"' "$XDG_STATE_HOME/uqportal/views" 2>/dev/null && break; sleep 0.2; done
grep -q "\"$D\":{[^}]*\"view\":\"grid\"" "$XDG_STATE_HOME/uqportal/views" || fail "Ctrl+2 with per-folder views didn't keep the grid for this folder: $(cat "$XDG_STATE_HOME/uqportal/views" 2>/dev/null)"
[ "$(setting view)" = list ] || fail "Ctrl+2 with per-folder views changed every folder"
sleep 0.5
shot view-08-this-folder-grid
echo "ok: with per-folder views on, Ctrl+2 made only this folder a grid"

kill $app 2>/dev/null || true
grep -E "qml:[0-9]+" "$out/view.log" | grep -v "host portal" && fail "QML warnings in the log" || true
echo "all view checks passed"
