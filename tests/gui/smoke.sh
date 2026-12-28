#!/bin/sh
# The real service under Xvfb on its own session bus, driven with real key presses (xdotool):
#   1. OpenFile: type to search, Enter, and the reply names the file;
#   2. SaveFile: the suggested name, Enter, the reply names the file in the start folder;
#   3. ChooseApplication: the last choice is selected, Enter answers it;
#   4. file actions in the picker: Copy + Paste, Rename (F2), New folder, Delete (which does nothing there) and the
#      right-click menu;
#   6. (with SMOKE_DEAD_MOUNT=DIR and SMOKE_DEAD_PID=PID: a FUSE network mount such as sshfs, and
#      the process serving it) the server stops answering: the dialog still opens at once, a
#      bookmark to it is listed, opening it says it is waiting, and another folder still works;
#   5. through xdg-desktop-portal itself (when installed): `uqportal enable` sends its
#      FileChooser to uqportal, and the app's Response carries the picked file; the portals
#      the other interfaces stand behind are offered (tests/gui/portals.sh);
#  11.-15. the other interfaces: Access, Email, Account, DynamicLauncher, Print (tests/gui/portals.sh).
# Screenshots of each dialog go to OUT (default shots/).
#
#   sh tests/gui/smoke.sh BUILD_DIR [OUT]
set -eu
build=$(cd "${1:?usage: smoke.sh BUILD_DIR [OUT]}" && pwd)
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../.." && pwd)
out=${2:-shots}
mkdir -p "$out"
out=$(cd "$out" && pwd)

if [ -z "${SMOKE_INNER:-}" ]; then
    export SMOKE_INNER=1
    export DISPLAY=:97
    Xvfb :97 -noreset -screen 0 1280x800x24 >/dev/null 2>&1 &
    xvfb=$!
    trap 'kill $xvfb 2>/dev/null || true' EXIT
    sleep 1
    dbus-run-session -- sh ${SMOKE_TRACE:+-x} "$0" "$build" "$out"
    exit $?
fi

work=$(mktemp -d)
export HOME="$work/home" XDG_CONFIG_HOME="$work/home/.config" XDG_STATE_HOME="$work/home/.local/state"
mkdir -p "$XDG_CONFIG_HOME/uqportal" && printf 'view = list\n' > "$XDG_CONFIG_HOME/uqportal/config" # rows where the clicks expect them
export XDG_DATA_HOME="$work/home/.local/share" XDG_CURRENT_DESKTOP=Hyprland
export QT_QUICK_BACKEND=software QT_QPA_PLATFORM=xcb UQPORTAL_NO_RESTART=1 UQPORTAL_SLOW_COPY_MS=400
export UQPORTAL_UQ_TOKENS="$here/tokens.json"
# No CUPS: the print window offers only Print to file, whatever this machine has.
export CUPS_SERVER="$work/no-cups.sock"
mkdir -p "$HOME/Documents/Reports" "$HOME/Pictures" "$HOME/Downloads" "$XDG_CONFIG_HOME/gtk-3.0"
printf 'Q3 numbers\n' > "$HOME/Documents/budget-2026.ods"
printf 'notes\n' > "$HOME/Documents/meeting notes.txt"
printf 'draft\n' > "$HOME/Documents/letter.odt"
cp "$repo/icons/io.github.asafelobotomy.uqportal.svg" "$HOME/Pictures/logo.svg"
printf 'file://%s/Documents/Reports Reports\n' "$HOME" > "$XDG_CONFIG_HOME/gtk-3.0/bookmarks"
cat > "$XDG_CONFIG_HOME/user-dirs.dirs" <<EOF
XDG_DOCUMENTS_DIR="\$HOME/Documents"
XDG_PICTURES_DIR="\$HOME/Pictures"
XDG_DOWNLOAD_DIR="\$HOME/Downloads"
EOF

"$build/uqportal" service 2>"$out/service.log" &
svc=$!
trap 'kill $svc 2>/dev/null || true; rm -rf "$work"' EXIT
for _ in $(seq 50); do
    gdbus introspect --session --dest org.freedesktop.impl.portal.desktop.uq \
        --object-path /org/freedesktop/portal/desktop >/dev/null 2>&1 && break
    sleep 0.2
