# Sourced by files.sh (step 25): every click has a keyboard path. Shift+Tab from the file list
# reaches the last column heading (Modified); Return sorts by it and Space then turns the sort
# round, as two clicks do. Then the sort goes back to the name.
"$build/uqportal" "$D" 2>>"$out/files.log" || fail "uqportal DIR didn't hand over"
expect_title Documents "the window didn't show Documents"
sleep 0.8
xdotool mousemove 540 650 click 1 # the list has the keyboard
sleep 0.3
xdotool key shift+Tab
sleep 0.3
shot 70-heading-has-the-keyboard
xdotool key Return
for _ in $(seq 25); do "$build/uqportal" config | grep -q '"sort": *"modified"' && break; sleep 0.2; done
"$build/uqportal" config | grep -q '"sort": *"modified"' || fail "Return on the Modified heading didn't sort by it: $("$build/uqportal" config | grep sort)"
xdotool key space
for _ in $(seq 25); do "$build/uqportal" config | grep -q '"sort_reverse": *"true"' && break; sleep 0.2; done
"$build/uqportal" config | grep -q '"sort_reverse": *"true"' || fail "Space on the sorted heading didn't turn the sort round"
"$build/uqportal" config reset sort >/dev/null
"$build/uqportal" config reset sort_reverse >/dev/null
xdotool key ctrl+w
echo "ok: Shift+Tab reached a column heading; Return sorted by it and Space turned the sort round"
