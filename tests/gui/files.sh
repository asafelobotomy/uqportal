#!/bin/sh
# The file manager window under Xvfb on its own session bus, driven with real keys and the mouse
# (xdotool):
#   1. `uqportal DIR` opens a window on DIR; Enter on a folder goes in, Alt+Left comes back;
#   2. Ctrl+T opens a tab, a second `uqportal OTHER` hands its folder to the running one (a third
#      tab) and leaves, Ctrl+W closes a tab;
#   3. org.freedesktop.FileManager1.ShowItems ("Show in folder") shows the file's folder with the
#      file selected;
#   4. a file dragged onto a folder row moves into it, and Ctrl+Z brings it back;
#   5. Enter on a file opens it in the app set for its type (a stub that notes what it was given);
#   6. the commands without a window still answer (`uqportal status`), and a typo is refused;
#   7. Delete moves a file to the trash; in the Trash place Restore puts it back, and Delete asks
#      first (Enter cancels) before deleting for good;
#   8. Properties (Alt+Enter, and FileManager1.ShowItemProperties);
#   9. the right-click menu's Open with, Always open with and an app's own entry (Actions);
#  10. New from template copies a file from the Templates folder under a typed name;
#  11. a file dragged onto a place in the side list moves there;
#  12. F3 shows two folders side by side: drag across, F6 to switch sides;
#  13. F2 with several files picked renames them together, as one thing to undo;
#  14. Compress packs what is picked into an archive, Extract here unpacks one;
#  15. settings changed from outside reach the open window: Delete asks first (confirm_trash),
#      and one click opens a folder (single_click);
#  16. Space shows the picked file large (quick look); Down goes to the next, Enter opens it.
#  19. with nothing selected, Shift+F4 opens a terminal in the folder and Actions are the folder's;
#  20. with no uqportal running, "Show in folder" starts one through D-Bus;
#  21. Shift+Delete deletes for good after asking; a bookmark is renamed and removed; Alt+Home goes home.
#  23. uQexec's submenu: an installer is run or installed, a program in an app's prefix goes to the
#      app menu, an app's prefix runs its Windows tools and opens its C: drive.
#  24. GutCheck's Git menu: a safe Push runs at once, Commit all is previewed and needs the name;
#      with git_dots on, the folder asks for its repos' dots.
#  25. Shift+Tab reaches a column heading, and Return and Space sort by it.
# Screenshots go to OUT (default shots/).
#   sh tests/gui/files.sh BUILD_DIR [OUT]
set -eu
build=$(cd "${1:?usage: files.sh BUILD_DIR [OUT]}" && pwd)
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../.." && pwd)
out=${2:-shots}
mkdir -p "$out"
out=$(cd "$out" && pwd)

if [ -z "${FILES_INNER:-}" ]; then
    export FILES_INNER=1
    export DISPLAY=:96
    Xvfb :96 -noreset -screen 0 1280x800x24 >/dev/null 2>&1 &
    xvfb=$!
    trap 'kill $xvfb 2>/dev/null || true' EXIT
    sleep 1
    dbus-run-session -- sh ${FILES_TRACE:+-x} "$0" "$build" "$out"
    exit $?
fi