done

# A path as a portal byte string (ay with its NUL), in gdbus's notation.
ay() { printf '<@ay [%s0]>' "$(printf '%s' "$1" | od -An -tu1 -v | tr -s ' \n' ',' | sed 's/^,//')"; }
fail() { echo "FAIL: $*" >&2; exit 1; }
# Waits for a window titled $1, gives it the keyboard, takes a screenshot as $2.
window() {
    for _ in $(seq 60); do
        id=$(xdotool search --name "$1" 2>/dev/null | head -n1 || true)
        [ -n "$id" ] && break
        sleep 0.2
    done
    [ -n "${id:-}" ] || { tail -n 30 "$work/xdp.log" 2>/dev/null >&2; fail "no window called $1"; }
    xdotool windowactivate --sync "$id" 2>/dev/null || xdotool windowfocus "$id"
    sleep 1
    import -window root "$out/$2.png"
}
call() { # member signature-free args...
    gdbus call --session --timeout 60 --dest org.freedesktop.impl.portal.desktop.uq \
        --object-path /org/freedesktop/portal/desktop --method "$@"
}
. "$here/portals.sh"

if [ -z "${ONLY_PORTAL:-}" ]; then
# 1. Open: start in Documents, type "budget", Enter.
call org.freedesktop.impl.portal.FileChooser.OpenFile /org/freedesktop/portal/desktop/request/1_1/t1 \
    org.mozilla.firefox '' 'Upload a file' \
    "{'current_folder': $(ay "$HOME/Documents"), 'filters': <[('Spreadsheets', [(uint32 0, '*.ods')]), ('All files', [(uint32 0, '*')])]>, 'current_filter': <('All files', [(uint32 0, '*')])>}" \
    > "$work/open.out" &
caller=$!
window 'Upload a file' 1-open
xdotool type --delay 80 budget
sleep 0.6
import -window root "$out/2-open-search.png"
xdotool key Down Return
wait $caller || fail "OpenFile call failed"
grep -q "^(uint32 0, " "$work/open.out" && grep -q "'uris': <\['file://$HOME/Documents/budget-2026.ods'\]>" "$work/open.out" \
    || fail "OpenFile answered $(cat "$work/open.out")"
echo "ok: OpenFile picked budget-2026.ods"

# 2. Save: suggested name, Enter. The folder is the one Firefox used last (Documents).
call org.freedesktop.impl.portal.FileChooser.SaveFile /org/freedesktop/portal/desktop/request/1_1/t2 \
    org.mozilla.firefox '' 'Save page' "{'current_name': <'page.html'>}" > "$work/save.out" &
caller=$!
window 'Save page' 3-save
xdotool key Return
wait $caller || fail "SaveFile call failed"
grep -q "'uris': <\['file://$HOME/Documents/page.html'\]>" "$work/save.out" || fail "SaveFile answered $(cat "$work/save.out")"
echo "ok: SaveFile wrote into the last folder"

# 3. Open with: the last choice is preselected.
mkdir -p "$XDG_DATA_HOME/applications"
for app in org.kde.kate:Kate org.gnome.TextEditor:Text\ Editor io.github.asafelobotomy.uqword:uQword; do
    printf '[Desktop Entry]\nType=Application\nName=%s\nComment=Edit text\nIcon=accessories-text-editor\nExec=true\n' \
        "${app#*:}" > "$XDG_DATA_HOME/applications/${app%%:*}.desktop"
done
call org.freedesktop.impl.portal.AppChooser.ChooseApplication /org/freedesktop/portal/desktop/request/1_1/t3 \
    org.kde.dolphin '' "['org.kde.kate', 'org.gnome.TextEditor', 'io.github.asafelobotomy.uqword']" \
    "{'last_choice': <'io.github.asafelobotomy.uqword'>, 'content_type': <'text/plain'>, 'filename': <'meeting notes.txt'>}" \
    > "$work/app.out" &
caller=$!
window 'Open “meeting notes.txt” with' 4-open-with
xdotool key Return
wait $caller || fail "ChooseApplication call failed"
grep -q "{'choice': <'io.github.asafelobotomy.uqword'>}" "$work/app.out" || fail "ChooseApplication answered $(cat "$work/app.out")"
echo "ok: ChooseApplication answered the last choice"

