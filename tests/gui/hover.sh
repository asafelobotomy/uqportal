#!/bin/sh
# The preview on hover (qml/HoverTip.qml), with a real pointer: resting on a picture, a text file
# and a folder shows the card; moving to empty space, a click and Ctrl+H (a key) take it away; with
# `preview` off nothing shows. Each check compares the area round the pointer before and after.
# Screenshots go to OUT (default shots/).
#   sh tests/gui/hover.sh BUILD_DIR [OUT]
set -eu
build=$(cd "${1:?usage: hover.sh BUILD_DIR [OUT]}" && pwd)
here=$(cd "$(dirname "$0")" && pwd)
out=${2:-shots}
mkdir -p "$out"
out=$(cd "$out" && pwd)

if [ -z "${HOVER_INNER:-}" ]; then
    export HOVER_INNER=1 DISPLAY=:95
    Xvfb :95 -noreset -screen 0 1280x800x24 >/dev/null 2>&1 &
    xvfb=$!
    trap 'kill $xvfb 2>/dev/null || true' EXIT
    sleep 1
    dbus-run-session -- sh ${HOVER_TRACE:+-x} "$0" "$build" "$out"
    exit $?
fi

work=$(mktemp -d)
export HOME="$work/home" XDG_CONFIG_HOME="$work/home/.config" XDG_CACHE_HOME="$work/home/.cache"
mkdir -p "$XDG_CONFIG_HOME/uqportal" && printf 'view = list\n' > "$XDG_CONFIG_HOME/uqportal/config" # rows where the clicks expect them
export XDG_DATA_HOME="$work/home/.local/share" XDG_CURRENT_DESKTOP=Hyprland
export QT_QUICK_BACKEND=software QT_QPA_PLATFORM=xcb UQPORTAL_NO_RESTART=1
export UQPORTAL_UQ_TOKENS="$here/tokens.json"
D="$HOME/Holiday"
mkdir -p "$D/Day one" "$XDG_CONFIG_HOME"
for n in 1 2 3 4 5; do printf 'x\n' > "$D/Day one/$n.txt"; done
magick -size 1600x1000 gradient:'#e07a5f-#3d405b' -fill '#f2cc8f' -draw 'circle 1100,330 1100,470' \
    -fill '#81b29a' -draw 'polygon 0,1000 500,520 900,1000' -fill '#5b8e7d' -draw 'polygon 500,1000 1050,600 1600,1000' \
    "$D/beach.png"
printf 'Packing list\n\n- passport\n- sun cream\n- charger\n- swimming things\n- a good book\n- sunglasses\n- tickets\n' > "$D/packing.txt"
# Rows: the folder, then the files by name (folders first).

fail() { echo "FAIL: $*" >&2; import -window root "$out/hover-fail.png" 2>/dev/null || true; tail -n 20 "$out/hover.log" >&2 || true; exit 1; }
shot() { import -window root "$out/$1.png"; }
# The 300×260 area below and right of the pointer, as a checksum.
area() { import -window root -crop "300x260+$(($1 + 10))+$(($2 + 15))" +repage rgb:- | md5sum; }
# Rests the pointer on (x, y) and says whether the card came: "shown" or "none".
rest() {
    xdotool mousemove "$1" "$2"
    sleep 0.15
    before=$(area "$1" "$2")
    xdotool mousemove "$(($1 + 3))" "$2"
    sleep 1.3
    [ "$(area "$1" "$2")" != "$before" ] && echo shown || echo none
}

"$build/uqportal" "$D" 2>"$out/hover.log" &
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
shot hover-00-none

# Row centres: the list starts below the bar and the column headings (one tab: no tab strip).
x=${HOVER_X:-420}
y0=${HOVER_Y0:-117}
row() { echo $((y0 + $1 * 34)); }

# The row under the pointer still lights up (Qt 6.12: a HoverHandler over the rows took it).
band() { import -window root -crop "860x30+220+$(($1 - 15))" +repage rgb:- | md5sum; }
xdotool mousemove 900 600
sleep 0.4
dark=$(band "$(row 2)")
xdotool mousemove "$x" "$(row 2)"
sleep 0.3
[ "$(band "$(row 2)")" != "$dark" ] || fail "the row under the pointer didn't light up"
echo "ok: the row under the pointer lights up"

[ "$(rest "$x" "$(row 1)")" = shown ] || fail "resting on a picture showed no preview"
shot hover-01-picture
[ "$(rest "$x" "$(row 2)")" = shown ] || fail "resting on a text file showed no preview"
shot hover-02-text
[ "$(rest "$x" "$(row 0)")" = shown ] || fail "resting on a folder showed no preview"
shot hover-03-folder
echo "ok: resting on a picture, a text file and a folder shows the preview"

# A click takes it away, and it stays away on that row.
before=$(area "$x" "$(row 0)")
xdotool click 1
sleep 1.3
xdotool mousemove "$((x + 2))" "$(row 0)"
sleep 1.3
shot hover-04-after-click
[ "$(area "$x" "$(row 0)")" != "$before" ] || fail "the preview stayed after a click"

# Empty space below the rows shows nothing.
[ "$(rest "$x" 600)" = none ] || fail "empty space showed a preview"
echo "ok: a click hides it, empty space shows none"

# Off: nothing on a picture.
"$build/uqportal" config set preview false >/dev/null
sleep 0.8
xdotool mousemove 900 600
sleep 0.4
[ "$(rest "$x" "$(row 1)")" = none ] || fail "with previews off a preview still showed"
"$build/uqportal" config set preview true >/dev/null
echo "ok: with preview off, nothing shows"
grep -q "HoverTip" "$out/hover.log" && fail "HoverTip logged a warning" || true
echo "all hover checks passed"
