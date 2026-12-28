#!/bin/sh
# The view menu's icons, Settings, Empty trash and folder sizes with a real pointer and keyboard:
#   1. folders say how much they hold, ten folders deep, and a sort by size uses it;
#   2. an icon in the view menu changes the view and leaves the menu open;
#   3. Ctrl+, opens Settings; a switch there changes the setting;
#   4. Empty trash… on the Trash's right-click menu asks first, then empties it.
# Screenshots go to OUT (default shots/).
#   sh tests/gui/settings.sh BUILD_DIR [OUT]
set -eu
build=$(cd "${1:?usage: settings.sh BUILD_DIR [OUT]}" && pwd)
here=$(cd "$(dirname "$0")" && pwd)
out=${2:-shots}
mkdir -p "$out"
out=$(cd "$out" && pwd)

if [ -z "${SETTINGS_INNER:-}" ]; then
    export SETTINGS_INNER=1 DISPLAY=:86
    Xvfb :86 -noreset -screen 0 1280x800x24 >/dev/null 2>&1 &
    xvfb=$!
    trap 'kill $xvfb 2>/dev/null || true' EXIT
    sleep 1
    dbus-run-session -- sh ${SETTINGS_TRACE:+-x} "$0" "$build" "$out"
    exit $?
fi

work=$(mktemp -d)
export HOME="$work/home" XDG_CONFIG_HOME="$work/home/.config" XDG_CACHE_HOME="$work/home/.cache"
export XDG_DATA_HOME="$work/home/.local/share" XDG_STATE_HOME="$work/home/.local/state" XDG_CURRENT_DESKTOP=Hyprland
export QT_QUICK_BACKEND=software QT_QPA_PLATFORM=xcb UQPORTAL_NO_RESTART=1
export UQPORTAL_UQ_TOKENS="$here/tokens.json"
T="$XDG_DATA_HOME/Trash"
mkdir -p "$XDG_CONFIG_HOME/uqportal" "$T/files" "$T/info" "$HOME/Alpha/1/2/3/4/5/6/7/8/9/10" "$HOME/Beta" "$HOME/Gamma"
printf 'view = list\nshow_recent = false\n' > "$XDG_CONFIG_HOME/uqportal/config"
truncate -s 5M "$HOME/Alpha/some.bin"
truncate -s 900M "$HOME/Alpha/1/2/3/4/5/6/7/8/9/10/too-deep.bin"
truncate -s 300M "$HOME/Beta/big.bin"
truncate -s 40M "$HOME/Gamma/middle.bin"
echo old > "$T/files/old.txt"
printf '[Trash Info]\nPath=%s/old.txt\nDeletionDate=2026-12-20T10:00:00\n' "$HOME" > "$T/info/old.txt.trashinfo"

fail() { echo "FAIL: $*" >&2; import -window root "$out/settings-fail.png" 2>/dev/null || true; tail -n 20 "$out/settings.log" >&2 || true; exit 1; }
shot() { import -window root "$out/$1.png"; }
setting() { "$build/uqportal" config | sed -n "s/.*\"$1\": *\"\([^\"]*\)\".*/\1/p" | tail -n1; }
until_set() {
    for _ in $(seq 25); do [ "$(setting "$1")" = "$2" ] && return 0; sleep 0.2; done
    return 1
}

"$build/uqportal" "$HOME" 2>"$out/settings.log" &
app=$!
trap 'kill $app 2>/dev/null || true; rm -rf "$work"' EXIT
id=
for _ in $(seq 60); do
    id=$(xdotool search --name '^Home' 2>/dev/null | head -n1 || true)
    [ -n "$id" ] && break
    sleep 0.2
done
[ -n "$id" ] || fail "no file manager window"
xdotool windowmove "$id" 0 0 windowsize "$id" 1120 690
sleep 1.5

# The window's own clipboard says which row is first: Ctrl+C there copies its path.
first() {
    xdotool mousemove 700 600 click 1 key Home ctrl+c
    sleep 0.4
    xclip -o -selection clipboard -t text/uri-list 2>/dev/null | head -n1 | tr -d '\r' | sed 's|.*/||'
}
shot settings-1-sizes
[ "$(first)" = Alpha ] || fail "by name Alpha isn't first: $(first)"
"$build/uqportal" config set sort size >/dev/null
sleep 1.5
[ "$(first)" = Beta ] || fail "by size Beta isn't first: $(first)"
shot settings-2-by-size
"$build/uqportal" config set sort name >/dev/null
sleep 0.5
echo "ok: folders show what they hold, and sort by it (what is over ten folders deep isn't counted)"

# The view menu: the grid's icon, then the list's, with the menu open all along.
xdotool mousemove 821 28 click 1
sleep 0.6
shot settings-3-view-menu
xdotool mousemove 1022 76 click 1
until_set view grid || fail "the grid icon didn't choose the grid"
sleep 0.4
shot settings-4-grid-chosen
xdotool mousemove 980 76 click 1
until_set view list || fail "the list icon didn't work in the open menu"
xdotool key Escape
sleep 0.4
# With the keyboard: Down to the row of icons, Right along it, Return.
xdotool mousemove 821 28 click 1
sleep 0.5
xdotool key Down Right Right Return
until_set view grid || fail "Down, Right, Right, Return in the view menu didn't choose the grid"
xdotool key Escape
sleep 0.3
xdotool key ctrl+1
until_set view list || fail "Ctrl+1 didn't go back to the list"
echo "ok: the view menu's icons work with the pointer and the keyboard, and the menu stays open"

# Settings: Ctrl+, opens it; Tab from the close button reaches the icons, then the switches.
xdotool key ctrl+comma
sleep 0.8
shot settings-5-open
# (the first Tab is the button that puts the default view back)
xdotool key Tab Tab Tab Return
until_set view grid || fail "Tab, Tab, Tab, Return in Settings didn't choose the grid"
xdotool key Tab Tab space
until_set per_folder_view true || fail "a switch in Settings changed nothing"
shot settings-6-changed
xdotool key Escape
sleep 0.4
"$build/uqportal" config reset per_folder_view >/dev/null
xdotool mousemove 783 28 click 1
sleep 0.8
shot settings-7-gear
xdotool key Escape
sleep 0.4
echo "ok: Ctrl+, and the gear open Settings, and its choices are kept"

# Empty trash…: the Trash's own menu. The question holds the keyboard on Cancel.
trash_menu() {
    xdotool mousemove 90 "$trash_y" click 3
    sleep 0.6
}
trash_y=147 # Home, then the Trash: this home has no Documents and so on
trash_menu
shot settings-8-trash-menu
xdotool mousemove 170 243 click 1
sleep 0.6
shot settings-9-asks
[ -e "$T/files/old.txt" ] || fail "Empty trash… didn't ask first"
xdotool key Tab space
for _ in $(seq 25); do [ -e "$T/files/old.txt" ] || break; sleep 0.2; done
[ ! -e "$T/files/old.txt" ] || fail "the trash wasn't emptied"
sleep 1
trash_menu
xdotool mousemove 170 243 click 1
sleep 0.5
shot settings-10-empty
echo "ok: Empty trash… on the Trash's menu asked, then emptied it"

kill $app 2>/dev/null || true
grep -E "qml:[0-9]+" "$out/settings.log" | grep -v "host portal" && fail "QML warnings in the log" || true
echo "all settings checks passed"
