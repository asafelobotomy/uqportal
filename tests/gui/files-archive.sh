# Sourced by files.sh (step 22): an archive shown like a folder. In and out of a folder in it,
# a file in it opened (taken out to /tmp first) and taken out next to the archive, back out to
# the folder it is in, and Delete changes nothing in it.
mkdir -p "$work/zip/docs" "$work/packed"
printf 'hi\n' > "$work/zip/docs/readme.txt"
printf 'x\n' > "$work/zip/top.txt"
(cd "$work/zip" && bsdtar --format zip -cf "$work/packed/bundle.zip" top.txt docs/readme.txt) || fail "couldn't make bundle.zip"
"$build/uqportal" --archive "$work/packed/bundle.zip" 2>>"$out/files.log" || fail "uqportal --archive didn't hand over"
expect_title bundle.zip "--archive didn't show what is in the archive"
sleep 0.8
shot 61-archive
xdotool key Down Return # docs, the first row
expect_title docs "Enter on a folder in the archive didn't go into it"
sleep 0.6
rm -f "$work/opened" "$work/viewed"
xdotool key Down Return # readme.txt, opened by whichever stub opens text now
for _ in $(seq 25); do cat "$work/opened" "$work/viewed" 2>/dev/null | grep -q '/readme.txt$' && break; sleep 0.2; done
took=$(cat "$work/opened" "$work/viewed" 2>/dev/null | grep '/readme.txt$' | head -n1)
took=${took#file://} # a stub whose Exec takes URLs gets one
[ -n "$took" ] || fail "Enter on a file in the archive didn't open it"
[ "$(cat "$took")" = hi ] || fail "the file opened from the archive isn't what is in it: $took"
case "$took" in "$work"/*) fail "the file opened from the archive was taken out next to it" ;; esac
xdotool mousemove 400 155 click 1 # readme.txt again: the list is read afresh after a file is taken out to open
sleep 0.4
xdotool key shift+F10
sleep 0.6
xdotool mousemove 600 600 # off the menu, still in the window
sleep 0.3
shot 62-archive-menu
xdotool key Down Down Return # Open, Extract next to the archive
[ "$(waitfile "$work/packed/readme.txt")" = hi ] || fail "Extract next to the archive didn't take readme.txt out"
xdotool key Delete
sleep 0.6
bsdtar -tf "$work/packed/bundle.zip" | grep -qx docs/readme.txt || fail "Delete changed the archive"
xdotool key alt+Up
expect_title bundle.zip "Alt+Up didn't go up to the archive's top"
xdotool key alt+Up
expect_title packed "Alt+Up from the archive's top didn't go to its folder"
xdotool key ctrl+w
echo "ok: --archive showed a zip like a folder; Enter opened a file in it, Extract took one out, Alt+Up went back out, and Delete changed nothing"
