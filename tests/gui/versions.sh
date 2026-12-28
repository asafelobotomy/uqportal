#!/bin/sh
# Earlier versions (0.31.0) with a real pointer and real keys, against a made-up snapper store in
# the home folder: Ctrl+E lists the versions of a file, Put back swaps one in and Ctrl+Z takes it
# back, Copy out puts it beside today's under its date, a folder's version opens to look inside,
# and "Put back where it was" there brings back a file deleted since. Screenshots go to OUT.
#   sh tests/gui/versions.sh BUILD_DIR [OUT]
set -eu
build=$(cd "${1:?usage: versions.sh BUILD_DIR [OUT]}" && pwd)
here=$(cd "$(dirname "$0")" && pwd)
out=${2:-shots}
mkdir -p "$out"
out=$(cd "$out" && pwd)

if [ -z "${VERSIONS_INNER:-}" ]; then
    export VERSIONS_INNER=1 DISPLAY=:89
    Xvfb :89 -noreset -screen 0 1280x800x24 >/dev/null 2>&1 &
    xvfb=$!
    trap 'kill $xvfb 2>/dev/null || true' EXIT
    sleep 1
    dbus-run-session -- sh ${VERSIONS_TRACE:+-x} "$0" "$build" "$out"
    exit $?
fi

work=$(mktemp -d)
export HOME="$work/home" XDG_CONFIG_HOME="$work/home/.config" XDG_CACHE_HOME="$work/home/.cache"
mkdir -p "$XDG_CONFIG_HOME/uqportal" && printf 'view = list\n' > "$XDG_CONFIG_HOME/uqportal/config" # rows where the clicks expect them
export XDG_DATA_HOME="$work/home/.local/share" XDG_STATE_HOME="$work/home/.local/state" XDG_CURRENT_DESKTOP=Hyprland
export QT_QUICK_BACKEND=software QT_QPA_PLATFORM=xcb UQPORTAL_NO_RESTART=1 TZ=UTC
export UQPORTAL_UQ_TOKENS="$here/tokens.json"
D="$HOME/Documents"
mkdir -p "$D"
printf 'today\n' > "$D/report.txt"
# snap N DAY TEXT: what Documents held in snapshot N, made on DAY of December 2026.
snap() {
    s="$HOME/.snapshots/$1"
    mkdir -p "$s/snapshot/Documents"
    printf '%s\n' "$3" > "$s/snapshot/Documents/report.txt"
    touch -d "2026-12-$2 08:30" "$s/snapshot/Documents/report.txt"
    printf 'gone since\n' > "$s/snapshot/Documents/lost.txt"
    printf '<?xml version="1.0"?>\n<snapshot><num>%s</num><date>2026-12-%s 09:00:00</date><description>timeline</description></snapshot>\n' "$1" "$2" > "$s/info.xml"
}
snap 1 10 'the first draft'
snap 2 12 'the second draft'

fail() { echo "FAIL: $*" >&2; import -window root "$out/versions-fail.png" 2>/dev/null || true; tail -n 20 "$out/versions.log" >&2 || true; exit 1; }
shot() { import -window root "$out/$1.png"; }
# has FILE TEXT WHAT: FILE says TEXT before long.
has() {
    for _ in $(seq 30); do
        [ "$(cat "$1" 2>/dev/null)" = "$2" ] && return 0
        sleep 0.2
    done
    fail "$3: ${1##*/} says “$(cat "$1" 2>&1)”"
}

"$build/uqportal" "$D" 2>"$out/versions.log" &
app=$!
trap 'kill $app 2>/dev/null || true; rm -rf "$work"' EXIT
id=
for _ in $(seq 60); do
    id=$(xdotool search --name '^Documents' 2>/dev/null | head -n1 || true)
    [ -n "$id" ] && break
    sleep 0.2
done
[ -n "$id" ] || fail "no file manager window"
xdotool windowmove "$id" 0 0 windowsize "$id" 1120 690
xdotool windowactivate --sync "$id" 2>/dev/null || xdotool windowfocus "$id"
sleep 1

# The first row is report.txt.
xdotool mousemove 500 112 click 1
sleep 0.4
xdotool key ctrl+e
sleep 1
shot versions-01-list
# The keyboard is on the newest; Down is the first draft. Then Tab: Open, Copy out, Put back.
xdotool key Down Tab Tab Tab space
has "$D/report.txt" 'the first draft' "Put back"
sleep 0.8
xdotool key ctrl+z
has "$D/report.txt" 'today' "Ctrl+Z after Put back"
echo "ok: Put back swapped the first draft in, and Ctrl+Z took it back"

sleep 0.8
xdotool mousemove 500 112 click 1
sleep 0.4
xdotool key ctrl+e
sleep 1
shot versions-02-again
xdotool key Tab Tab space
has "$D/report (12 Dec 2026 08.30).txt" 'the second draft' "Copy out"
has "$D/report.txt" 'today' "Copy out left today's alone"
echo "ok: Copy out put the second draft beside it, named by its date"

# This folder's own versions, with nothing picked: Enter looks inside the newest.
sleep 0.8
xdotool mousemove 700 500 click 1
sleep 0.4
xdotool key ctrl+e
sleep 1
shot versions-03-folder
xdotool key Return
sleep 1.2
shot versions-04-inside
# lost.txt is first there. Its menu has "Put back where it was".
xdotool mousemove 500 112 click 3
sleep 0.6
shot versions-05-menu
xdotool mousemove 560 260 click 1
has "$D/lost.txt" 'gone since' "Put back where it was"
echo "ok: looked inside an earlier Documents and brought back a deleted file"

if grep -q 'TypeError\|ReferenceError\|Binding loop' "$out/versions.log"; then
    fail "QML errors"
fi
echo "ok: earlier versions"
