# Sourced by files.sh (step 21): Shift+Delete deletes for good after asking (Enter cancels), a
# bookmark is renamed and removed from the side list, and Alt+Home goes to the home folder.
printf 'old\n' > "$D/Archive/old.txt"
trashed=$(in_trash)
"$build/uqportal" --select "$D/Archive/old.txt" 2>>"$out/files.log" || fail "uqportal --select didn't hand over"
expect_title Archive "--select didn't show Archive"
sleep 0.8
xdotool key shift+Delete
sleep 0.6
shot 59-delete-for-good
xdotool key Return # Cancel has the keyboard
sleep 0.4
[ -f "$D/Archive/old.txt" ] || fail "Enter on Shift+Delete's question deleted the file"
xdotool key shift+Delete
sleep 0.5
xdotool key Tab space # the Delete button
for _ in $(seq 25); do [ -e "$D/Archive/old.txt" ] || break; sleep 0.2; done
[ ! -e "$D/Archive/old.txt" ] || fail "Shift+Delete didn't delete the file"
[ "$(in_trash)" = "$trashed" ] || fail "Shift+Delete moved the file to the trash"
# A bookmark (Ctrl+D) is renamed and removed from its right-click menu in the side list: Home,
# Recent, Documents, Music, Pictures, Trash, then the Bookmarks heading and Archive.
bookmarks="$XDG_CONFIG_HOME/gtk-3.0/bookmarks"
xdotool mousemove 540 450 click 1 # the empty list has the keyboard again after the question
sleep 0.3
xdotool key ctrl+d
for _ in $(seq 25); do grep -qx "file://$D/Archive" "$bookmarks" 2>/dev/null && break; sleep 0.2; done
grep -qx "file://$D/Archive" "$bookmarks" || fail "Ctrl+D didn't bookmark Archive: $(cat "$bookmarks" 2>/dev/null)"
sleep 0.5
xdotool mousemove 70 $((r0 + 211)) click 3
sleep 0.6
shot 60-bookmark-menu
xdotool key Down Down Return # Open, Rename…
sleep 0.6
xdotool type --delay 40 'Old stuff'
xdotool key Return
for _ in $(seq 25); do grep -qx "file://$D/Archive Old stuff" "$bookmarks" && break; sleep 0.2; done
grep -qx "file://$D/Archive Old stuff" "$bookmarks" || fail "Rename… didn't relabel the bookmark: $(cat "$bookmarks")"
sleep 0.5
xdotool mousemove 70 $((r0 + 211)) click 3
sleep 0.6
xdotool key Down Down Down Return # Open, Rename…, Remove from bookmarks
for _ in $(seq 25); do grep -q Archive "$bookmarks" || break; sleep 0.2; done
grep -q Archive "$bookmarks" && fail "Remove from bookmarks left it: $(cat "$bookmarks")"
xdotool key alt+Home
expect_title Home "Alt+Home didn't go to the home folder"
xdotool key ctrl+w
echo "ok: Shift+Delete asked (Enter cancelled), then deleted for good; a bookmark was renamed and removed; Alt+Home went home"