work=$(mktemp -d)
export HOME="$work/home" XDG_CONFIG_HOME="$work/home/.config" XDG_STATE_HOME="$work/home/.local/state"
mkdir -p "$XDG_CONFIG_HOME/uqportal" && printf 'view = list\n' > "$XDG_CONFIG_HOME/uqportal/config" # rows where the clicks expect them
export XDG_DATA_HOME="$work/home/.local/share" XDG_CURRENT_DESKTOP=Hyprland
export QT_QUICK_BACKEND=software QT_QPA_PLATFORM=xcb UQPORTAL_NO_RESTART=1
export UQPORTAL_UQ_TOKENS="$here/tokens.json"
D="$HOME/Documents"
mkdir -p "$D/Archive" "$D/Reports" "$HOME/Pictures" "$HOME/Music" "$XDG_DATA_HOME/applications" "$XDG_CONFIG_HOME" "$work/bin"
printf 'Q3 numbers\n' > "$D/budget.ods"
printf 'notes\n' > "$D/notes.txt"
printf 'old\n' > "$D/Reports/2025.txt"
mkdir -p "$HOME/Templates"
printf 'Dear\n' > "$HOME/Templates/Letter.txt"
cp "$repo/icons/io.github.asafelobotomy.uqportal.svg" "$HOME/Pictures/logo.svg"
cat > "$XDG_CONFIG_HOME/user-dirs.dirs" <<EOF
XDG_DOCUMENTS_DIR="\$HOME/Documents"
XDG_PICTURES_DIR="\$HOME/Pictures"
XDG_MUSIC_DIR="\$HOME/Music"
XDG_TEMPLATES_DIR="\$HOME/Templates"
EOF
# The stub apps (an editor, a viewer, an app's own right-click entry) that note what they were given.
. "$here/files-stubs.sh"

fail() { echo "FAIL: $*" >&2; import -window root "$out/fail.png" 2>/dev/null || true; tail -n 20 "$out/files.log" >&2 || true; exit 1; }
shot() { import -window root "$out/$1.png"; }
# Waits for the window titled $1 and gives it the keyboard.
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
expect_title() {
    for _ in $(seq 25); do
        case "$(titled)" in "$1"*) return 0 ;; esac
        sleep 0.2
    done
    fail "$2 (the window is called “$(titled)”)"
}

"$build/uqportal" "$D" 2>"$out/files.log" &
app=$!
trap 'kill $app 2>/dev/null || true; rm -rf "$work"' EXIT

# 1. The window, into a folder and back.
window Documents
xdotool windowmove "$id" 0 0 windowsize "$id" 1120 690
sleep 0.5
shot 30-files
xdotool key Down Return # Archive, the first row
expect_title Archive "Enter on a folder didn't go into it"
xdotool key alt+Left
expect_title Documents "Alt+Left didn't come back"
xdotool key alt+Right
expect_title Archive "Alt+Right didn't go forward"
xdotool key alt+Up
expect_title Documents "Alt+Up didn't go up"
echo "ok: the window opened on Documents; Enter, Alt+Left, Alt+Right and Alt+Up moved around"

# 2. Tabs, and a second run hands over.
xdotool key ctrl+t
sleep 0.5
xdotool key ctrl+l ctrl+a
xdotool type --delay 40 '~/Pictures'
xdotool key Return
expect_title Pictures "the new tab didn't go to Pictures"
"$build/uqportal" "$HOME/Music" 2>>"$out/files.log" || fail "the second uqportal didn't hand over"
expect_title Music "the running window didn't take the second run's folder"
[ "$(xdotool search --name '^(Documents|Pictures|Music)' | wc -l)" = 1 ] || fail "a second window opened"
shot 31-tabs
xdotool key ctrl+w
expect_title Pictures "Ctrl+W didn't close the tab"
xdotool key ctrl+shift+Tab
expect_title Documents "Ctrl+Shift+Tab didn't step back a tab"
echo "ok: Ctrl+T made a tab, a second uqportal handed its folder over (one window), Ctrl+W closed it"

# 3. Show in folder.
gdbus call --session --dest org.freedesktop.FileManager1 --object-path /org/freedesktop/FileManager1 \
    --method org.freedesktop.FileManager1.ShowItems "['file://$D/Reports/2025.txt']" '' >/dev/null \
    || fail "FileManager1.ShowItems wasn't answered"
