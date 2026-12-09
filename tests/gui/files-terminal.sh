# Sourced by files.sh (step 19): with nothing selected, Shift+F4 opens a terminal in the folder on
# show and the right-click menu's Actions are the folder's own. The stand-in terminal ($TERMINAL)
# is in files-stubs.sh.
"$build/uqportal" "$D/Archive" 2>>"$out/files.log" || fail "uqportal didn't hand over Archive"
expect_title Archive "the window didn't open Archive"
sleep 0.6
xdotool key shift+F4
[ "$(waitfile "$work/terminal")" = "$D/Archive" ] || fail "Shift+F4 didn't open the terminal in Archive: $(cat "$work/terminal" 2>/dev/null)"
cat > "$XDG_DATA_HOME/kio/servicemenus/stub-here.desktop" <<EOF
[Desktop Entry]
Type=Service
MimeType=inode/directory;
Actions=here;
[Desktop Action here]
Name=Do something here
Exec=$work/bin/stub-scan %f
EOF
chmod +x "$XDG_DATA_HOME/kio/servicemenus/stub-here.desktop"
rm -f "$work/scanned"
xdotool mousemove 600 450 click 3 # empty space: nothing is selected
sleep 0.6
xdotool key Down Down Down Down Down Right # New folder, New file, New from template, (Paste is off), Undo, Actions
sleep 0.5
shot 57-folder-actions
xdotool key Return
[ "$(waitfile "$work/scanned")" = "$D/Archive" ] || fail "Actions with nothing selected didn't run on the folder: $(cat "$work/scanned" 2>/dev/null)"
rm -f "$XDG_DATA_HOME/kio/servicemenus/stub-here.desktop"
xdotool key ctrl+w
echo "ok: Shift+F4 opened a terminal in the folder, and Actions with nothing selected ran on the folder"
