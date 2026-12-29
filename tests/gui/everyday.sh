#!/bin/sh
# Everyday file work with real keys and a real pointer:
#   1. links carry their mark (screenshot) and folders say how many things they hold;
#   2. a pasted copy is picked: Delete right after the paste trashes the copy, not the original;
#   3. Ctrl+Z takes a copy back and Ctrl+Shift+Z makes it again (Redo);
#   4. a folder pasted onto a folder of its name can be merged, and a file inside that is already
#      there asks again;
#   5. a drag with the right button asks: Link here makes a link;
#   6. copied text pastes as "Pasted text.txt";
#   7. a right click on Back lists the places before, and one of them is gone to in one step;
#   8. the arrow before a step of the path bar lists the folders beside it;
#   9. a slow copy shows its pace, and Pause holds it until Go on.
#  10. a right click on picked files keeps them picked, also in a list that is scrolled.
# Screenshots go to OUT (default shots/).
#   sh tests/gui/everyday.sh BUILD_DIR [OUT]
set -eu
build=$(cd "${1:?usage: everyday.sh BUILD_DIR [OUT]}" && pwd)
here=$(cd "$(dirname "$0")" && pwd)
out=${2:-shots}
mkdir -p "$out"
out=$(cd "$out" && pwd)

if [ -z "${DAILY_INNER:-}" ]; then
    export DAILY_INNER=1 DISPLAY=:92
    Xvfb :92 -noreset -screen 0 1280x800x24 >/dev/null 2>&1 &
    xvfb=$!
    trap 'kill $xvfb 2>/dev/null || true' EXIT
    sleep 1
    dbus-run-session -- sh ${DAILY_TRACE:+-x} "$0" "$build" "$out"
    exit $?
fi

work=$(mktemp -d)
export HOME="$work/home" XDG_CONFIG_HOME="$work/home/.config" XDG_CACHE_HOME="$work/home/.cache"
mkdir -p "$XDG_CONFIG_HOME/uqportal" && printf 'view = list\n' > "$XDG_CONFIG_HOME/uqportal/config"
export XDG_DATA_HOME="$work/home/.local/share" XDG_STATE_HOME="$work/home/.local/state" XDG_CURRENT_DESKTOP=Hyprland
export QT_QPA_PLATFORM=xcb QT_QUICK_BACKEND=software UQPORTAL_NO_RESTART=1 UQPORTAL_SLOW_COPY_MS=400
export UQPORTAL_UQ_TOKENS="$here/tokens.json"
W="$HOME/Work"
mkdir -p "$W/Alpha" "$W/Beta/Alpha" "$XDG_DATA_HOME"
printf 'one\n' > "$W/Alpha/one.txt"
printf 'new\n' > "$W/Alpha/shared.txt"
printf 'two\n' > "$W/Beta/Alpha/two.txt"
printf 'old\n' > "$W/Beta/Alpha/shared.txt"
printf 'notes\n' > "$W/notes.txt"
ln -s notes.txt "$W/shortcut"
ln -s /nowhere/at/all "$W/gone"

fail() { echo "FAIL: $*" >&2; import -window root "$out/everyday-fail.png" 2>/dev/null || true; tail -n 20 "$out/everyday.log" >&2 || true; exit 1; }
shot() { xdotool mousemove 1250 780; sleep 0.5; import -window root "$out/$1.png"; }
title() { xdotool getwindowname "$id" 2>/dev/null || true; }
until_title() {
    for _ in $(seq 40); do case "$(title)" in "$1"*) return 0 ;; esac; sleep 0.2; done
    return 1
}
# Waits until the test "$@" holds.
until_true() {
    for _ in $(seq 40); do if "$@" 2>/dev/null; then return 0; fi; sleep 0.2; done
    return 1
}
key() { xdotool key --window "$id" "$@"; sleep 0.4; }
# Rows are 34 px high, the first at y≈117: Alpha, Beta, gone, notes.txt, shortcut.
row() { echo $((${DAILY_Y0:-117} + $1 * 34)); }
click_row() { xdotool mousemove 420 "$(row "$1")" click 1; sleep 0.4; }