expect_title Reports "Show in folder didn't open the file's folder"
sleep 0.8
shot 32-show-in-folder
xdotool key Return # opens what is selected
for _ in $(seq 25); do [ -f "$work/opened" ] && break; sleep 0.2; done
[ "$(cat "$work/opened" 2>/dev/null)" = "$D/Reports/2025.txt" ] || fail "Show in folder didn't select the file (Enter opened: $(cat "$work/opened" 2>/dev/null))"
rm -f "$work/opened"
echo "ok: FileManager1.ShowItems showed Reports with 2025.txt selected"
# `--select` on a folder shows it picked in the folder it is in (uQ's look=see>do_ asks this way).
"$build/uqportal" --select "$D/Reports" 2>>"$out/files.log" || fail "uqportal --select didn't hand over"
expect_title Documents "--select on a folder didn't show the folder it is in"
sleep 0.8
xdotool key Return
expect_title Reports "--select didn't pick the folder (Enter didn't go into it)"
xdotool key alt+Left
expect_title Documents "Alt+Left after --select"
xdotool key ctrl+Tab ctrl+Tab
expect_title Reports "back on the Reports tab"
echo "ok: uqportal --select showed Documents with the Reports folder picked"
xdotool key ctrl+w
expect_title Pictures "closing the Reports tab"
xdotool key ctrl+shift+Tab
expect_title Documents "back to Documents"

# 4. Drag a file onto a folder row, then undo.
drag() { # from-x from-y to-x to-y (screen)
    xdotool mousemove "$1" "$2" mousedown 1
    for s in 1 2 3 4 5 6 7 8 9 10; do
        xdotool mousemove $(( $1 + ($3 - $1) * s / 10 )) $(( $2 + ($4 - $2) * s / 10 ))
        sleep 0.08
    done
    # The picture is taken beside the drag, not before the drop: a drag held for 0.9 s opens the
    # folder under it, and taking a picture can last longer than that.
    pic=
    [ -z "${5:-}" ] || { shot "$5" & pic=$!; }
    sleep 0.3
    xdotool mouseup 1
    [ -z "$pic" ] || wait "$pic" || true
    sleep 1
}
# Rows (34 px each, the first at y≈${ROW0:-155} below the tab strip): Archive, Reports, budget.ods, notes.txt.
r0=${ROW0:-155}
drag 420 $((r0 + 102)) 420 "$r0" 33-drag-onto-folder
[ -f "$D/Archive/notes.txt" ] && [ ! -e "$D/notes.txt" ] || fail "dragging notes.txt onto Archive didn't move it: $(ls "$D" "$D/Archive")"
xdotool windowfocus "$id"
xdotool key ctrl+z
sleep 1
[ -f "$D/notes.txt" ] && [ ! -e "$D/Archive/notes.txt" ] || fail "Ctrl+Z didn't bring notes.txt back"
echo "ok: a file dragged onto a folder moved into it, and Ctrl+Z brought it back"

# 5. Enter on a file opens it in its app.
xdotool mousemove 420 $((r0 + 102)) click 1
sleep 0.3
xdotool key Return
for _ in $(seq 25); do [ -f "$work/opened" ] && break; sleep 0.2; done
[ "$(cat "$work/opened" 2>/dev/null)" = "$D/notes.txt" ] || fail "Enter on notes.txt didn't open it in the text app: $(cat "$work/opened" 2>/dev/null)"
shot 34-status
echo "ok: Enter on a text file started the app set for text files with that file"