# 4. File actions: Copy + Paste, F2, New folder, Delete (does nothing in the picker), the right-click menu.
call org.freedesktop.impl.portal.FileChooser.OpenFile /org/freedesktop/portal/desktop/request/1_1/t4 \
    org.mozilla.firefox '' 'Pick a file' "{'current_folder': $(ay "$HOME/Documents")}" > "$work/acts.out" &
caller=$!
window 'Pick a file' 6-actions
D="$HOME/Documents"
xdotool key Down Down ctrl+c ctrl+v
sleep 1.2
[ -f "$D/budget-2026 (copy).ods" ] || fail "Copy + Paste made no copy: $(ls "$D")"
echo "ok: Copy + Paste kept both as “budget-2026 (copy).ods”"
xdotool key F2
sleep 0.6
import -window root "$out/7-rename.png"
xdotool type --delay 60 q3
xdotool key Return
sleep 1
[ -f "$D/q3.ods" ] && [ ! -e "$D/budget-2026.ods" ] || fail "F2 didn't rename: $(ls "$D")"
echo "ok: F2 renamed to q3.ods"
xdotool key ctrl+shift+n
sleep 0.5
xdotool type --delay 60 Archive
xdotool key Return
sleep 1
[ -d "$D/Archive" ] || fail "New folder made nothing: $(ls "$D")"
# The picker is for choosing a file: Delete (and Cut) do nothing there.
xdotool key Delete
sleep 1
[ -d "$D/Archive" ] && [ ! -e "$XDG_DATA_HOME/Trash/files/Archive" ] || fail "Delete in the picker trashed the new folder"
echo "ok: New folder made one, and Delete in the picker left it alone"
# A name clash: q3.ods is copied into Archive, which has an older q3.ods. The question shows,
# Replace sends the old one to the trash, and Ctrl+Z puts everything back.
printf 'old numbers\n' > "$D/Archive/q3.ods"
touch -d '2 days ago' "$D/Archive/q3.ods"
xdotool type --delay 80 q3
sleep 0.6
xdotool key Down ctrl+c
xdotool key ctrl+l
sleep 0.3
xdotool key ctrl+a
xdotool type --delay 20 "$D/Archive"
xdotool key Return
sleep 1
xdotool key ctrl+v
sleep 1
import -window root "$out/17-conflict.png"
[ "$(cat "$D/Archive/q3.ods")" = "old numbers" ] || fail "the clash was settled without asking"
xdotool key shift+Tab space
sleep 1.2
[ "$(cat "$D/Archive/q3.ods")" = "Q3 numbers" ] || fail "Replace didn't put the new file in: $(cat "$D/Archive/q3.ods")"
[ "$(cat "$XDG_DATA_HOME/Trash/files/q3.ods")" = "old numbers" ] || fail "Replace didn't send the old file to the trash"
echo "ok: a name clash asked first; Replace sent the old file to the trash"
xdotool key ctrl+z
sleep 1
[ "$(cat "$D/Archive/q3.ods")" = "old numbers" ] && [ -f "$D/q3.ods" ] || fail "Ctrl+Z didn't undo the replace"
echo "ok: Ctrl+Z put the old file back"
# A copy that takes a while shows its progress and can be stopped; no part file is left.
head -c 12000000 /dev/zero > "$D/big.iso"
xdotool key ctrl+l
sleep 0.3
xdotool key ctrl+a
xdotool type --delay 20 "$D"
xdotool key Return
sleep 1
xdotool type --delay 80 big
sleep 0.6
xdotool key Down ctrl+c
xdotool key ctrl+l
sleep 0.3
xdotool key ctrl+a
xdotool type --delay 20 "$D/Archive"
xdotool key Return
sleep 1
xdotool key ctrl+v
sleep 1.5
import -window root "$out/18-progress.png"
[ -n "$(find "$D/Archive" -name '.big.iso.uqpart*')" ] || fail "no copy in progress to stop: $(ls -a "$D/Archive")"
bar=$(xdotool search --name 'Pick a file' | head -n1)
eval "$(xdotool getwindowgeometry --shell "$bar")"
xdotool mousemove $((X + WIDTH - 50)) $((Y + HEIGHT - 82)) click 1
sleep 1.5
import -window root "$out/19-stopped.png"
[ -z "$(ls -A "$D/Archive" | grep -v '^q3.ods$')" ] || fail "Stop left something behind: $(ls -A "$D/Archive")"
echo "ok: a long copy showed progress, Stop ended it and left no part file"
xdotool mousemove --window "$id" 520 150 click 3
sleep 0.6
import -window root "$out/8-menu.png"
xdotool key Escape
sleep 0.3
xdotool key Escape
wait $caller || fail "OpenFile call failed"
grep -q "^(uint32 1, " "$work/acts.out" || fail "Escape answered $(cat "$work/acts.out")"
echo "ok: right-click menu shown, Escape cancelled"