"$build/uqportal" "$W" 2>"$out/everyday.log" &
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
shot everyday-links
echo "ok: 1 the window is up (links and item counts are in everyday-links.png)"

# 2. Paste picks the copy.
click_row 3; key ctrl+c; key ctrl+v
until_true test -f "$W/notes (copy).txt" || fail "Ctrl+V didn't make the copy: $(ls "$W")"
sleep 1; shot everyday-pasted-picked
key Delete
until_true test ! -e "$W/notes (copy).txt" || fail "Delete after a paste didn't trash the pasted copy: $(ls "$W")"
[ -f "$W/notes.txt" ] || fail "Delete after a paste took the original"
echo "ok: 2 a pasted copy is picked"

# 3. Undo twice (the trash, then the copy), Redo once (the copy again).
key ctrl+z
until_true test -f "$W/notes (copy).txt" || fail "Ctrl+Z didn't bring the trashed copy back"
key ctrl+z
until_true test ! -e "$W/notes (copy).txt" || fail "Ctrl+Z didn't take the copy back"
key ctrl+shift+z
until_true test -f "$W/notes (copy).txt" || fail "Ctrl+Shift+Z didn't make the copy again: $(ls "$W")"
key ctrl+shift+z
until_true test ! -e "$W/notes (copy).txt" || fail "a second Ctrl+Shift+Z didn't trash the copy again: $(ls "$W")"
echo "ok: 3 Redo does again what Undo took back"

# 4. Merge: Alpha is copied into Beta, where an Alpha is already.
click_row 0; key ctrl+c
xdotool mousemove 420 "$(row 1)" click --repeat 2 --delay 80 1
until_title "Beta" || fail "Beta didn't open (title: $(title))"
key ctrl+v
sleep 1; shot everyday-merge
key space # Merge has the keyboard
sleep 1; shot everyday-merge-inner
key space # shared.txt is in both: Keep both
until_true test -f "$W/Beta/Alpha/one.txt" || fail "Merge didn't bring one.txt in: $(ls "$W/Beta/Alpha")"
until_true test -f "$W/Beta/Alpha/shared (copy).txt" || fail "the clash inside the merge wasn't asked about: $(ls "$W/Beta/Alpha")"
[ "$(cat "$W/Beta/Alpha/shared.txt")" = old ] && [ -f "$W/Beta/Alpha/two.txt" ] || fail "Merge changed what was there"
[ -f "$W/Alpha/one.txt" ] || fail "a copy that merged took the original"
echo "ok: 4 folders merge, and a clash inside asks again"

# 5. A drag with the right button asks; Link here.
key alt+Left
until_title "Work" || fail "Back didn't return to Work (title: $(title))"
sleep 0.6
xdotool mousemove 420 "$(row 3)" mousedown 3
for s in 1 2 3 4 5 6 7 8 9 10; do xdotool mousemove 420 $(( $(row 3) - 68 * s / 10 )); sleep 0.08; done
sleep 0.3
xdotool mouseup 3
sleep 1; shot everyday-drop-menu
xdotool key Down Down Down Return
until_true test -L "$W/Beta/notes.txt" || fail "Link here made no link: $(ls -la "$W/Beta")"
[ -f "$W/notes.txt" ] || fail "Link here moved the file"
echo "ok: 5 a right-button drag asks, and Link here links"

# 6. Copied text pastes as a file.
printf 'hello from the clipboard' | xclip -selection clipboard -i
sleep 0.5
key ctrl+v
until_true test -f "$W/Pasted text.txt" || fail "copied text didn't paste as a file: $(ls "$W")"
[ "$(cat "$W/Pasted text.txt")" = "hello from the clipboard" ] || fail "the pasted text file holds: $(cat "$W/Pasted text.txt")"
echo "ok: 6 copied text pastes as a file"