# 7. The trash: Delete sends a file there, Restore brings it back, Delete in the trash asks first.
in_trash() { find "$XDG_DATA_HOME/Trash/files" "$XDG_DATA_HOME/Trash/info" -mindepth 1 2>/dev/null | wc -l; }
side_trash() { xdotool mousemove 70 $((r0 + 137)) click 1; expect_title Trash "the Trash place didn't open"; sleep 0.6; }
t0=$((r0 + 44)) # the trash's first row, below its "Empty trash…" bar
xdotool mousemove 420 $((r0 + 68)) click 1 # budget.ods
sleep 0.3
xdotool key Delete
for _ in $(seq 25); do [ -e "$D/budget.ods" ] || break; sleep 0.2; done
[ ! -e "$D/budget.ods" ] || fail "Delete didn't move budget.ods to the trash"
side_trash
shot 35-trash
xdotool mousemove 420 "$t0" click 3
sleep 0.5
shot 36-trash-menu
xdotool mousemove_relative 30 16 click 1 # Restore, the first entry
for _ in $(seq 25); do [ -f "$D/budget.ods" ] && break; sleep 0.2; done
[ "$(cat "$D/budget.ods" 2>/dev/null)" = "Q3 numbers" ] || fail "Restore didn't put budget.ods back"
[ "$(in_trash)" = 0 ] || fail "Restore left something in the trash"
echo "ok: Delete moved a file to the trash, and Restore in the Trash place put it back"
xdotool key alt+Left
expect_title Documents "back from the trash"
xdotool mousemove 420 $((r0 + 68)) click 1
sleep 0.3
xdotool key Delete
for _ in $(seq 25); do [ -e "$D/budget.ods" ] || break; sleep 0.2; done
side_trash
xdotool mousemove 420 "$t0" click 1
sleep 0.3
xdotool key Delete
sleep 0.6
shot 37-delete-for-good
xdotool key Return # Cancel has the keyboard: Enter must not delete
sleep 0.4
[ "$(in_trash)" = 2 ] || fail "Enter on the question deleted the file"
xdotool key Delete
sleep 0.5
xdotool key Tab space # the Delete button
for _ in $(seq 25); do [ "$(in_trash)" = 0 ] && break; sleep 0.2; done
[ "$(in_trash)" = 0 ] || fail "Delete for good left the file in the trash"
[ ! -e "$D/budget.ods" ] || fail "the deleted file is back in Documents"
echo "ok: Delete in the trash asked first (Enter cancelled), then deleted for good"
xdotool key alt+Left
expect_title Documents "back from the trash"

# 8. Properties: Alt+Enter on a folder counts what is in it; another app can ask for them too.
xdotool mousemove 420 $((r0 + 34)) click 1 # Reports
sleep 0.3
xdotool key alt+Return
sleep 1.2
shot 38-properties
xdotool key Return # Close
sleep 0.3
gdbus call --session --dest org.freedesktop.FileManager1 --object-path /org/freedesktop/FileManager1 \
    --method org.freedesktop.FileManager1.ShowItemProperties "['file://$D/notes.txt']" '' >/dev/null \
    || fail "FileManager1.ShowItemProperties wasn't answered"
sleep 1
shot 39-properties-asked
xdotool key Return
sleep 0.3
echo "ok: Properties opened from Alt+Enter and from another app's request"

# 9. Open with, Always open with, and an app's own entry, from the right-click menu by keys.
menu_on_notes() { xdotool mousemove 420 $((r0 + 68)) click 3; sleep 0.6; }
waitfile() { for _ in $(seq 25); do [ -f "$1" ] && break; sleep 0.2; done; cat "$1" 2>/dev/null || true; }
menu_on_notes
xdotool key Down Down Right # Open, Open with (Open in new tab is for folders)
sleep 0.5
shot 40-open-with
xdotool key Down Return # the second app
[ "$(waitfile "$work/viewed")" = "file://$D/notes.txt" ] || fail "Open with didn't start the second app with the file: $(cat "$work/viewed" 2>/dev/null)"
rm -f "$work/viewed" "$work/opened"
menu_on_notes
xdotool key Down Down Right Down Down Right # ... Always open with
sleep 0.5
shot 41-always-open-with
xdotool key Down Return
sleep 0.6
grep -q '^text/plain=stub-viewer.desktop' "$XDG_CONFIG_HOME/mimeapps.list" || fail "Always open with didn't set the default: $(cat "$XDG_CONFIG_HOME/mimeapps.list")"
xdotool mousemove 420 $((r0 + 68)) click 1
sleep 0.3
xdotool key Return
[ "$(waitfile "$work/viewed")" = "file://$D/notes.txt" ] || fail "Enter didn't open the file in the new default app"
[ ! -e "$work/opened" ] || fail "the old default app was started too"
echo "ok: Open with started another app, and Always open with made it the default"
menu_on_notes
xdotool key Down Down Down Right # Actions
sleep 0.5
shot 42-actions
xdotool key Return
[ "$(waitfile "$work/scanned")" = "$D/notes.txt" ] || fail "the app's right-click entry didn't run on the file: $(cat "$work/scanned" 2>/dev/null)"
echo "ok: an app's own right-click entry ran on the selected file"

