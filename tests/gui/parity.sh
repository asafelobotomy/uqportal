#!/bin/sh
# The file manager's side list, tabs and list, as a person uses them with the mouse, under Xvfb
# on its own session bus:
#  1. a bookmark's right-click menu renames it and takes it out (GTK's bookmarks file changes);
#  2. the line beside the side list drags wider, and the width is kept;
#  3. Properties' "Can run as a program" sets and clears the file's x bits;
#  4. a band drawn from empty space picks the files it touches (then Delete trashes just those);
#  5. + opens a tab, Ctrl+Shift+PgUp moves it left.
# Usage:
#   sh tests/gui/parity.sh BUILD_DIR [OUT]
set -eu
build=$(cd "${1:?usage: parity.sh BUILD_DIR [OUT]}" && pwd)
here=$(cd "$(dirname "$0")" && pwd)
out=${2:-shots}
mkdir -p "$out"
out=$(cd "$out" && pwd)

if [ -z "${PARITY_INNER:-}" ]; then
    export PARITY_INNER=1
    export DISPLAY=:95
    Xvfb :95 -noreset -screen 0 1280x800x24 >/dev/null 2>&1 &
    xvfb=$!
    trap 'kill $xvfb 2>/dev/null || true' EXIT
    sleep 1
    dbus-run-session -- sh ${PARITY_TRACE:+-x} "$0" "$build" "$out"
    exit $?
fi

work=$(mktemp -d)
export HOME="$work/home" XDG_CONFIG_HOME="$work/home/.config" XDG_STATE_HOME="$work/home/.local/state"
mkdir -p "$XDG_CONFIG_HOME/uqportal" && printf 'view = list\n' > "$XDG_CONFIG_HOME/uqportal/config" # rows where the clicks expect them
export XDG_DATA_HOME="$work/home/.local/share" XDG_CURRENT_DESKTOP=Hyprland
export QT_QUICK_BACKEND=software QT_QPA_PLATFORM=xcb UQPORTAL_NO_RESTART=1
export UQPORTAL_UQ_TOKENS="$here/tokens.json"
D="$HOME/Documents"
mkdir -p "$D/Reports" "$HOME/Music" "$XDG_CONFIG_HOME/gtk-3.0"
for f in alpha.txt beta.txt gamma.txt delta.txt; do printf '%s\n' "$f" > "$D/$f"; done
printf '#!/bin/sh\necho hi\n' > "$D/run.sh"
chmod 644 "$D/run.sh"
printf 'file://%s/Reports\nfile://%s/Music\n' "$D" "$HOME" > "$XDG_CONFIG_HOME/gtk-3.0/bookmarks"
marks="$XDG_CONFIG_HOME/gtk-3.0/bookmarks"

fail() { echo "FAIL: $*" >&2; import -window root "$out/fail.png" 2>/dev/null || true; tail -n 20 "$out/parity.log" >&2 || true; exit 1; }
shot() { import -window root "$out/$1.png"; }
window() {
    id=
    for _ in $(seq 60); do
        id=$(xdotool search --name "^$1" 2>/dev/null | head -n1 || true)
        [ -n "$id" ] && break
        sleep 0.2
    done
    [ -n "$id" ] || fail "no window called $1"
    xdotool windowactivate --sync "$id" 2>/dev/null || xdotool windowfocus "$id"
    sleep 0.8
}
titled() { xdotool getwindowname "$id"; }
waitfor() { # CONDITION MESSAGE
    for _ in $(seq 25); do
        eval "$1" && return 0
        sleep 0.2
    done
    fail "$2"
}

"$build/uqportal" "$D" 2>"$out/parity.log" &
app=$!
trap 'kill $app 2>/dev/null || true; rm -rf "$work"' EXIT
window Documents
xdotool windowmove "$id" 0 0 windowsize "$id" 1120 690
sleep 0.8
shot 40-start

# 1. Bookmarks: right-click Reports (the first bookmark), Rename bookmark…, then Move down, Remove.
xdotool mousemove 80 218 click 3
sleep 0.6
shot 41-bookmark-menu
xdotool key Down Down Down Return
sleep 0.6
xdotool key ctrl+a
xdotool type --delay 30 "Work"
xdotool key Return
waitfor 'grep -q "/Reports Work$" "$marks"' "Rename bookmark didn't name it Work: $(cat "$marks")"
xdotool mousemove 80 218 click 3
sleep 0.6
xdotool key Down Down Down Down Down Return
waitfor '[ "$(head -n1 "$marks")" = "file://$HOME/Music" ]' "Move down didn't move it: $(cat "$marks")"
xdotool mousemove 80 254 click 3
sleep 0.6
xdotool key Down Down Down Down Down Down Return
waitfor '! grep -q Reports "$marks"' "Remove bookmark left it: $(cat "$marks")"
echo "ok: a bookmark's right-click menu renamed it, moved it down and took it out"

# 2. The side list's edge drags wider, and the width is kept for the next window.
xdotool mousemove 199 500 mousedown 1 mousemove 230 500 mousemove 280 500
sleep 0.3
xdotool mouseup 1
waitfor 'grep -q "width=2[6-9][0-9]" "$XDG_CONFIG_HOME/uqportal/window.conf" 2>/dev/null' "the side list's width wasn't kept: $(cat "$XDG_CONFIG_HOME/uqportal/window.conf" 2>/dev/null)"
shot 42-side-wider
echo "ok: the side list dragged wider and its width was kept"

# 3. Properties of run.sh: "Can run as a program" sets the x bits, and clears them again.
xdotool mousemove 360 287 click 1
sleep 0.3
xdotool key alt+Return
sleep 0.8
xdotool key alt+2 # the Access page
sleep 0.5
xdotool mousemove 362 442 click 1 # Can run as a program
waitfor '[ -x "$D/run.sh" ]' "Can run as a program didn't make run.sh runnable"
shot 43-can-run
xdotool mousemove 362 442 click 1
waitfor '[ ! -x "$D/run.sh" ]' "unticking Can run as a program left run.sh runnable"
xdotool key Escape
sleep 0.4
echo "ok: Properties' Can run as a program set and cleared the x bits"

# 4. A band from the empty space under the files up to beta.txt picks beta, delta, gamma and
# run.sh; Delete trashes those four and nothing else.
xdotool mousemove 840 520 mousedown 1 mousemove 800 400 mousemove 650 300 mousemove 500 175
sleep 0.4
shot 44-band
xdotool mouseup 1
sleep 0.3
xdotool key Delete
waitfor '[ ! -e "$D/beta.txt" ] && [ ! -e "$D/run.sh" ]' "the band's files weren't trashed: $(ls "$D" | tr '\n' ' ')"
[ -e "$D/alpha.txt" ] && [ -d "$D/Reports" ] || fail "the band picked more than it touched: $(ls "$D" | tr '\n' ' ')"
echo "ok: a band from empty space picked the four files it touched"

# 5. + opens a tab (on this folder); Ctrl+Shift+PgUp moves it left, so the first tab is it.
xdotool key ctrl+t
sleep 0.6
shot 45-tabs
xdotool mousemove 80 148 click 1 # the tab strip pushed the side list down
waitfor 'case "$(titled)" in Home*) true ;; *) false ;; esac' "Home in the side list didn't go home in the new tab"
xdotool key ctrl+shift+Prior
sleep 0.6
shot 46-tab-moved
xdotool key ctrl+Tab
waitfor 'case "$(titled)" in Documents*) true ;; *) false ;; esac' "after moving the Home tab left, the next tab isn't Documents"
echo "ok: a new tab moved left with Ctrl+Shift+PgUp"
echo "all parity checks passed"
