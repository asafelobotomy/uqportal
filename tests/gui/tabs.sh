#!/bin/sh
# Tabs and windows (0.24.0) with real keys and a real pointer: Ctrl+Shift+T reopens a closed tab,
# a tab's right-click menu closes the others and moves one to a new window, Ctrl+N opens a
# window, and `uqportal` with no folder shows the tabs it had. Screenshots go to OUT.
#   sh tests/gui/tabs.sh BUILD_DIR [OUT]
set -eu
build=$(cd "${1:?usage: tabs.sh BUILD_DIR [OUT]}" && pwd)
here=$(cd "$(dirname "$0")" && pwd)
out=${2:-shots}
mkdir -p "$out"
out=$(cd "$out" && pwd)

if [ -z "${TABS_INNER:-}" ]; then
    export TABS_INNER=1 DISPLAY=:97
    Xvfb :97 -noreset -screen 0 1280x800x24 >/dev/null 2>&1 &
    xvfb=$!
    trap 'kill $xvfb 2>/dev/null || true' EXIT
    sleep 1
    dbus-run-session -- sh ${TABS_TRACE:+-x} "$0" "$build" "$out"
    exit $?
fi

work=$(mktemp -d)
export HOME="$work/home" XDG_CONFIG_HOME="$work/home/.config" XDG_CACHE_HOME="$work/home/.cache"
mkdir -p "$XDG_CONFIG_HOME/uqportal" && printf 'view = list\n' > "$XDG_CONFIG_HOME/uqportal/config" # rows where the clicks expect them
export XDG_DATA_HOME="$work/home/.local/share" XDG_STATE_HOME="$work/home/.local/state" XDG_CURRENT_DESKTOP=Hyprland
export QT_QUICK_BACKEND=software QT_QPA_PLATFORM=xcb UQPORTAL_NO_RESTART=1
export UQPORTAL_UQ_TOKENS="$here/tokens.json"
D="$HOME/Trips"
mkdir -p "$D/Alps" "$D/Beach" "$D/City" "$XDG_CONFIG_HOME"

fail() { echo "FAIL: $*" >&2; import -window root "$out/tabs-fail.png" 2>/dev/null || true; tail -n 20 "$out/tabs.log" >&2 || true; exit 1; }
shot() { import -window root "$out/$1.png"; }
windows() { xdotool search --onlyvisible --classname 'uqportal' 2>/dev/null | wc -l; }
# Waits for a window whose title starts with $1; prints its id.
window_named() {
    for _ in $(seq 50); do
        w=$(xdotool search --onlyvisible --name "^$1" 2>/dev/null | head -n1 || true)
        [ -n "$w" ] && { echo "$w"; return 0; }
        sleep 0.2
    done
    return 1
}
title() { xdotool getwindowname "$id" 2>/dev/null || true; }
focus() { xdotool windowactivate --sync "$1" 2>/dev/null || xdotool windowfocus "$1"; sleep 0.3; }
expect_title() {
    for _ in $(seq 40); do case "$(title)" in "$1"*) return 0 ;; esac; sleep 0.2; done
    fail "$2 (the window says “$(title)”)"
}

"$build/uqportal" "$D/Alps" 2>"$out/tabs.log" &
app=$!
trap 'pkill -f "$build/uqportal" 2>/dev/null || true; rm -rf "$work"' EXIT
id=$(window_named Alps) || fail "no file manager window"
xdotool windowmove "$id" 0 0 windowsize "$id" 1120 690
focus "$id"
"$build/uqportal" "$D/Beach"
"$build/uqportal" "$D/City"
expect_title City "a second uqportal didn't open a tab"
focus "$id"
shot tabs-00-three

# Ctrl+W closes City, Ctrl+Shift+T brings it back.
xdotool key ctrl+w
expect_title Beach "Ctrl+W didn't close the tab"
xdotool key ctrl+shift+t
expect_title City "Ctrl+Shift+T didn't reopen the closed tab"
echo "ok: Ctrl+Shift+T reopened the tab Ctrl+W closed"

# The first tab's right-click menu: Close other tabs.
xdotool mousemove 120 78 click 3
sleep 0.6
shot tabs-01-menu
xdotool mousemove 200 239 click 1 # Close other tabs
expect_title Alps "Close other tabs didn't leave the first tab shown"
sleep 0.4
shot tabs-02-others-closed
xdotool key ctrl+shift+t ctrl+shift+t
sleep 0.6
xdotool key ctrl+Tab
sleep 0.4
n=$(windows)
# The shown tab to a window of its own.
xdotool mousemove 120 78 click 3
sleep 0.6
xdotool mousemove 200 207 click 1 # Move to a new window
for _ in $(seq 30); do [ "$(windows)" -gt "$n" ] && break; sleep 0.2; done
[ "$(windows)" -gt "$n" ] || fail "Move to a new window opened no window"
echo "ok: a tab's menu closed the other tabs and moved one to a new window"
sleep 0.5
shot tabs-03-moved

# Ctrl+N: one more window.
n=$(windows)
xdotool key ctrl+n
for _ in $(seq 30); do [ "$(windows)" -gt "$n" ] && break; sleep 0.2; done
[ "$(windows)" -gt "$n" ] || fail "Ctrl+N opened no window"
echo "ok: Ctrl+N opened a window"

# Close every window but the first; then the first, and `uqportal` alone shows its tabs again.
for w in $(xdotool search --onlyvisible --classname uqportal); do
    [ "$w" = "$id" ] && continue
    focus "$w"
    xdotool key ctrl+q
    sleep 0.5
done
focus "$id"
xdotool key ctrl+shift+t # back to two tabs
sleep 0.5
before=$(title)
xdotool key ctrl+q
for _ in $(seq 30); do kill -0 $app 2>/dev/null || break; sleep 0.2; done
grep -q "/${before%% *}\"" "$XDG_STATE_HOME/uqportal/session" || fail "the tabs weren't kept: $(cat "$XDG_STATE_HOME/uqportal/session")"
"$build/uqportal" 2>>"$out/tabs.log" &
app=$!
id=$(window_named "${before%% *}") || fail "uqportal with no folder didn't show the tab it closed on ($before)"
xdotool windowmove "$id" 0 0 windowsize "$id" 1120 690
focus "$id"
shot tabs-04-restored
"$build/uqportal" config set restore_tabs false >/dev/null
focus "$id"
xdotool key ctrl+q
for _ in $(seq 30); do kill -0 $app 2>/dev/null || break; sleep 0.2; done
"$build/uqportal" 2>>"$out/tabs.log" &
app=$!
window_named Home >/dev/null || fail "with restore_tabs off, uqportal didn't start at home"
echo "ok: uqportal with no folder showed last time's tabs, and home with restore_tabs off"

grep -E "qml:[0-9]+" "$out/tabs.log" | grep -v "host portal" && fail "QML warnings in the log" || true
echo "all tabs checks passed"