# 7. Thumbnails and the grid: pictures (and a video, when ffmpeg and ffmpegthumbnailer are there)
#    get thumbnails in the shared cache, shown in the grid (Ctrl+2) and the list (Ctrl+1).
P="$HOME/Pictures"
for c in tomato:sunset gold:beach seagreen:forest steelblue:lake orchid:flowers; do
    magick -size 640x420 "gradient:${c%%:*}-white" -fill white -pointsize 60 -gravity center \
        -annotate 0 "${c#*:}" "$P/${c#*:}.jpg" 2>/dev/null || convert -size 640x420 "gradient:${c%%:*}-white" "$P/${c#*:}.jpg"
done
if command -v ffmpeg >/dev/null && command -v ffmpegthumbnailer >/dev/null; then
    ffmpeg -loglevel error -f lavfi -i testsrc=duration=2:size=640x360:rate=10 "$P/holiday clip.mp4"
fi
call org.freedesktop.impl.portal.FileChooser.OpenFile /org/freedesktop/portal/desktop/request/1_1/t7 \
    org.gnome.Loupe '' 'Pick pictures' "{'current_folder': $(ay "$P"), 'multiple': <true>}" > "$work/grid.out" &
caller=$!
window 'Pick pictures' 11-list-thumbs-start
xdotool key ctrl+2
sleep 2.5
import -window root "$out/11-grid.png"
n=$(ls "${XDG_CACHE_HOME:-$HOME/.cache}/thumbnails/large" 2>/dev/null | wc -l)
[ "$n" -ge 5 ] || fail "the grid made $n thumbnails in the shared cache"
echo "ok: grid view made $n thumbnails in ~/.cache/thumbnails/large"
xdotool key ctrl+1
sleep 1.5
import -window root "$out/12-list-thumbs.png"
xdotool key Escape
wait $caller || true
grep -q "^(uint32 1, " "$work/grid.out" || fail "Escape answered $(cat "$work/grid.out")"
echo "ok: list view shows thumbnails too"