# 10. A new file from a template: right-click on empty space (the folder's own menu), New from
# template (its third entry), then a name.
xdotool mousemove 420 $((r0 + 400)) click 3
sleep 0.6
xdotool key Down Down Down Right
sleep 0.6
shot 43-new-from-template
xdotool key Return # Letter.txt, the only template
sleep 0.6
xdotool key ctrl+a
xdotool type --delay 40 'to Ann.txt'
shot 44-template-name
xdotool key Return
for _ in $(seq 25); do [ -f "$D/to Ann.txt" ] && break; sleep 0.2; done
[ "$(cat "$D/to Ann.txt" 2>/dev/null)" = "Dear" ] || fail "New from template didn't make a copy of the template: $(ls "$D")"
xdotool key ctrl+z
for _ in $(seq 25); do [ -e "$D/to Ann.txt" ] || break; sleep 0.2; done
[ ! -e "$D/to Ann.txt" ] || fail "Ctrl+Z didn't take the new file back"
echo "ok: New from template made a copy of the template under the typed name, and Ctrl+Z took it back"

# 11. A file dragged onto a place in the side list moves there.
drag 420 $((r0 + 68)) 70 $((r0 + 101)) 45-drag-onto-place # notes.txt onto Pictures
[ -f "$HOME/Pictures/notes.txt" ] && [ ! -e "$D/notes.txt" ] || fail "dragging notes.txt onto Pictures in the side list didn't move it: $(ls "$D" "$HOME/Pictures")"
xdotool windowfocus "$id"
xdotool key ctrl+z
sleep 1
[ -f "$D/notes.txt" ] && [ ! -e "$HOME/Pictures/notes.txt" ] || fail "Ctrl+Z didn't bring notes.txt back from Pictures"
echo "ok: a file dragged onto a place in the side list moved there, and Ctrl+Z brought it back"

# 12. Two folders side by side: F3 opens the second, a click or F6 says which one the window
# works on, and a file dragged across moves to the other folder.
xdotool key F3
sleep 0.6
xdotool key ctrl+l ctrl+a
xdotool type --delay 40 '~/Pictures'
xdotool key Return
sleep 0.8
[ "$(titled)" = "Documents — uQportal" ] || fail "the window's name followed the right side (it is “$(titled)”)"
xdotool mousemove 300 $((r0 + 96)) click 1 # notes.txt on the left (below the side's name): the left side is worked on
sleep 0.4
shot 47-split
drag 300 $((r0 + 96)) 900 420 48-drag-across
[ -f "$HOME/Pictures/notes.txt" ] && [ ! -e "$D/notes.txt" ] || fail "dragging notes.txt to the right side didn't move it to Pictures: $(ls "$D" "$HOME/Pictures")"
xdotool windowfocus "$id"
xdotool key ctrl+z
sleep 1
[ -f "$D/notes.txt" ] || fail "Ctrl+Z didn't bring notes.txt back from the right side"
# F6 goes to the right side: a new folder is made there, not on the left.
xdotool key F6
sleep 0.4
xdotool key ctrl+shift+n
sleep 0.5
xdotool type --delay 40 'Scans'
xdotool key Return
for _ in $(seq 25); do [ -d "$HOME/Pictures/Scans" ] && break; sleep 0.2; done
[ -d "$HOME/Pictures/Scans" ] && [ ! -e "$D/Scans" ] || fail "after F6 the new folder wasn't made on the right side: $(ls "$D" "$HOME/Pictures")"
xdotool key F3
sleep 0.5
shot 49-split-closed
echo "ok: F3 showed two folders side by side, a drag across moved a file, F6 switched sides, F3 closed it"

