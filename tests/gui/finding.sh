#!/bin/sh
# Finding and naming with real keys and a real pointer:
#   1. a click on a folder's arrow opens it in place, and what it holds can be worked on there;
#      Left closes it again;
#   2. the narrowing row (Ctrl+Shift+F) leaves only pictures, from the folders below too;
#   3. that search is saved, and run again from the Saved searches menu;
#   4. Star in the file menu keeps a file in the Starred place of the side list;
#   5. several files get the day they were last changed after their names;
#   6. sorting by ending (screenshot).
# Screenshots go to OUT (default shots/).
#   sh tests/gui/finding.sh BUILD_DIR [OUT]
set -eu
build=$(cd "${1:?usage: finding.sh BUILD_DIR [OUT]}" && pwd)
here=$(cd "$(dirname "$0")" && pwd)
out=${2:-shots}
mkdir -p "$out"
out=$(cd "$out" && pwd)

if [ -z "${FIND_INNER:-}" ]; then
    export FIND_INNER=1 DISPLAY=:91
    Xvfb :91 -noreset -screen 0 1280x800x24 >/dev/null 2>&1 &
    xvfb=$!
    trap 'kill $xvfb 2>/dev/null || true' EXIT
    sleep 1
    dbus-run-session -- sh ${FIND_TRACE:+-x} "$0" "$build" "$out"
    exit $?
fi

work=$(mktemp -d)
export HOME="$work/home" XDG_CONFIG_HOME="$work/home/.config" XDG_CACHE_HOME="$work/home/.cache"
mkdir -p "$XDG_CONFIG_HOME/uqportal" && printf 'view = list\n' > "$XDG_CONFIG_HOME/uqportal/config"
export XDG_DATA_HOME="$work/home/.local/share" XDG_STATE_HOME="$work/home/.local/state" XDG_CURRENT_DESKTOP=Hyprland
export QT_QPA_PLATFORM=xcb QT_QUICK_BACKEND=software UQPORTAL_NO_RESTART=1
export UQPORTAL_UQ_TOKENS="$here/tokens.json"
W="$HOME/Work"
state="$XDG_STATE_HOME/uqportal"
mkdir -p "$W/Alpha/Deep" "$W/Beta" "$XDG_DATA_HOME"
printf 'in\n' > "$W/Alpha/inner.txt"
printf 'x' > "$W/Alpha/Deep/far.png"
printf 'x' > "$W/near.png"
printf 'notes\n' > "$W/notes.txt"
printf 'plan\n' > "$W/plan.md"
printf 'song' > "$W/song.mp3"
touch -d '2026-03-09 12:00' "$W/notes.txt" "$W/plan.md"

fail() { echo "FAIL: $*" >&2; import -window root "$out/finding-fail.png" 2>/dev/null || true; tail -n 20 "$out/finding.log" >&2 || true; exit 1; }
shot() { xdotool mousemove 1250 780; sleep 0.5; import -window root "$out/$1.png"; }
title() { xdotool getwindowname "$id" 2>/dev/null || true; }
until_title() {
    for _ in $(seq 40); do case "$(title)" in "$1"*) return 0 ;; esac; sleep 0.2; done
    return 1
}
until_true() {
    for _ in $(seq 40); do if "$@" 2>/dev/null; then return 0; fi; sleep 0.2; done
    return 1
}
key() { xdotool key --window "$id" "$@"; sleep 0.4; }
# Rows are 34 px high, the first at y≈117: Alpha, Beta, near.png, notes.txt, plan.md, song.mp3.
row() { echo $((${FIND_Y0:-117} + $1 * 34)); }
click_row() { xdotool mousemove 520 "$(row "$1")" click 1; sleep 0.4; }

"$build/uqportal" "$W" 2>"$out/finding.log" &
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

# 1. Alpha's arrow opens it in place: Deep and inner.txt follow it, and Delete on the third row
#    trashes inner.txt, inside Alpha. Left on Alpha closes it: the second row is Beta again.
xdotool mousemove "${FIND_ARROW_X:-228}" "$(row 0)" click 1
sleep 1; shot finding-open-in-place
click_row 2; key Delete
until_true test ! -e "$W/Alpha/inner.txt" || fail "Delete on the open folder's file didn't trash Alpha/inner.txt: $(ls "$W" "$W/Alpha")"
[ -f "$W/near.png" ] && [ -d "$W/Beta" ] || fail "the wrong row was trashed: $(ls "$W")"
click_row 0; key Left
sleep 0.6
click_row 1; key Delete
until_true test ! -e "$W/Beta" || fail "Left didn't close Alpha (the second row wasn't Beta): $(ls "$W")"
[ -d "$W/Alpha/Deep" ] || fail "closing Alpha lost what is in it"
echo "ok: 1 a folder opens in place and closes again"

