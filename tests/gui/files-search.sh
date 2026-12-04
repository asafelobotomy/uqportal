# Sourced by files.sh (step 18): "Search inside files too" finds the files that hold the typed
# words, after the ones named for them, and shows the line. The folder is made in files-stubs.sh.
xdotool key ctrl+l ctrl+a
xdotool type --delay 40 '~/Letters'
xdotool key Return
expect_title Letters "the window didn't go to Letters"
"$build/uqportal" config set search_inside true >/dev/null
sleep 0.5
xdotool key ctrl+f
xdotool type --delay 60 allotment
sleep 2
shot 57-search-inside
rm -f "$work/opened" "$work/viewed"
xdotool key Down Down Return # the second row: the letter that holds the word
for _ in $(seq 25); do [ -f "$work/opened" ] || [ -f "$work/viewed" ] && break; sleep 0.2; done
case "$(cat "$work/opened" "$work/viewed" 2>/dev/null)" in *Letters/to*council.txt) ;; *) fail "the second find wasn't the letter holding the word ($(cat "$work/opened" "$work/viewed" 2>/dev/null))" ;; esac
"$build/uqportal" config set search_inside false >/dev/null
sleep 0.5
rm -f "$work/opened" "$work/viewed"
xdotool key ctrl+f ctrl+a
xdotool type --delay 60 allotment
sleep 1.5
xdotool key Down Down Return # only the file named for it is listed now: Down stays on it
for _ in $(seq 25); do [ -f "$work/opened" ] || [ -f "$work/viewed" ] && break; sleep 0.2; done
case "$(cat "$work/opened" "$work/viewed" 2>/dev/null)" in *Letters/allotment*map.txt) ;; *) fail "with the switch off, the search still looked inside files ($(cat "$work/opened" "$work/viewed" 2>/dev/null))" ;; esac
xdotool key ctrl+f ctrl+a BackSpace Escape
xdotool key alt+Left
expect_title Pictures "Alt+Left after Letters"
echo "ok: searching inside files found the letter holding the word, and only with the switch on"
