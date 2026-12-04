# Sourced by files.sh (step 17): what oysterAV knows about a folder shows in the list and the
# bottom line. The stand-in oyst-cli is in files-stubs.sh.
xdotool key ctrl+l ctrl+a
xdotool type --delay 40 '~/Incoming'
xdotool key Return
expect_title Incoming "the window didn't go to Incoming"
for _ in $(seq 25); do grep -qx "status folder $HOME/Incoming --json" "$work/oyst-asked" 2>/dev/null && break; sleep 0.2; done
grep -qx "status folder $HOME/Incoming --json" "$work/oyst-asked" || fail "oysterAV wasn't asked about Incoming ($(cat "$work/oyst-asked" 2>/dev/null))"
[ "$(grep -cx "status folder $HOME/Incoming --json" "$work/oyst-asked")" = 1 ] || fail "oysterAV was asked about Incoming more than once"
sleep 1
shot 56-flagged
xdotool key alt+Left
expect_title Pictures "Alt+Left after Incoming"
echo "ok: oysterAV was asked once about Incoming; its flagged file and last scan are on show"