# 8. Drag and drop with another app: a picked file dragged out arrives as its file:// URI, and a
#    file dragged in takes the dialog to its folder with it picked.
qmlbin=$(command -v qml6 || command -v qml || echo /usr/lib/qt6/bin/qml)
if [ -x "$qmlbin" ]; then
    "$qmlbin" "$here/dnd-peer.qml" "$P/lake.jpg" > "$out/peer.log" 2>&1 &
    peer=$!
    for _ in $(seq 50); do pid=$(xdotool search --name 'DnD peer' 2>/dev/null | head -n1 || true); [ -n "$pid" ] && break; sleep 0.2; done
    [ -n "${pid:-}" ] || fail "the drag and drop peer didn't start"
    xdotool windowmove "$pid" 995 0
    call org.freedesktop.impl.portal.FileChooser.OpenFile /org/freedesktop/portal/desktop/request/1_1/t8 \
        org.gnome.Loupe '' 'Drop test' "{'current_folder': $(ay "$P")}" > "$work/dnd.out" &
    caller=$!
    window 'Drop test' 13-dnd-start
    drag() { # from-x from-y to-x to-y (screen)
        xdotool mousemove "$1" "$2" mousedown 1
        for s in 1 2 3 4 5 6 7 8 9 10; do
            xdotool mousemove $(( $1 + ($3 - $1) * s / 10 )) $(( $2 + ($4 - $2) * s / 10 ))
            sleep 0.08
        done
        sleep 0.3
        [ -z "${SMOKE_TRACE:-}" ] || import -window root "$out/drag-$1.png"
        xdotool mouseup 1
        sleep 0.8
    }
    drag 300 164 1130 300 # the first row (beach.jpg) onto the peer's drop half
    got=$(xdotool getwindowname "$pid")
    [ "$got" = "DnD got file://$P/beach.jpg" ] || fail "dragging out gave: $got"
    echo "ok: a file dragged out of the dialog reached another app as file://…/beach.jpg"
    call org.freedesktop.impl.portal.FileChooser.OpenFile /org/freedesktop/portal/desktop/request/1_1/t9 \
        org.gnome.Loupe '' 'Drop in' "{'current_folder': $(ay "$HOME/Documents")}" > "$work/dnd2.out" &
    caller2=$!
    window 'Drop in' 14-drop-in-start
    xdotool windowraise "$pid"
    drag 1130 100 500 300 # the peer's lake.jpg onto the dialog
    import -window root "$out/14-drop-in.png"
    xdotool windowfocus "$id" # no window manager here: the drag left the keyboard on the peer
    sleep 0.3
    xdotool key Return
    wait $caller2 || fail "OpenFile call failed: $(cat "$work/dnd2.out")"
    grep -q "'uris': <\['file://$P/lake.jpg'\]>" "$work/dnd2.out" || fail "after a drop the dialog answered $(cat "$work/dnd2.out")"
    echo "ok: a file dropped in from another app was picked (lake.jpg)"
    xdotool windowfocus "$(xdotool search --name 'Drop test' | head -n1)"
    sleep 0.3
    xdotool key Escape
    kill $peer 2>/dev/null || true
    wait $caller || true
fi

# 9. Recent: the files apps used lately (recently-used.xbel), newest first.
D="$HOME/Documents"
{
    echo '<?xml version="1.0" encoding="UTF-8"?><xbel version="1.0">'
    echo "<bookmark href=\"file://$D/letter.odt\" added=\"2026-11-01T10:00:00Z\" modified=\"2026-11-01T10:00:00Z\" visited=\"2026-11-01T10:00:00Z\"/>"
    echo "<bookmark href=\"file://$P/sunset.jpg\" added=\"2026-12-01T10:00:00Z\" modified=\"2026-12-01T10:00:00Z\" visited=\"2026-12-01T10:00:00Z\"/>"
    echo "<bookmark href=\"file://$D/meeting%20notes.txt\" added=\"2026-11-20T10:00:00Z\" modified=\"2026-11-20T10:00:00Z\" visited=\"2026-11-20T10:00:00Z\"/>"
    echo '</xbel>'
} > "$XDG_DATA_HOME/recently-used.xbel"
call org.freedesktop.impl.portal.FileChooser.OpenFile /org/freedesktop/portal/desktop/request/1_1/t10 \
    org.mozilla.firefox '' 'Recent files' "{'current_folder': $(ay "$HOME")}" > "$work/recent.out" &
caller=$!
window 'Recent files' 15-recent-start
xdotool mousemove --window "$id" 77 428 click 1 # Recent, under the Recent heading
sleep 1.2
import -window root "$out/15-recent.png"
xdotool windowsize "$id" 1100 700 # the next dialog opens at this size
sleep 0.5
xdotool key Down Return
wait $caller || fail "OpenFile call failed"
grep -q "'uris': <\['file://$P/sunset.jpg'\]>" "$work/recent.out" || fail "Recent answered $(cat "$work/recent.out")"
echo "ok: Recent lists the newest used file first (sunset.jpg)"

# 10. Search below the folder: from Home, "meeting" finds Documents/meeting notes.txt.
call org.freedesktop.impl.portal.FileChooser.OpenFile /org/freedesktop/portal/desktop/request/1_1/t11 \
    org.mozilla.firefox '' 'Search below' "{'current_folder': $(ay "$HOME")}" > "$work/deep.out" &
