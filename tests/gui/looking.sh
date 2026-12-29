#!/bin/sh
# Looking and knowing with real keys and a real pointer:
#   1. Properties on a folder: a click on a colour gives the folder that look, kept in its
#      .directory file;
#   2. Run in a script's menu starts it;
#   3. Space on a film plays it in Quick look, P pauses;
#   4. Space on a PDF shows its first page, PgDn the second;
#   5. "Choose menu entries" takes an entry out of the menus (the menu_hide setting);
#   6. Properties on a film says how long it is (screenshot).
# Needs ffmpeg and ImageMagick to make the film and the PDF. Screenshots go to OUT (default shots/).
#   sh tests/gui/looking.sh BUILD_DIR [OUT]
set -eu
build=$(cd "${1:?usage: looking.sh BUILD_DIR [OUT]}" && pwd)
here=$(cd "$(dirname "$0")" && pwd)
out=${2:-shots}
mkdir -p "$out"
out=$(cd "$out" && pwd)

if [ -z "${LOOK_INNER:-}" ]; then
    export LOOK_INNER=1 DISPLAY=:89
    Xvfb :89 -noreset -screen 0 1280x800x24 >/dev/null 2>&1 &
    xvfb=$!
    trap 'kill $xvfb 2>/dev/null || true' EXIT
    sleep 1
    dbus-run-session -- sh ${LOOK_TRACE:+-x} "$0" "$build" "$out"
    exit $?
fi

work=$(mktemp -d)
export HOME="$work/home" XDG_CONFIG_HOME="$work/home/.config" XDG_CACHE_HOME="$work/home/.cache"
mkdir -p "$XDG_CONFIG_HOME/uqportal" && printf 'view = list\n' > "$XDG_CONFIG_HOME/uqportal/config"
export XDG_DATA_HOME="$work/home/.local/share" XDG_STATE_HOME="$work/home/.local/state" XDG_CURRENT_DESKTOP=Hyprland
export QT_QPA_PLATFORM=xcb QT_QUICK_BACKEND="${LOOK_BACKEND-software}" UQPORTAL_NO_RESTART=1
export UQPORTAL_UQ_TOKENS="$here/tokens.json"
W="$HOME/Work"
conf="$XDG_CONFIG_HOME/uqportal/config"
mkdir -p "$W/Trips" "$XDG_DATA_HOME"
ffmpeg -loglevel error -f lavfi -i testsrc=duration=20:size=320x180:rate=12 -f lavfi -i sine=frequency=440:duration=20 -shortest "$W/clip.mp4"
printf '#!/bin/sh\ntouch "$(dirname "$0")/Trips/ran"\n' > "$W/hello.sh"
chmod +x "$W/hello.sh"
magick -size 595x842 xc:white xc:'#2060c0' "$W/report.pdf"

fail() { echo "FAIL: $*" >&2; import -window root "$out/looking-fail.png" 2>/dev/null || true; tail -n 20 "$out/looking.log" >&2 || true; exit 1; }
shot() { xdotool mousemove 1250 780; sleep 0.5; import -window root "$out/$1.png"; }
until_true() {
    for _ in $(seq 50); do if "$@" 2>/dev/null; then return 0; fi; sleep 0.2; done
    return 1
}
key() { xdotool key --window "$id" "$@"; sleep 0.4; }
# Rows are 34 px high, the first at y≈117: Trips, clip.mp4, hello.sh, report.pdf.
row() { echo $((${LOOK_Y0:-117} + $1 * 34)); }
click_row() { xdotool mousemove 520 "$(row "$1")" click 1; sleep 0.4; }
# The colour in the middle of Quick look, as "r,g,b".
middle() { import -window root -crop 1x1+590+300 +repage -depth 8 -format '%[fx:round(255*r)],%[fx:round(255*g)],%[fx:round(255*b)]' info:-; }

"$build/uqportal" "$W" 2>"$out/looking.log" &
app=$!
trap 'kill $app 2>/dev/null || true; rm -rf "$work"' EXIT
id=
for _ in $(seq 60); do
    id=$(xdotool search --name '^Work' 2>/dev/null | head -n1 || true)
    [ -n "$id" ] && break
    sleep 0.2
done
[ -n "$id" ] || fail "no file manager window"
xdotool windowmove "$id" 0 0 windowsize "$id" 1180 690
sleep 1.5

# 1. Properties on Trips; the second look in the row is Red.
click_row 0; key alt+Return
sleep 1
xdotool mousemove "${LOOK_RED_X:-522}" "${LOOK_RED_Y:-429}" click 1
until_true grep -qx "Icon=folder-red" "$W/Trips/.directory" || fail "a click on Red didn't give the folder its look: $(cat "$W/Trips/.directory" 2>&1)"
sleep 0.8; shot looking-folder-look
key Escape
echo "ok: 1 a folder gets a colour"

# 2. The Menu key opens hello.sh's menu at the pointer, moved up to fit the window: Open,
#    Compress, Run.
click_row 2; key Menu
sleep 0.8; shot looking-run-menu
xdotool mousemove 580 "${LOOK_RUN_Y:-196}" click 1
until_true test -e "$W/Trips/ran" || fail "Run didn't start hello.sh: $(ls "$W/Trips")"
echo "ok: 2 Run starts a script"

# 3. Space on the film: it plays (the player says so in the log), P pauses.
click_row 1; key space
until_true grep -q "quick look: playing" "$out/looking.log" || fail "Quick look didn't play the film"
sleep 1.5; shot looking-film
key p
sleep 0.5
key space
echo "ok: 3 Quick look plays a film"

# 4. Space on the PDF: page one is white, PgDn shows page two, which is blue.
click_row 3; key space
until_true test "$(middle)" = "255,255,255" || fail "Quick look didn't show the PDF's first page (middle is $(middle))"
key Next
until_true test "$(middle)" = "32,96,192" || fail "PgDn didn't show the second page (middle is $(middle))"
sleep 0.5; shot looking-pdf-page
key space
echo "ok: 4 Quick look turns a PDF's pages"

# 5. The folder's menu (right-click on the empty part) ends in "Choose menu entries…"; in
#    there Tab walks the entries and Space unticks one.
xdotool mousemove 700 "${LOOK_EMPTY_Y:-330}" click 3
sleep 0.8; shot looking-folder-menu
xdotool mousemove 760 "${LOOK_CHOOSE_Y:-574}" click 1
sleep 0.8
xdotool key space
until_true grep -q "^menu_hide = " "$conf" || fail "unticking an entry didn't change menu_hide: $(cat "$conf")"
sleep 0.5; shot looking-menu-entries
key Escape
echo "ok: 5 a menu entry is left out: $(grep '^menu_hide' "$conf")"

# 6. What the film says about itself.
click_row 1; key alt+Return
sleep 2; shot looking-film-facts
key Escape
echo "PASS: looking"
