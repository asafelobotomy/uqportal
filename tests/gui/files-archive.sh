# Sourced by files.sh (step 22): an archive shown like a folder. In and out of a folder in it,
# back out to the folder it is in, and Delete changes nothing in it.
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
xdotool key Down Delete
sleep 0.6
bsdtar -tf "$work/packed/bundle.zip" | grep -qx docs/readme.txt || fail "Delete changed the archive"
xdotool key alt+Up
expect_title bundle.zip "Alt+Up didn't go up to the archive's top"
xdotool key alt+Up
expect_title packed "Alt+Up from the archive's top didn't go to its folder"
xdotool key ctrl+w
echo "ok: --archive showed a zip like a folder; Enter and Alt+Up went in and out, and Delete changed nothing"