# 13. Several things renamed at once: F2 with two files picked, a piece of text swapped in both.
printf 'more\n' > "$D/notes2.txt"
sleep 1.2
xdotool mousemove 420 $((r0 + 68)) click 1
sleep 0.3
xdotool keydown ctrl
sleep 0.1
xdotool mousemove 420 $((r0 + 102)) click 1
sleep 0.1
xdotool keyup ctrl
sleep 0.4
xdotool key F2
sleep 0.6
xdotool type --delay 40 'notes'
xdotool key Tab
xdotool type --delay 40 'memo'
sleep 0.4
shot 50-rename-many
xdotool key Return
for _ in $(seq 25); do [ -f "$D/memo2.txt" ] && break; sleep 0.2; done
[ -f "$D/memo.txt" ] && [ -f "$D/memo2.txt" ] && [ ! -e "$D/notes.txt" ] || fail "renaming two files at once didn't swap the text in both: $(ls "$D")"
xdotool key ctrl+z
for _ in $(seq 25); do [ -f "$D/notes2.txt" ] && break; sleep 0.2; done
[ -f "$D/notes.txt" ] && [ -f "$D/notes2.txt" ] && [ ! -e "$D/memo.txt" ] || fail "one Ctrl+Z didn't take both renames back: $(ls "$D")"
echo "ok: F2 on two files renamed both by swapping a piece of text, and one Ctrl+Z took both back"

# 14. Archives: Compress on the right-click menu packs a file, Extract here unpacks it again.
sleep 1 # the folder shows the undone names again
xdotool mousemove 420 $((r0 + 68)) click 1
menu_on_notes
xdotool key Down Down Down Down Right # Open, Open with, Actions, Compress
sleep 0.5
shot 51-compress
xdotool key Return # the first kind: notes.zip
for _ in $(seq 25); do [ -f "$D/notes.zip" ] && break; sleep 0.2; done
[ -f "$D/notes.zip" ] || fail "Compress didn't make notes.zip: $(ls -A "$D")"
sleep 1.2 # until the folder lists it
gdbus call --session --dest org.freedesktop.FileManager1 --object-path /org/freedesktop/FileManager1 \
    --method org.freedesktop.FileManager1.ShowItems "['file://$D/notes.zip']" '' >/dev/null
sleep 1
xdotool mousemove 800 600 key Menu
sleep 0.6
xdotool mousemove 300 600 # off the menu (moved up to fit), still in the window, so keys pick
sleep 0.3
shot 52-extract
xdotool key Down Down Down Down Return # Open, Open with (Other app…), Show what's inside, Extract here
for _ in $(seq 25); do [ -f "$D/notes (copy).txt" ] && break; sleep 0.2; done
[ "$(cat "$D/notes (copy).txt" 2>/dev/null)" = "$(cat "$D/notes.txt")" ] || fail "Extract here didn't unpack notes.zip beside it: $(ls -A "$D")"
ls -A "$D" | grep -q uqpart && fail "unpacking left a part folder behind: $(ls -A "$D")"
xdotool key ctrl+z
for _ in $(seq 25); do [ -e "$D/notes (copy).txt" ] || break; sleep 0.2; done
[ ! -e "$D/notes (copy).txt" ] && [ -f "$D/notes.zip" ] || fail "Ctrl+Z didn't take the unpacked file back: $(ls -A "$D")"
echo "ok: Compress packed a file into a zip, Extract here unpacked it under a free name, Ctrl+Z took that back"

# 15. Settings changed from outside (uQ Settings does it this way) reach the open window.
"$build/uqportal" config set confirm_trash true >/dev/null
sleep 0.8
xdotool key Delete # notes.zip is still picked
sleep 0.6
shot 53-ask-before-trash
xdotool key Return
sleep 0.5
[ -f "$D/notes.zip" ] || fail "with confirm_trash, Enter on the question still moved the file to the trash"
xdotool key Delete
sleep 0.5
xdotool key Tab space
for _ in $(seq 25); do [ -e "$D/notes.zip" ] || break; sleep 0.2; done
[ ! -e "$D/notes.zip" ] || fail "the question's button didn't move the file to the trash"
"$build/uqportal" config set confirm_trash false >/dev/null
"$build/uqportal" config set single_click true >/dev/null
sleep 0.8
xdotool mousemove 500 ${ROW_Y:-155} click 1 # a folder row: Archive or Reports
for _ in $(seq 25); do case "$(titled)" in Archive*|Reports*) break ;; esac; sleep 0.2; done
case "$(titled)" in Archive*|Reports*) ;; *) fail "with single_click, one click didn't open the folder (the window is “$(titled)”)" ;; esac
"$build/uqportal" config set single_click false >/dev/null
echo "ok: settings changed from outside applied at once: Delete asked first, one click opened a folder"

