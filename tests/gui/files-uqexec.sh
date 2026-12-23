# Sourced by files.sh (step 23): uQexec's submenu. On a Windows installer it installs or runs it;
# on a program inside an app's prefix it adds it to the app menu and says so; on an app's prefix
# it runs the app's Windows tools and opens its C: drive. The stand-in uqexec and the app are in
# files-stubs.sh.
asked() { for _ in $(seq 25); do [ -f "$work/uqexec-asked" ] && break; sleep 0.2; done; cat "$work/uqexec-asked" 2>/dev/null || true; }
show() {
    rm -f "$work/uqexec-asked"
    gdbus call --session --dest org.freedesktop.FileManager1 --object-path /org/freedesktop/FileManager1 \
        --method org.freedesktop.FileManager1.ShowItems "['file://$1']" '' >/dev/null
    expect_title "$2" "Show in folder didn't open $2"
    sleep 0.8
    xdotool key shift+F10
    sleep 0.6
}
mkdir -p "$HOME/Downloads"
printf 'MZ' > "$HOME/Downloads/setup.exe"
show "$HOME/Downloads/setup.exe" Downloads
xdotool key Down Down Down Right # Open, Open with (Other app…), uQexec (no Actions here)
sleep 0.5
shot 70-uqexec-installer
xdotool key Down Return # Run once in a sandbox
[ "$(asked)" = "run $HOME/Downloads/setup.exe" ] || fail "Run once didn't ask uQexec to run setup.exe: $(asked)"
show "$HOME/Downloads/setup.exe" Downloads
xdotool key Down Down Down Right Return # Install as an app…
[ "$(asked)" = "$HOME/Downloads/setup.exe" ] || fail "Install didn't open uQexec on setup.exe: $(asked)"
xdotool key ctrl+w
echo "ok: an installer's uQexec submenu ran it once and opened uQexec to install it"

exe="$seven/prefix/drive_c/Program Files/Seven/7zG.exe"
show "$exe" Seven
xdotool key Down Down Down Right Down Return # Run in Seven, Add to the app menu
[ "$(asked)" = "entry-add seven $exe" ] || fail "Add to the app menu asked uQexec something else: $(asked)"
sleep 1
shot 71-uqexec-added
xdotool key ctrl+w
echo "ok: a program inside an app's prefix went to the app menu"

show "$seven/prefix" seven
xdotool key Down Down Down Right # Open folder, Open in new tab, uQexec
sleep 0.5
shot 72-uqexec-prefix
xdotool key Down Down Return # Open Seven in uQexec, Open its C: drive, Wine settings
[ "$(asked)" = "tool seven winecfg" ] || fail "Wine settings asked uQexec something else: $(asked)"
xdotool key shift+F10
sleep 0.6
xdotool key Down Down Down Right Down Return # Open its C: drive
expect_title drive_c "Open its C: drive didn't go there"
xdotool mousemove 600 450 click 3
sleep 0.6
shot 73-uqexec-folder-menu
xdotool key Escape
xdotool key ctrl+w
echo "ok: an app's prefix ran Wine settings and opened its C: drive"