# 7. Back's list. The way here: Work, Beta, Work; on to Alpha, up to Work and into Beta, then
# two places back at once: Alpha.
xdotool mousemove 420 "$(row 0)" click --repeat 2 --delay 80 1
until_title "Alpha" || fail "Alpha didn't open (title: $(title))"
key alt+Up
until_title "Work" || fail "Up didn't return to Work (title: $(title))"
sleep 0.6
xdotool mousemove 420 "$(row 1)" click --repeat 2 --delay 80 1
until_title "Beta" || fail "Beta didn't open (title: $(title))"
xdotool mousemove "${DAILY_BACK_X:-30}" "${DAILY_BACK_Y:-28}" click 3
sleep 0.8; shot everyday-back-list
xdotool key Down Down Return
until_title "Alpha" || fail "the second place in Back's list is Alpha, got: $(title)"
xdotool key --window "$id" alt+Right
until_title "Work" || fail "Forward after a jump back goes to Work, got: $(title)"
xdotool key --window "$id" alt+Left
until_title "Alpha" || fail "Back again returns to Alpha, got: $(title)"
echo "ok: 7 Back lists the places before"

# 8. The path bar's arrow before the last step lists the folders beside it: Alpha, Beta.
xdotool mousemove "${DAILY_ARROW_X:-309}" "${DAILY_BACK_Y:-28}" click 1
sleep 0.8; shot everyday-beside
xdotool key Down Down Return
until_title "Beta" || fail "the second folder beside Alpha is Beta, got: $(title)"
echo "ok: 8 the path bar lists the folders beside a step"

# 9. A slow copy (400 ms a MiB) of 12 MiB: pace shows, Pause holds it.
key alt+Up
until_title "Work" || fail "Up didn't return to Work (title: $(title))"
head -c 12582912 /dev/urandom > "$HOME/big.bin"
"$build/uqportal" --help >/dev/null 2>&1 || true
printf 'file://%s\n' "$HOME/big.bin" | xclip -selection clipboard -t text/uri-list -i
sleep 0.5
key ctrl+v
sleep 2.2; shot everyday-pace
# Pause is the button left of Stop, at the right end of the job bar.
xdotool mousemove "${DAILY_PAUSE_X:-1085}" "${DAILY_JOB_Y:-650}" click 1
sleep 1
a=$(stat -c %s "$W/.big.bin.uqpart" 2>/dev/null || echo 0)
sleep 2
b=$(stat -c %s "$W/.big.bin.uqpart" 2>/dev/null || echo 0)
shot everyday-paused
[ "$a" = "$b" ] && [ "$a" -gt 0 ] && [ ! -e "$W/big.bin" ] || fail "Pause didn't hold the copy (part file $a then $b bytes)"
xdotool mousemove "${DAILY_PAUSE_X:-1085}" "${DAILY_JOB_Y:-650}" click 1
until_true test -f "$W/big.bin" || fail "Go on didn't finish the copy"
echo "ok: 9 a copy shows its pace, pauses and goes on"

# 10. Right click in a long, scrolled list: the menu is for the files that are picked, one or two.
mkdir "$W/Along"
for n in $(seq -w 1 60); do echo "$n" > "$W/Along/f$n.txt"; done
sleep 1.2
xdotool mousemove 420 "$(row 0)" click --repeat 2 --delay 80 1
until_title "Along" || fail "Along didn't open (title: $(title))"
picked() { printf none | xclip -selection clipboard -i; key ctrl+c; sleep 0.4; xclip -selection clipboard -t text/uri-list -o 2>/dev/null || echo nothing; }
xdotool mousemove 420 300 click --repeat 4 --delay 80 5
sleep 1
for n in 1 2; do
    xdotool mousemove 420 300 click 1
    [ "$n" = 1 ] || xdotool keydown ctrl mousemove 420 368 click 1 keyup ctrl
    sleep 0.4
    want=$(picked)
    [ "$(echo "$want" | grep -c '^file://')" = "$n" ] || fail "$n picked files should copy as $n: $want"
    echo "$want" | grep -q 'f01.txt' && fail "the long list didn't scroll: $want"
    xdotool click 3
    sleep 0.8; shot "everyday-right-click-$n"
    key Escape
    got=$(picked)
    [ "$got" = "$want" ] || fail "a right click changed what is picked, from: $want to: $got"
done
echo "ok: 10 a right click keeps what is picked in a scrolled list"

! grep -E "TypeError|ReferenceError|DropChoice.qml|Everyday.qml|HistoryMenu.qml|Unable to assign" "$out/everyday.log" || fail "QML warnings"
echo "everyday.sh: ok"