caller=$!
window 'Search below' 16-search-start
geo=$(xdotool getwindowgeometry "$id" | sed -n 's/.*Geometry: //p')
[ "$geo" = 1100x700 ] || fail "the dialog didn't open at the size it was left at: $geo"
echo "ok: the dialog opened at the size the last one was left at (1100x700)"
xdotool type --delay 60 meeting
sleep 1.5
import -window root "$out/16-search-below.png"
xdotool key Down Return
wait $caller || fail "OpenFile call failed"
grep -q "'uris': <\['file://$D/meeting%20notes.txt'\]>" "$work/deep.out" || fail "search below answered $(cat "$work/deep.out")"
echo "ok: searching from Home found Documents/meeting notes.txt"

# 6. A network mount whose server has gone away (KDE bugs 519205, 363185: pickers freeze).
if [ -n "${SMOKE_DEAD_MOUNT:-}" ] && [ -n "${SMOKE_DEAD_PID:-}" ]; then
    printf 'file://%s NAS\n' "$SMOKE_DEAD_MOUNT" >> "$XDG_CONFIG_HOME/gtk-3.0/bookmarks"
    kill -STOP "$SMOKE_DEAD_PID"
    trap 'kill -CONT $SMOKE_DEAD_PID 2>/dev/null; kill $svc 2>/dev/null || true; rm -rf "$work"' EXIT
    t0=$(date +%s%N)
    call org.freedesktop.impl.portal.FileChooser.OpenFile /org/freedesktop/portal/desktop/request/1_1/t6 \
        org.mozilla.firefox '' 'Dead mount' "{'current_folder': $(ay "$SMOKE_DEAD_MOUNT")}" > "$work/dead.out" &
    caller=$!
    window 'Dead mount' 10-dead-start
    ms=$(( ($(date +%s%N) - t0) / 1000000 ))
    [ "$ms" -lt 5000 ] || fail "the dialog took ${ms} ms to open over a dead mount"
    echo "ok: dialog opened in ${ms} ms with the requested network folder not answering"
    # Typing "/" in the list starts a location.
    xdotool type --delay 40 "$SMOKE_DEAD_MOUNT"
    xdotool key Return
    sleep 2.5
    import -window root "$out/10-dead-mount.png"
    xdotool type --delay 40 "~/Documents/"
    xdotool key Return
    sleep 1
    xdotool type --delay 60 letter
    sleep 0.5
    xdotool key Down Return
    wait $caller || fail "OpenFile call failed"
    kill -CONT "$SMOKE_DEAD_PID"
    grep -q "'uris': <\['file://$HOME/Documents/letter.odt'\]>" "$work/dead.out" \
        || fail "after the dead mount the dialog answered $(cat "$work/dead.out")"
    echo "ok: waiting on the dead mount, then picked letter.odt from Documents"
fi
portals_direct

fi
# 5. Through xdg-desktop-portal, as an app sees it.
xdp=/usr/lib/xdg-desktop-portal
if [ -x "$xdp" ] && [ -f "$repo/data/uq.portal" ]; then
    "$build/uqportal" enable >/dev/null
    mkdir -p "$work/portals"
    cp "$repo/data/uq.portal" "$work/portals/"
    # With XDG_DESKTOP_PORTAL_DIR set, the frontend reads portals.conf only from there too.
    cp "$XDG_CONFIG_HOME/xdg-desktop-portal/hyprland-portals.conf" "$work/portals/"
    # The frontend checks a launcher's icon in a bubblewrap sandbox, which a CI container can't make.
    XDP_VALIDATE_ICON_INSECURE=1 XDG_DESKTOP_PORTAL_DIR="$work/portals" G_MESSAGES_DEBUG=all "$xdp" -r -v >"$work/xdp.log" 2>&1 &
    xdpid=$!
    sleep 2
    python3 "$here/portal-client.py" file 'Attach a file' "$HOME/Pictures" > "$work/client.out" &
    client=$!
    window 'Attach a file' 9-through-portal
    xdotool type --delay 60 logo
    sleep 0.5
    xdotool key Down Return
    wait $client || true
    grep -q "^0 file://$HOME/Pictures/logo.svg" "$work/client.out" \
        || { tail -n 20 "$work/xdp.log" >&2; fail "the app got: $(cat "$work/client.out")"; }
    echo "ok: xdg-desktop-portal used uqportal's FileChooser"
    portals_through_xdp
    kill $xdpid 2>/dev/null || true
fi
echo "all smoke checks passed"