# 2. Ctrl+Shift+F opens the narrowing row with the keyboard on Kind; three steps down is
#    Pictures. Both pictures show, the one two folders down too.
key ctrl+shift+f
key Down; key Down; key Down
sleep 1.5; shot finding-narrowed
# 3. Saved, then the row is closed and the search is run again from the menu.
xdotool mousemove "${FIND_SAVED_X:-1061}" "${FIND_BAR_Y:-82}" click 1
sleep 0.6
xdotool mousemove "${FIND_SAVED_X:-1061}" $(( ${FIND_BAR_Y:-82} + 40 )) click 1
until_true grep -q "Everything in Work, pictures" "$state/searches" || fail "the search wasn't saved: $(cat "$state/searches" 2>&1)"
key ctrl+shift+f
sleep 0.5
key ctrl+shift+f
xdotool mousemove "${FIND_SAVED_X:-1061}" "${FIND_BAR_Y:-82}" click 1
sleep 0.8; shot finding-saved-menu
xdotool mousemove "${FIND_SAVED_X:-1061}" $(( ${FIND_BAR_Y:-82} + 117 )) click 1
sleep 1.5
# Everything listed is trashed: only the two pictures may go.
xdotool mousemove 520 $(( $(row 0) + 40 )) click 1
sleep 0.3
key ctrl+a; key Delete
until_true test ! -e "$W/near.png" || fail "the saved search didn't narrow to pictures (near.png is still there): $(ls "$W")"
until_true test ! -e "$W/Alpha/Deep/far.png" || fail "the picture below wasn't found: $(ls "$W/Alpha/Deep")"
[ -f "$W/notes.txt" ] && [ -f "$W/song.mp3" ] && [ -d "$W/Alpha" ] || fail "narrowing let other things through: $(ls "$W")"
key ctrl+shift+f
echo "ok: 2 the row narrows to a kind, below the folder too"
echo "ok: 3 a search is saved and run again"

# 4. Rows now: Alpha, notes.txt, plan.md, song.mp3. Star notes.txt from the file menu, which
#    the Menu key opens at the pointer, moved up to fit: Star is its third entry from the bottom.
click_row 1
key Menu
sleep 0.8; shot finding-star-menu
xdotool mousemove 580 "${FIND_STAR_Y:-606}" click 1
until_true grep -q "/Work/notes.txt" "$state/starred" || fail "Star didn't keep notes.txt: $(cat "$state/starred" 2>&1)"
sleep 0.8
xdotool mousemove 100 "${FIND_STARRED_Y:-147}" click 1
until_title "Starred" || fail "the side list has no Starred place under Home (title: $(title))"
sleep 0.8; shot finding-starred
key alt+Left
until_title "Work" || fail "Back didn't return to Work (title: $(title))"
echo "ok: 4 a starred file is in the Starred place"

# 5. notes.txt and plan.md get their day after the name: Shift+Tab from Find is "Add date",
#    then Before, After, Cancel, Rename.
click_row 1
xdotool keydown shift; click_row 2; xdotool keyup shift
key F2
sleep 0.8
xdotool key shift+Tab space
sleep 0.4
xdotool key Tab Tab space
sleep 0.6; shot finding-rename-date
xdotool key Tab Tab space
until_true test -f "$W/notes 2026-03-09.txt" || fail "Add date didn't rename notes.txt: $(ls "$W")"
[ -f "$W/plan 2026-03-09.md" ] || fail "Add date didn't rename plan.md: $(ls "$W")"
echo "ok: 5 several files take their date into their names"

# 6. By ending: .md, .mp3, .txt after the folder.
"$build/uqportal" config set sort ending >/dev/null
sleep 1.2; shot finding-by-ending
echo "ok: 6 sorted by ending (finding-by-ending.png)"

! grep -E "TypeError|ReferenceError|NarrowBar.qml|RenamePopup.qml|FileCell.qml|Unable to assign" "$out/finding.log" || fail "QML warnings"
echo "finding.sh: ok"
