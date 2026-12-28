#!/bin/sh
# The Actions release (0.25.0) with real keys and a real pointer: the filter bar (Ctrl+I) narrows
# the list, Ctrl+Shift+A inverts the selection, a key given to an app's right-click entry runs it,
# and the file menu's Duplicate and Make a link work and undo. Screenshots go to OUT.
#   sh tests/gui/actions.sh BUILD_DIR [OUT]
set -eu
build=$(cd "${1:?usage: actions.sh BUILD_DIR [OUT]}" && pwd)
here=$(cd "$(dirname "$0")" && pwd)
out=${2:-shots}
mkdir -p "$out"
out=$(cd "$out" && pwd)

if [ -z "${ACTS_INNER:-}" ]; then
    export ACTS_INNER=1 DISPLAY=:98
    Xvfb :98 -noreset -screen 0 1280x800x24 >/dev/null 2>&1 &
    xvfb=$!
    trap 'kill $xvfb 2>/dev/null || true' EXIT
    sleep 1
    dbus-run-session -- sh ${ACTS_TRACE:+-x} "$0" "$build" "$out"
    exit $?
fi

work=$(mktemp -d)
export HOME="$work/home" XDG_CONFIG_HOME="$work/home/.config" XDG_CACHE_HOME="$work/home/.cache"
mkdir -p "$XDG_CONFIG_HOME/uqportal" && printf 'view = list\n' > "$XDG_CONFIG_HOME/uqportal/config" # rows where the clicks expect them
export XDG_DATA_HOME="$work/home/.local/share" XDG_STATE_HOME="$work/home/.local/state" XDG_CURRENT_DESKTOP=Hyprland
export QT_QUICK_BACKEND=software QT_QPA_PLATFORM=xcb UQPORTAL_NO_RESTART=1
export UQPORTAL_UQ_TOKENS="$here/tokens.json"
D="$HOME/Photos"
mkdir -p "$D/Sub" "$XDG_CONFIG_HOME/uqportal" "$XDG_DATA_HOME/kio/servicemenus" "$work/bin"
for n in b.jpg c.jpg; do printf 'jpg\n' > "$D/$n"; done
printf 'notes\n' > "$D/notes.txt"
# An app's right-click entry that writes down what it was given, with Ctrl+Alt+K for a key.
printf '#!/bin/sh\nprintf "%%s\\n" "$@" > "%s/scanned"\n' "$work" > "$work/bin/stub-scan"
chmod +x "$work/bin/stub-scan"
printf '[Desktop Entry]\nType=Service\nMimeType=all/allfiles;\nActions=scan;\n[Desktop Action scan]\nName=Scan with Stub\nExec=%s/bin/stub-scan %%F\n' \
    "$work" > "$XDG_DATA_HOME/kio/servicemenus/stub-scan.desktop"
chmod +x "$XDG_DATA_HOME/kio/servicemenus/stub-scan.desktop"
printf '{"stub-scan.desktop#scan": "Ctrl+Alt+K"}' > "$XDG_CONFIG_HOME/uqportal/action-keys"

fail() { echo "FAIL: $*" >&2; import -window root "$out/actions-fail.png" 2>/dev/null || true; tail -n 20 "$out/actions.log" >&2 || true; exit 1; }
shot() { import -window root "$out/$1.png"; }
listing() { ls "$D" | sort | tr '\n' ' '; }
until_here() {
    for _ in $(seq 30); do [ "$(listing)" = "$1" ] && return 0; sleep 0.2; done
    fail "$2: the folder holds $(listing)"
}

"$build/uqportal" "$D" 2>"$out/actions.log" &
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
xdotool mousemove 600 600 click 1
sleep 0.3
all="Sub b.jpg c.jpg notes.txt "

# The filter bar: *.jpg leaves the two pictures; Ctrl+A and Delete trash only them.
xdotool key ctrl+i
sleep 0.4
xdotool type --delay 40 '*.jpg'
sleep 0.6
shot actions-01-filter
xdotool key Return ctrl+a Delete
until_here "Sub notes.txt " "the filter didn't leave only the pictures"
xdotool key ctrl+z
until_here "$all" "Ctrl+Z didn't bring the pictures back"
xdotool key ctrl+i # closes it
sleep 0.4
echo "ok: the filter bar (Ctrl+I) took *.jpg, and only the pictures were picked"

# Invert: the folder (first row) picked, Ctrl+Shift+A picks the rest.
xdotool key Home ctrl+shift+a Delete
until_here "Sub " "Ctrl+Shift+A didn't pick everything but the folder"
xdotool key ctrl+z
until_here "$all" "Ctrl+Z after the inverted selection"
echo "ok: Ctrl+Shift+A inverted the selection"

# An app's right-click entry, by the key it was given.
xdotool key End ctrl+alt+k
for _ in $(seq 25); do [ -s "$work/scanned" ] && break; sleep 0.2; done
[ "$(cat "$work/scanned" 2>/dev/null)" = "$D/notes.txt" ] || fail "Ctrl+Alt+K didn't run the action on notes.txt: $(cat "$work/scanned" 2>/dev/null)"
echo "ok: Ctrl+Alt+K ran the app's right-click entry it was given to"

# The file menu on notes.txt (the last row).
row=$((117 + 3 * 34))
xdotool mousemove 420 $row click 3
sleep 0.6
shot actions-02-file-menu
xdotool mousemove 490 433 click 1 # Duplicate
until_here "Sub b.jpg c.jpg notes (copy).txt notes.txt " "Duplicate didn't copy notes.txt beside itself"
xdotool key ctrl+z
until_here "$all" "Ctrl+Z didn't take the duplicate away"
xdotool mousemove 420 $row click 1
xdotool click 3
sleep 0.6
xdotool mousemove 490 465 click 1 # Make a link
for _ in $(seq 25); do [ -L "$D/Link to notes.txt" ] && break; sleep 0.2; done
[ "$(readlink "$D/Link to notes.txt" 2>/dev/null)" = "$D/notes.txt" ] || fail "Make a link made no link: $(listing)"
xdotool key ctrl+z
until_here "$all" "Ctrl+Z didn't take the link away"
echo "ok: Duplicate and Make a link from the file menu, each taken back with Ctrl+Z"
sleep 0.4
shot actions-03-done
grep -E "qml:[0-9]+" "$out/actions.log" | grep -v "host portal" && fail "QML warnings in the log" || true
echo "all actions checks passed"