# 16. Quick look: Space on a file, Enter there opens it in its app, Space on a picture.
xdotool key alt+Up
expect_title Documents "Alt+Up didn't come back to Documents"
gdbus call --session --dest org.freedesktop.FileManager1 --object-path /org/freedesktop/FileManager1 \
    --method org.freedesktop.FileManager1.ShowItems "['file://$D/notes.txt']" '' >/dev/null
sleep 1
xdotool mousemove 500 223 click 1 key space # the list has the keyboard once notes.txt is clicked
sleep 0.8
shot 54-quick-look
rm -f "$work/opened" "$work/viewed" # step 9 may have made the viewer the default app
xdotool key Down Return # on to the next file, and open that one
for _ in $(seq 25); do [ -f "$work/opened" ] || [ -f "$work/viewed" ] && break; sleep 0.2; done
case "$(cat "$work/opened" "$work/viewed" 2>/dev/null)" in *"$D/notes2.txt") ;; *) fail "Down then Enter in quick look didn't open the next file" ;; esac
gdbus call --session --dest org.freedesktop.FileManager1 --object-path /org/freedesktop/FileManager1 \
    --method org.freedesktop.FileManager1.ShowItems "['file://$HOME/Pictures/logo.svg']" '' >/dev/null
sleep 1
xdotool key space # Show in folder left the list with the keyboard
sleep 1
shot 55-quick-look-picture
xdotool key space
echo "ok: Space showed a text file and a picture large; Down went to the next file and Enter opened it"

# 17. oysterAV's word on a folder.
. "$(dirname "$0")/files-scan.sh"

# 18. Searching inside files.
. "$(dirname "$0")/files-search.sh"

# 19. A terminal here, and the folder's own Actions.
. "$(dirname "$0")/files-terminal.sh"

# 21. Shift+Delete and Alt+Home.
. "$(dirname "$0")/files-keys.sh"

# 25. Column headings from the keyboard.
. "$(dirname "$0")/files-nav.sh"

# 22. Inside an archive.
. "$(dirname "$0")/files-archive.sh"

# 23. uQexec's submenu on Windows programs and Wine prefixes.
. "$(dirname "$0")/files-uqexec.sh"

# 24. GutCheck's Git menu.
. "$(dirname "$0")/files-git.sh"

# 6. The commands without a window.
"$build/uqportal" status | grep -q '"enabled"' || fail "uqportal status no longer answers"
if "$build/uqportal" statsu 2>"$work/typo.err"; then fail "a typo opened something"; fi
grep -q "neither a command nor a file or folder" "$work/typo.err" || fail "a typo wasn't explained"
echo "ok: status still answers, and a mistyped command is refused"

if grep -E "TypeError|ReferenceError|Unable to assign|is not a function" "$out/files.log"; then
    fail "the window logged QML errors"
fi
xdotool key ctrl+q
for _ in $(seq 25); do kill -0 $app 2>/dev/null || break; sleep 0.2; done
kill -0 $app 2>/dev/null && fail "Ctrl+Q didn't end uqportal"
[ "$(cat "$XDG_STATE_HOME/uqportal/window-files" 2>/dev/null)" = 1120x690 ] || fail "the window's size wasn't remembered"

# 20. D-Bus starts uqportal for "Show in folder".
. "$(dirname "$0")/files-activation.sh"
echo "all file manager checks passed"
